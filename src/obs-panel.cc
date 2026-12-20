#include "obs-panel.h"

#include <array>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/packet.h"
#include "display-worker.h"
#include "obs/client.h"
#include "obs/protocol.h"

namespace lcdn {

namespace {

using obs::Connection;
using obs::OutputState;

constexpr LedColor kOff{.red = 0, .green = 0};
constexpr LedColor kRed{.red = 100, .green = 0};
constexpr LedColor kGreen{.red = 0, .green = 100};
constexpr LedColor kAmber{.red = 100, .green = 40};

bool IsOn(const obs::OutputView& view) {
  switch (view.state) {
    case OutputState::kStarted:
    case OutputState::kReconnected:
    case OutputState::kResumed:
    case OutputState::kPaused:
    case OutputState::kReconnecting:
    case OutputState::kStopping:
      return true;
    case OutputState::kStarting:
    case OutputState::kStopped:
      return false;
    case OutputState::kUnknown:
      return view.active;
  }
  return view.active;
}

bool IsChanging(const obs::OutputView& view) {
  return view.state == OutputState::kStarting ||
         view.state == OutputState::kStopping;
}

// "HH:MM:SS" from "HH:MM:SS.mmm".
std::string Clock8(const std::string& timecode) {
  return timecode.substr(0, 8);
}

std::string OutputRow(std::string_view name, std::string_view on_label,
                      const obs::OutputView& view) {
  std::string row(name);
  row += ' ';
  switch (view.state) {
    case OutputState::kStarting:
      return row + "starting";
    case OutputState::kStopping:
      return row + "stopping";
    case OutputState::kReconnecting:
      return row + "reconnecting";
    case OutputState::kPaused:
      return row + "paused";
    default:
      break;
  }
  if (!IsOn(view)) {
    return row + "off";
  }
  row += on_label;
  if (!view.timecode.empty()) {
    // Labels padded to four, so both outputs' times line up.
    row.resize(name.size() + 5, ' ');
    row += ' ' + Clock8(view.timecode);
  }
  return row;
}

LedColor OutputLed(const obs::OutputView& view) {
  if (IsChanging(view) || view.state == OutputState::kReconnecting ||
      view.state == OutputState::kPaused) {
    return kAmber;
  }
  return IsOn(view) ? kRed : kOff;
}

std::string_view PromptText(ObsPanel::Prompt prompt) {
  switch (prompt) {
    case ObsPanel::Prompt::kStartStream:
      return "Go live? Enter=yes";
    case ObsPanel::Prompt::kStopStream:
      return "End stream? Enter";
    case ObsPanel::Prompt::kStartRecord:
      return "Record? Enter=yes";
    case ObsPanel::Prompt::kStopRecord:
      return "Stop rec? Enter";
    case ObsPanel::Prompt::kNone:
      break;
  }
  return "Up:stream Down:rec";
}

}  // namespace

std::optional<std::string_view> ObsPanel::OnKey(const cfa635::KeyEvent& key,
                                                const obs::Status& status,
                                                Clock::time_point now) {
  if (!key.pressed || status.connection != Connection::kConnected) {
    return std::nullopt;
  }
  switch (key.key) {
    case cfa635::Key::kUp:
      if (!IsChanging(status.stream)) {
        prompt_ =
            IsOn(status.stream) ? Prompt::kStopStream : Prompt::kStartStream;
        prompt_since_ = now;
      }
      return std::nullopt;
    case cfa635::Key::kDown:
      if (!IsChanging(status.record)) {
        prompt_ =
            IsOn(status.record) ? Prompt::kStopRecord : Prompt::kStartRecord;
        prompt_since_ = now;
      }
      return std::nullopt;
    case cfa635::Key::kEnter: {
      const Prompt confirmed = prompt_;
      prompt_ = Prompt::kNone;
      switch (confirmed) {
        case Prompt::kStartStream:
          return obs::kStartStream;
        case Prompt::kStopStream:
          return obs::kStopStream;
        case Prompt::kStartRecord:
          return obs::kStartRecord;
        case Prompt::kStopRecord:
          return obs::kStopRecord;
        case Prompt::kNone:
          return std::nullopt;
      }
      return std::nullopt;
    }
    case cfa635::Key::kExit:
      prompt_ = Prompt::kNone;
      return std::nullopt;
    case cfa635::Key::kLeft:
    case cfa635::Key::kRight:
      return std::nullopt;
  }
  return std::nullopt;
}

bool ObsPanel::Expire(const obs::Status& status, Clock::time_point now) {
  if (prompt_ == Prompt::kNone) {
    return false;
  }
  const bool stream_on = IsOn(status.stream);
  const bool record_on = IsOn(status.record);
  const bool moot = status.connection != Connection::kConnected ||
                    (prompt_ == Prompt::kStartStream && stream_on) ||
                    (prompt_ == Prompt::kStopStream && !stream_on) ||
                    (prompt_ == Prompt::kStartRecord && record_on) ||
                    (prompt_ == Prompt::kStopRecord && !record_on);
  if (moot || now - prompt_since_ >= kPromptTimeout) {
    prompt_ = Prompt::kNone;
    return true;
  }
  return false;
}

std::string ObsSummary(const obs::Status& status) {
  switch (status.connection) {
    case Connection::kOff:
      return "OBS: off";
    case Connection::kWaiting:
    case Connection::kConnecting:
      return "OBS: waiting for OBS";
    case Connection::kNeedsPassword:
      return "OBS: needs a password";
    case Connection::kWrongPassword:
      return "OBS: wrong password";
    case Connection::kRefused:
      return "OBS: refused the connection";
    case Connection::kConnected:
      break;
  }
  const bool live = IsOn(status.stream);
  const bool recording = IsOn(status.record);
  if (live && recording) {
    return "OBS: live, recording";
  }
  if (live || recording) {
    return live ? "OBS: live" : "OBS: recording";
  }
  return "OBS: connected";
}

ObsFrame RenderObs(const obs::Status& status, ObsPanel::Prompt prompt) {
  ObsFrame frame{.rows = {}, .leds = {kOff, kOff, kOff}};
  switch (status.connection) {
    case Connection::kOff:
      frame.rows = {"LCD Notifications", "", "OBS: off", ""};
      return frame;
    case Connection::kWaiting:
    case Connection::kConnecting:
      frame.rows = {"Waiting for OBS", "", "", ""};
      return frame;
    case Connection::kNeedsPassword:
      frame.rows = {"OBS needs password", "", "Set it from the",
                    "tray icon's menu"};
      frame.leds[2] = kRed;
      return frame;
    case Connection::kWrongPassword:
      frame.rows = {"OBS: wrong password", "", "Set it from the",
                    "tray icon's menu"};
      frame.leds[2] = kRed;
      return frame;
    case Connection::kRefused:
      frame.rows = {"OBS refused to", "connect (version?)", "", ""};
      frame.leds[2] = kRed;
      return frame;
    case Connection::kConnected:
      break;
  }
  frame.rows = {"OBS connected", OutputRow("Stream", "LIVE", status.stream),
                OutputRow("Record", "REC", status.record),
                std::string(PromptText(prompt))};
  frame.leds = {OutputLed(status.stream), OutputLed(status.record), kGreen};
  return frame;
}

}  // namespace lcdn
