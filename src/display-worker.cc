#include "display-worker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "cfa635/charset.h"
#include "cfa635/frame.h"
#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/screen.h"
#include "cfa635/session.h"
#include "cfa635/transport.h"

namespace lcdn {

namespace {

using cfa635::CommandStatus;
using Clock = std::chrono::steady_clock;

// Whether the display is still there: it answered, even if with an error.
bool Answered(const cfa635::CommandResult& result) {
  return result.status == CommandStatus::kOk ||
         result.status == CommandStatus::kRejected;
}

}  // namespace

DisplayWorker::DisplayWorker(DisplayOpener opener,
                             std::function<void()> on_events,
                             DisplayWorkerOptions options)
    : opener_(std::move(opener)),
      on_events_(std::move(on_events)),
      options_(options),
      wanted_screen_(cfa635::BlankScreen()) {}

DisplayWorker::~DisplayWorker() { Stop(); }

void DisplayWorker::Start() {
  if (thread_.joinable()) {
    return;
  }
  {
    const std::scoped_lock lock(mutex_);
    stopping_ = false;
  }
  thread_ = std::thread([this] { Run(); });
}

void DisplayWorker::Stop() {
  {
    const std::scoped_lock lock(mutex_);
    stopping_ = true;
  }
  stop_cv_.notify_all();
  if (thread_.joinable()) {
    thread_.join();
  }
}

void DisplayWorker::SetRow(int row, std::string_view text) {
  SetDisplayRow(row, cfa635::ToCgrom(text));
}

void DisplayWorker::SetDisplayRow(int row, std::string_view bytes) {
  if (row < 0 || row >= cfa635::kRows) {
    return;
  }
  std::string fitted = cfa635::FitDisplayRow(bytes);
  const std::scoped_lock lock(mutex_);
  wanted_screen_[static_cast<size_t>(row)] = std::move(fitted);
}

void DisplayWorker::SetLed(int led, LedColor color) {
  if (led < 0 || led >= cfa635::kLedCount) {
    return;
  }
  color.red = std::clamp(color.red, 0, 100);
  color.green = std::clamp(color.green, 0, 100);
  const std::scoped_lock lock(mutex_);
  wanted_leds_[static_cast<size_t>(led)] = color;
}

void DisplayWorker::SetFrame(std::optional<cfa635::Frame> frame) {
  const std::scoped_lock lock(mutex_);
  wanted_frame_ = std::move(frame);
  ++wanted_frame_version_;
}

std::vector<DisplayEvent> DisplayWorker::TakeEvents() {
  const std::scoped_lock lock(mutex_);
  return std::exchange(events_, {});
}

bool DisplayWorker::connected() const {
  const std::scoped_lock lock(mutex_);
  return connected_;
}

bool DisplayWorker::graphics() const {
  const std::scoped_lock lock(mutex_);
  return connected_ && graphics_;
}

void DisplayWorker::Push(DisplayEvent event) {
  {
    const std::scoped_lock lock(mutex_);
    events_.push_back(std::move(event));
  }
  if (on_events_) {
    on_events_();
  }
}

bool DisplayWorker::WaitForStop(std::chrono::milliseconds duration) {
  std::unique_lock lock(mutex_);
  return stop_cv_.wait_for(lock, duration, [this] { return stopping_; });
}

bool DisplayWorker::stopping() const {
  const std::scoped_lock lock(mutex_);
  return stopping_;
}

void DisplayWorker::Run() {
  while (!stopping()) {
    OpenedDisplay display = opener_ ? opener_() : OpenedDisplay{};
    if (display.transport) {
      Serve(*display.transport, display.description, display.graphics);
    }
    // Closed before waiting, so the port is free while the worker sleeps.
    display.transport.reset();
    if (WaitForStop(options_.retry_interval)) {
      return;
    }
  }
}

void DisplayWorker::Serve(cfa635::Transport& transport,
                          const std::string& description, bool graphics) {
  cfa635::Session session(
      transport,
      [this](const cfa635::Packet& packet) {
        if (std::optional<cfa635::KeyEvent> key =
                cfa635::ParseKeyActivity(packet)) {
          Push({.type = DisplayEvent::Type::kKey, .detail = {}, .key = *key});
        }
      },
      options_.session);

  // Every key, pressed and released, then a clean screen.
  const std::optional<cfa635::Packet> keys =
      cfa635::ConfigureKeyReporting(cfa635::kAllKeys, cfa635::kAllKeys);
  if (!keys || !Answered(session.Send(*keys)) ||
      !Answered(session.Send(cfa635::ClearScreen()))) {
    return;
  }
  cfa635::Screen shown = cfa635::BlankScreen();
  // Unknown until set: whatever the boot state left lit.
  std::array<std::optional<LedColor>, cfa635::kLedCount> shown_leds{};
  // What the display shows as pixels; nullopt while it shows text.
  std::optional<cfa635::Frame> shown_frame;

  {
    const std::scoped_lock lock(mutex_);
    connected_ = true;
    graphics_ = graphics;
  }
  Push({.type = DisplayEvent::Type::kConnected,
        .detail = description,
        .key = {}});

  Clock::time_point last_answer = Clock::now();
  // When a frame last went out, and which SetFrame() it came from.
  Clock::time_point last_frame_sent;
  std::optional<uint64_t> frame_version;
  bool alive = true;
  while (alive) {
    cfa635::Screen screen;
    std::array<LedColor, cfa635::kLedCount> leds;
    // The wanted frame, if it's new since the last pass.
    std::optional<cfa635::Frame> frame;
    bool frame_wanted = false;
    bool last_pass = false;
    {
      const std::scoped_lock lock(mutex_);
      // When stopping, one last pass sends what was set before Stop().
      last_pass = stopping_;
      screen = wanted_screen_;
      leds = wanted_leds_;
      if (graphics) {
        frame_wanted = wanted_frame_.has_value();
        if (frame_wanted && frame_version != wanted_frame_version_) {
          frame = wanted_frame_;
          frame_version = wanted_frame_version_;
        }
      }
    }

    if (frame) {
      // The whole frame the first time, then what changed.
      const std::vector<cfa635::Image> images =
          shown_frame ? cfa635::FrameChanges(*shown_frame, *frame)
                      : std::vector<cfa635::Image>{cfa635::WholeFrame(*frame)};
      for (const cfa635::Image& image : images) {
        // A frame's images are always valid, so the packet is always made.
        const std::optional<cfa635::Packet> packet = cfa635::SendImage(image);
        if (!packet ||
            !Answered(session.SendWithStream(*packet, image.pixels))) {
          alive = false;
          break;
        }
        last_answer = Clock::now();
      }
      if (!images.empty()) {
        last_frame_sent = Clock::now();
      }
      // Recorded even if the display refused it, so it isn't sent forever.
      shown_frame = std::move(frame);
    } else if (shown_frame && !frame_wanted) {
      // Back to text: cleared, then every row written again below.
      if (!Answered(session.Send(cfa635::ClearScreen()))) {
        break;
      }
      shown = cfa635::BlankScreen();
      shown_frame.reset();
      frame_version.reset();
      last_answer = Clock::now();
    }

    // Text erases the pixels of a frame: none while one is shown.
    const std::vector<cfa635::TextRun> runs =
        shown_frame ? std::vector<cfa635::TextRun>{}
                    : cfa635::Diff(shown, screen);
    for (const cfa635::TextRun& run : runs) {
      // Diff() runs always fit on their row, so the packet is always made.
      const std::optional<cfa635::Packet> packet =
          cfa635::SendDataToLcd(run.column, run.row, run.text);
      if (!packet || !Answered(session.Send(*packet))) {
        alive = false;
        break;
      }
      // Recorded even if the display refused it, so it isn't sent forever.
      shown[static_cast<size_t>(run.row)].replace(
          static_cast<size_t>(run.column), run.text.size(), run.text);
      last_answer = Clock::now();
    }

    for (size_t led = 0; alive && led < leds.size(); ++led) {
      if (shown_leds[led] == leds[led]) {
        continue;
      }
      // SetLed() clamped the brightness, so the packets are always made.
      const auto packets =
          cfa635::SetLed(static_cast<int>(led), leds[led].red, leds[led].green);
      if (packets) {
        for (const cfa635::Packet& packet : *packets) {
          alive = alive && Answered(session.Send(packet));
        }
      }
      shown_leds[led] = leds[led];
      last_answer = Clock::now();
    }

    if (last_pass) {
      break;
    }
    if (alive && Clock::now() - last_answer >= options_.keepalive_interval) {
      const std::optional<cfa635::Packet> ping = cfa635::Ping({});
      alive = ping && Answered(session.Send(*ping));
      last_answer = Clock::now();
    }
    const bool busy = Clock::now() - last_frame_sent < options_.busy_time;
    alive = alive && session.Poll(busy ? options_.busy_poll_interval
                                       : options_.poll_interval);
  }

  {
    const std::scoped_lock lock(mutex_);
    connected_ = false;
  }
  Push({.type = DisplayEvent::Type::kDisconnected,
        .detail = description,
        .key = {}});
}

}  // namespace lcdn
