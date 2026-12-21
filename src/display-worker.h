#ifndef LCDN_SRC_DISPLAY_WORKER_H_
#define LCDN_SRC_DISPLAY_WORKER_H_

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "cfa635/frame.h"
#include "cfa635/packet.h"
#include "cfa635/screen.h"
#include "cfa635/session.h"
#include "cfa635/transport.h"

namespace lcdn {

// A front-panel LED's brightness per die, 0-100 each. Both on mixes amber.
struct LedColor {
  int red = 0;
  int green = 0;

  bool operator==(const LedColor&) const = default;
};

struct DisplayEvent {
  enum class Type : uint8_t {
    kConnected,     // `detail` says where and which version.
    kDisconnected,  // `detail` says where it was.
    kKey,           // `key` says which, pressed or released.
  };

  Type type = Type::kConnected;
  std::string detail;
  cfa635::KeyEvent key;
};

// A display that answered cfa635::Identify(), ready to use, or no transport
// if none was found.
struct OpenedDisplay {
  std::unique_ptr<cfa635::Transport> transport;
  // For the log and the tray tooltip, e.g. "COM3, CFA835:h2.0,f1.7".
  std::string description;
  // Whether it takes images (cfa635::HasGraphics(): the CFA835). Frames are
  // never sent to a display without.
  bool graphics = false;
};

using DisplayOpener = std::function<OpenedDisplay()>;

struct DisplayWorkerOptions {
  // How long to wait before looking for the display again, after not finding
  // it or losing it.
  std::chrono::milliseconds retry_interval{2000};
  // How often the worker looks at the wanted state; also how long a change
  // can wait before it's sent.
  std::chrono::milliseconds poll_interval{50};
  // The same while frames keep changing (one was sent within
  // busy_time), so each is sent as soon as it's set: scrolling text moves
  // smoothly.
  std::chrono::milliseconds busy_poll_interval{2};
  std::chrono::milliseconds busy_time{250};
  // With nothing else to send, a ping this often notices an unplugged display.
  std::chrono::milliseconds keepalive_interval{1000};
  cfa635::SessionOptions session;
};

// Keeps the display showing the wanted screen and LEDs, on its own thread:
// finds the display (with `opener`), sends only what changed, notices when
// the display goes away and finds it again, and reports connections and key
// presses. `on_events` is called on the worker's thread whenever there are
// events for TakeEvents(); the app uses it to wake its UI thread.
class DisplayWorker {
 public:
  DisplayWorker(DisplayOpener opener, std::function<void()> on_events,
                DisplayWorkerOptions options = {});
  ~DisplayWorker();

  DisplayWorker(const DisplayWorker&) = delete;
  DisplayWorker& operator=(const DisplayWorker&) = delete;

  void Start();
  // Stops the thread and waits for it. A connected display is first sent
  // what was set before the call, so the app can leave a goodbye on it.
  // Safe to call more than once.
  void Stop();

  // Sets what row `row` (0-3) shows: UTF-8, fitted with cfa635::FitRow().
  // Ignored for a row out of range.
  void SetRow(int row, std::string_view text);
  // The same, with text already in the display's character set (from
  // cfa635::ToCgrom()).
  void SetDisplayRow(int row, std::string_view bytes);
  // Sets LED `led` (0 is the top one, 3 the bottom). Ignored if out of range;
  // brightness is clamped to 0-100.
  void SetLed(int led, LedColor color);

  // Shows `frame` instead of the rows, as pixels (CFA835 only: a CFA635
  // keeps showing the rows). Only the parts that change are sent. Nullopt
  // goes back to the rows: the screen is cleared and every row written.
  void SetFrame(std::optional<cfa635::Frame> frame);

  std::vector<DisplayEvent> TakeEvents();
  bool connected() const;
  // Whether the connected display takes frames.
  bool graphics() const;

 private:
  void Run();
  // Talks to one display until it's gone or the worker stops.
  void Serve(cfa635::Transport& transport, const std::string& description,
             bool graphics);
  void Push(DisplayEvent event);
  // Waits up to `duration`; true if the worker is stopping.
  bool WaitForStop(std::chrono::milliseconds duration);
  bool stopping() const;

  DisplayOpener opener_;
  std::function<void()> on_events_;
  DisplayWorkerOptions options_;

  mutable std::mutex mutex_;
  std::condition_variable stop_cv_;
  bool stopping_ = false;
  bool connected_ = false;
  bool graphics_ = false;
  cfa635::Screen wanted_screen_;
  std::optional<cfa635::Frame> wanted_frame_;
  // Counts SetFrame() calls, so the worker copies a frame only when it's new.
  uint64_t wanted_frame_version_ = 0;
  std::array<LedColor, cfa635::kLedCount> wanted_leds_{};
  std::vector<DisplayEvent> events_;

  std::thread thread_;
};

}  // namespace lcdn

#endif  // LCDN_SRC_DISPLAY_WORKER_H_
