#undef NDEBUG
#include "display-worker.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "fake-cfa635.h"

namespace {

using lcdn::DisplayEvent;
using lcdn::DisplayWorker;
using lcdn::DisplayWorkerOptions;
using lcdn::OpenedDisplay;
using lcdn::testing::FakeCfa635;
using std::chrono::milliseconds;

constexpr DisplayWorkerOptions kFast{
    .retry_interval = milliseconds(20),
    .poll_interval = milliseconds(5),
    .keepalive_interval = milliseconds(30),
    .session = {.timeout = milliseconds(20), .attempts = 2},
};

// Waits up to two seconds for `done`.
bool WaitFor(const std::function<bool()>& done) {
  const auto deadline = std::chrono::steady_clock::now() + milliseconds(2000);
  while (std::chrono::steady_clock::now() < deadline) {
    if (done()) {
      return true;
    }
    std::this_thread::sleep_for(milliseconds(2));
  }
  return done();
}

// Collects the worker's events as they're announced.
struct EventLog {
  std::vector<DisplayEvent> events;

  void Take(DisplayWorker& worker) {
    for (DisplayEvent& event : worker.TakeEvents()) {
      events.push_back(std::move(event));
    }
  }
  int count(DisplayEvent::Type type) const {
    int n = 0;
    for (const DisplayEvent& event : events) {
      n += event.type == type ? 1 : 0;
    }
    return n;
  }
};

void TestConnectsShowsAndReconnects() {
  FakeCfa635 display;
  std::atomic<int> opens = 0;
  std::atomic<int> wakes = 0;
  // Not there for the first two looks, as if plugged in later.
  DisplayWorker worker(
      [&] {
        if (++opens <= 2) {
          return OpenedDisplay{};
        }
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM9, CFA635:h1.5,u2.6",
                             .graphics = false};
      },
      [&] { ++wakes; }, kFast);
  worker.SetRow(0, "LCD Notifications");
  worker.SetRow(3, "caf\xC3\xA9");
  worker.SetRow(4, "ignored");
  worker.SetRow(-1, "ignored");
  worker.SetLed(0, {.red = 0, .green = 150});
  worker.SetLed(4, {.red = 100, .green = 100});
  assert(!worker.connected());
  worker.Start();
  worker.Start();  // Already running: no second thread.

  assert(WaitFor([&] { return worker.connected(); }));
  assert(opens == 3);
  EventLog log;
  assert(WaitFor([&] {
    log.Take(worker);
    return log.count(DisplayEvent::Type::kConnected) == 1;
  }));
  assert(log.events[0].detail == "COM9, CFA635:h1.5,u2.6");
  assert(wakes >= 1);

  // Every key reported, the screen cleared, then the wanted rows and LED 0
  // (green clamped to 100; red die GPO 12, green die GPO 11).
  assert(WaitFor([&] { return display.row(3) == "caf\xA5                "; }));
  assert(display.row(0) == "LCD Notifications   ");
  assert(display.row(1) == std::string(20, ' '));
  assert(display.key_masks() ==
         std::make_pair(lcdn::cfa635::kAllKeys, lcdn::cfa635::kAllKeys));
  assert(WaitFor([&] { return display.gpio(11) == 100; }));
  assert(display.gpio(12) == 0);

  // A change sends only what changed: "LCD" to "lcd" is one run.
  const int writes = display.count(lcdn::cfa635::kSendDataToLcd);
  worker.SetRow(0, "lcd Notifications");
  assert(WaitFor([&] { return display.row(0) == "lcd Notifications   "; }));
  assert(display.count(lcdn::cfa635::kSendDataToLcd) == writes + 1);

  // Keys come through as events.
  display.SendKey(5);  // Enter pressed.
  assert(WaitFor([&] {
    log.Take(worker);
    return log.count(DisplayEvent::Type::kKey) == 1;
  }));
  const DisplayEvent& key = log.events.back();
  assert(key.key.key == lcdn::cfa635::Key::kEnter && key.key.pressed);

  // With nothing to send, it pings to check the display is still there.
  assert(WaitFor([&] { return display.count(lcdn::cfa635::kPing) >= 2; }));

  // Unplugged: disconnected, then found again and shown again from scratch.
  display.set_unplugged(true);
  assert(WaitFor([&] {
    log.Take(worker);
    return log.count(DisplayEvent::Type::kDisconnected) == 1;
  }));
  assert(!worker.connected());
  display.set_unplugged(false);
  assert(WaitFor([&] {
    log.Take(worker);
    return log.count(DisplayEvent::Type::kConnected) == 2;
  }));
  assert(display.count(lcdn::cfa635::kClearScreen) == 2);
  assert(WaitFor([&] { return display.row(0) == "lcd Notifications   "; }));

  // What's set just before Stop() still reaches the display.
  worker.SetRow(1, "Not running");
  worker.SetLed(0, {.red = 0, .green = 0});
  worker.Stop();
  assert(display.row(1) == "Not running         ");
  assert(display.gpio(11) == 0);
  worker.Stop();  // Twice is fine.
  log.Take(worker);
  assert(log.count(DisplayEvent::Type::kDisconnected) == 2);
}

