#undef NDEBUG
#include "obs-panel.h"

#include <cassert>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/packet.h"
#include "cfa635/screen.h"
#include "obs/client.h"
#include "obs/protocol.h"

namespace {

using lcdn::LedColor;
using lcdn::ObsFrame;
using lcdn::ObsPanel;
using lcdn::RenderObs;
using lcdn::cfa635::Key;
using lcdn::cfa635::KeyEvent;
using lcdn::obs::Connection;
using lcdn::obs::OutputState;
using lcdn::obs::Status;
using Prompt = ObsPanel::Prompt;

constexpr LedColor kOff{.red = 0, .green = 0};
constexpr LedColor kRed{.red = 100, .green = 0};
constexpr LedColor kGreen{.red = 0, .green = 100};
constexpr LedColor kAmber{.red = 100, .green = 40};

Status Connected() {
  Status status;
  status.connection = Connection::kConnected;
  return status;
}

KeyEvent Press(Key key) { return {.key = key, .pressed = true}; }

// Every row fits the display as it is.
void AssertFits(const ObsFrame& frame) {
  for (const std::string& row : frame.rows) {
    assert(row.size() <= 20);
    assert(lcdn::cfa635::FitRow(row).starts_with(row));
  }
}

void TestRenderDisconnected() {
  Status status;
  ObsFrame frame = RenderObs(status, Prompt::kNone);
  AssertFits(frame);
  assert(frame.rows[2] == "OBS: off");

  status.connection = Connection::kWaiting;
  frame = RenderObs(status, Prompt::kNone);
  assert(frame.rows[0] == "Waiting for OBS");
  assert((frame.leds == std::array{kOff, kOff, kOff}));
  status.connection = Connection::kConnecting;
  assert(RenderObs(status, Prompt::kNone).rows[0] == "Waiting for OBS");

  for (const Connection refused :
       {Connection::kNeedsPassword, Connection::kWrongPassword,
        Connection::kRefused}) {
    status.connection = refused;
    frame = RenderObs(status, Prompt::kNone);
    AssertFits(frame);
    assert(frame.leds[2] == kRed);
  }
  status.connection = Connection::kWrongPassword;
  assert(RenderObs(status, Prompt::kNone).rows[0] == "OBS: wrong password");
}

void TestRenderConnected() {
  Status status = Connected();
  ObsFrame frame = RenderObs(status, Prompt::kNone);
  AssertFits(frame);
  assert(frame.rows[0] == "OBS connected");
  assert(frame.rows[1] == "Stream off");
  assert(frame.rows[2] == "Record off");
  assert(frame.rows[3] == "Up:stream Down:rec");
  assert((frame.leds == std::array{kOff, kOff, kGreen}));

  status.stream = {.state = OutputState::kStarted,
                   .active = true,
                   .timecode = "01:23:45.678"};
  status.record = {.state = OutputState::kStarted,
                   .active = true,
                   .timecode = "00:10:02.000"};
  frame = RenderObs(status, Prompt::kStopStream);
  AssertFits(frame);
  assert(frame.rows[1] == "Stream LIVE 01:23:45");
  assert(frame.rows[2] == "Record REC  00:10:02");
  assert(frame.rows[3] == "End stream? Enter");
  assert((frame.leds == std::array{kRed, kRed, kGreen}));

  // Before the first poll there's no timecode.
  status.stream.timecode.clear();
  assert(RenderObs(status, Prompt::kNone).rows[1] == "Stream LIVE");

  status.stream.state = OutputState::kReconnecting;
  status.record.state = OutputState::kPaused;
  frame = RenderObs(status, Prompt::kNone);
  assert(frame.rows[1] == "Stream reconnecting");
  assert(frame.rows[2] == "Record paused");
  assert((frame.leds == std::array{kAmber, kAmber, kGreen}));

  status.stream = {
      .state = OutputState::kStarting, .active = false, .timecode = {}};
  status.record = {
      .state = OutputState::kStopping, .active = true, .timecode = {}};
  frame = RenderObs(status, Prompt::kNone);
  assert(frame.rows[1] == "Stream starting");
  assert(frame.rows[2] == "Record stopping");
  assert((frame.leds == std::array{kAmber, kAmber, kGreen}));

  // An unknown state goes by outputActive.
  status.stream = {
      .state = OutputState::kUnknown, .active = true, .timecode = {}};
  status.record = {
      .state = OutputState::kResumed, .active = true, .timecode = {}};
  frame = RenderObs(status, Prompt::kNone);
  assert(frame.rows[1] == "Stream LIVE");
  assert(frame.rows[2] == "Record REC");

  for (const Prompt prompt :
       {Prompt::kStartStream, Prompt::kStartRecord, Prompt::kStopRecord}) {
    AssertFits(RenderObs(status, prompt));
  }
}

void TestConfirmToStart() {
  ObsPanel panel;
  const auto now = ObsPanel::Clock::now();
  Status status = Connected();
  // Enter alone does nothing.
  assert(!panel.OnKey(Press(Key::kEnter), status, now));
  assert(!panel.OnKey(Press(Key::kUp), status, now));
  assert(panel.prompt() == Prompt::kStartStream);
  // Releases are ignored.
  assert(!panel.OnKey({.key = Key::kEnter, .pressed = false}, status, now));
  assert(panel.prompt() == Prompt::kStartStream);
  const std::optional<std::string_view> request =
      panel.OnKey(Press(Key::kEnter), status, now);
  assert(request == lcdn::obs::kStartStream);
  assert(panel.prompt() == Prompt::kNone);

  assert(!panel.OnKey(Press(Key::kDown), status, now));
  assert(panel.prompt() == Prompt::kStartRecord);
  assert(panel.OnKey(Press(Key::kEnter), status, now) ==
         lcdn::obs::kStartRecord);
}

void TestConfirmToStop() {
  ObsPanel panel;
  const auto now = ObsPanel::Clock::now();
  Status status = Connected();
  status.stream = {
      .state = OutputState::kStarted, .active = true, .timecode = {}};
  status.record = {
      .state = OutputState::kPaused, .active = true, .timecode = {}};
  panel.OnKey(Press(Key::kUp), status, now);
  assert(panel.prompt() == Prompt::kStopStream);
  assert(panel.OnKey(Press(Key::kEnter), status, now) ==
         lcdn::obs::kStopStream);
  panel.OnKey(Press(Key::kDown), status, now);
  assert(panel.prompt() == Prompt::kStopRecord);
  assert(panel.OnKey(Press(Key::kEnter), status, now) ==
         lcdn::obs::kStopRecord);
}

void TestCancelAndIgnore() {
  ObsPanel panel;
  const auto now = ObsPanel::Clock::now();
  Status status = Connected();
  panel.OnKey(Press(Key::kUp), status, now);
  assert(!panel.OnKey(Press(Key::kLeft), status, now));
  assert(!panel.OnKey(Press(Key::kRight), status, now));
  assert(panel.prompt() == Prompt::kStartStream);
  assert(!panel.OnKey(Press(Key::kExit), status, now));
  assert(panel.prompt() == Prompt::kNone);

  // While an output is starting or stopping, no prompt for it.
  status.stream.state = OutputState::kStarting;
  status.record.state = OutputState::kStopping;
  panel.OnKey(Press(Key::kUp), status, now);
  panel.OnKey(Press(Key::kDown), status, now);
  assert(panel.prompt() == Prompt::kNone);

  // Not connected: keys do nothing.
  status.connection = Connection::kWaiting;
  panel.OnKey(Press(Key::kUp), Connected(), now);
  assert(!panel.OnKey(Press(Key::kEnter), status, now));
  assert(panel.prompt() == Prompt::kStartStream);
}

void TestExpire() {
  ObsPanel panel;
  const auto start = ObsPanel::Clock::now();
  Status status = Connected();
  assert(!panel.Expire(status, start));
  panel.OnKey(Press(Key::kUp), status, start);
  assert(!panel.Expire(status, start + std::chrono::seconds(4)));
  assert(panel.Expire(status, start + ObsPanel::kPromptTimeout));
  assert(panel.prompt() == Prompt::kNone);

  // Moot: the stream started some other way, OBS went away, or the
  // recording it would stop has ended.
  panel.OnKey(Press(Key::kUp), status, start);
  Status live = Connected();
  live.stream.state = OutputState::kStarted;
  assert(panel.Expire(live, start));
  panel.OnKey(Press(Key::kUp), live, start);
  assert(panel.Expire(Connected(), start));
  panel.OnKey(Press(Key::kUp), status, start);
  Status gone;
  gone.connection = Connection::kWaiting;
  assert(panel.Expire(gone, start));
  Status recording = Connected();
  recording.record.state = OutputState::kStarted;
  panel.OnKey(Press(Key::kDown), status, start);
  assert(panel.Expire(recording, start));
  panel.OnKey(Press(Key::kDown), recording, start);
  assert(panel.Expire(Connected(), start));
}

void TestSummary() {
  Status status;
  assert(lcdn::ObsSummary(status) == "OBS: off");
  status.connection = Connection::kWaiting;
  assert(lcdn::ObsSummary(status) == "OBS: waiting for OBS");
  status.connection = Connection::kConnecting;
  assert(lcdn::ObsSummary(status) == "OBS: waiting for OBS");
  status.connection = Connection::kNeedsPassword;
  assert(lcdn::ObsSummary(status) == "OBS: needs a password");
  status.connection = Connection::kWrongPassword;
  assert(lcdn::ObsSummary(status) == "OBS: wrong password");
  status.connection = Connection::kRefused;
  assert(lcdn::ObsSummary(status) == "OBS: refused the connection");
  status = Connected();
  assert(lcdn::ObsSummary(status) == "OBS: connected");
  status.record.state = OutputState::kStarted;
  assert(lcdn::ObsSummary(status) == "OBS: recording");
  status.stream.state = OutputState::kStarted;
  assert(lcdn::ObsSummary(status) == "OBS: live, recording");
  status.record.state = OutputState::kStopped;
  assert(lcdn::ObsSummary(status) == "OBS: live");
}

}  // namespace

int main() {
  TestRenderDisconnected();
  TestRenderConnected();
  TestConfirmToStart();
  TestConfirmToStop();
  TestCancelAndIgnore();
  TestExpire();
  TestSummary();
  return 0;
}