void TestDisplayThatStopsAnswering() {
  FakeCfa635 display;
  DisplayWorker worker(
      [&] {
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM3",
                             .graphics = false};
      },
      nullptr, kFast);
  worker.Start();
  assert(WaitFor([&] { return worker.connected(); }));
  // Silent: the keepalive ping gets no answer, so the worker lets go.
  display.set_silent(true);
  assert(WaitFor([&] { return !worker.connected(); }));
  // While silent, setup fails too, so it never counts as connected.
  std::this_thread::sleep_for(milliseconds(100));
  assert(!worker.connected());
  display.set_silent(false);
  assert(WaitFor([&] { return worker.connected(); }));
  worker.Stop();
}

void TestRefusedWritesAreNotRepeated() {
  FakeCfa635 display;
  display.Refuse(lcdn::cfa635::kSendDataToLcd);
  DisplayWorker worker(
      [&] {
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM4",
                             .graphics = false};
      },
      nullptr, kFast);
  worker.SetRow(1, "refused");
  worker.Start();
  assert(WaitFor(
      [&] { return display.count(lcdn::cfa635::kSendDataToLcd) == 1; }));
  std::this_thread::sleep_for(milliseconds(100));
  // Still connected, and the refused write wasn't sent again.
  assert(worker.connected());
  assert(display.count(lcdn::cfa635::kSendDataToLcd) == 1);
  worker.Stop();
}

void TestUnpluggedWhileSendingText() {
  FakeCfa635 display;
  DisplayWorker worker(
      [&] {
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM5",
                             .graphics = false};
      },
      nullptr, kFast);
  worker.Start();
  assert(WaitFor([&] { return worker.connected(); }));
  display.set_unplugged(true);
  worker.SetRow(2, "nobody hears this");
  worker.SetLed(1, {.red = 100, .green = 0});
  assert(WaitFor([&] { return !worker.connected(); }));
  worker.Stop();
}

void TestNoDisplayAndNoOpener() {
  // Without an opener nothing is ever found, and Stop() still returns.
  DisplayWorker worker(nullptr, nullptr, kFast);
  worker.Start();
  std::this_thread::sleep_for(milliseconds(50));
  assert(!worker.connected());
  assert(worker.TakeEvents().empty());
}

// A small image of ink at (x, y).
lcdn::cfa635::Image Block(int x, int y) {
  return {.x = x,
          .y = y,
          .width = 4,
          .height = 2,
          .pixels = std::vector<uint8_t>(8, lcdn::cfa635::kInk)};
}

void TestImagesOnACfa835() {
  FakeCfa635 display;
  display.set_version("CFA835:h2.0,f1.7");
  DisplayWorker worker(
      [&] {
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM3, CFA835:h2.0,f1.7",
                             .graphics = true};
      },
      nullptr, kFast);
  worker.SetRow(3, "status");
  // The second isn't valid (a shade that isn't kPaper or kInk): left out.
  lcdn::cfa635::Image grey = Block(10, 10);
  grey.pixels[0] = 0x80;
  worker.SetImages({Block(0, 0), grey});
  worker.Start();
  assert(WaitFor([&] { return display.images().size() == 1; }));
  assert(worker.graphics());
  assert(display.images()[0] == Block(0, 0));
  assert(display.row(3) == "status              ");

  // Text set later is written after the image, which isn't sent again.
  worker.SetRow(0, "over");
  assert(WaitFor([&] { return display.row(0) == "over                "; }));
  assert(display.count(lcdn::cfa635::kDisplayGraphics) == 1);

  // Changing the images clears the screen and writes the text again first.
  const int clears = display.count(lcdn::cfa635::kClearScreen);
  worker.SetImages({Block(8, 4)});
  assert(WaitFor([&] {
    const auto images = display.images();
    return images.size() == 1 && images[0] == Block(8, 4);
  }));
  assert(display.count(lcdn::cfa635::kClearScreen) == clears + 1);
  assert(display.row(0) == "over                ");
  assert(display.row(3) == "status              ");

  // No images: cleared, and the text back.
  worker.SetImages({});
  assert(WaitFor(
      [&] { return display.count(lcdn::cfa635::kClearScreen) == clears + 2; }));
  assert(WaitFor([&] { return display.row(3) == "status              "; }));
  assert(display.images().empty());
  worker.Stop();
}

void TestNoImagesForACfa635() {
  FakeCfa635 display;
  DisplayWorker worker(
      [&] {
        return OpenedDisplay{.transport = display.Connect(),
                             .description = "COM9, CFA635:h1.5,u2.6",
                             .graphics = false};
      },
      nullptr, kFast);
  worker.SetImages({Block(0, 0)});
  worker.SetRow(0, "text only");
  worker.Start();
  assert(WaitFor([&] { return display.row(0) == "text only           "; }));
  std::this_thread::sleep_for(milliseconds(50));
  assert(!worker.graphics());
  assert(display.count(lcdn::cfa635::kDisplayGraphics) == 0);
  worker.Stop();
}

}  // namespace

int main() {
  TestConnectsShowsAndReconnects();
  TestDisplayThatStopsAnswering();
  TestRefusedWritesAreNotRepeated();
  TestUnpluggedWhileSendingText();
  TestNoDisplayAndNoOpener();
  TestImagesOnACfa835();
  TestNoImagesForACfa635();
  return 0;
}
