#ifndef LCDN_SRC_OBS_PANEL_H_
#define LCDN_SRC_OBS_PANEL_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/packet.h"
#include "display-worker.h"
#include "obs/client.h"

namespace lcdn {

// What the display shows for OBS: four rows, and LEDs 1-3 (LED 0 stays the
// app's own).
struct ObsFrame {
  std::array<std::string, cfa635::kRows> rows;
  // LED 1: stream, LED 2: recording, LED 3: the connection to OBS.
  std::array<LedColor, 3> leds;
};

// The keypad's control of OBS, with a confirmation step so a stray press
// doesn't start or end a stream: Up asks to start (or stop) the stream, Down
// the recording; Enter confirms, X (exit) or 5 s without an answer cancels.
class ObsPanel {
 public:
  using Clock = std::chrono::steady_clock;

  enum class Prompt : uint8_t {
    kNone,
    kStartStream,
    kStopStream,
    kStartRecord,
    kStopRecord,
  };

  static constexpr std::chrono::seconds kPromptTimeout{5};

  // A key event; returns the request to send to OBS, if one was confirmed.
  std::optional<std::string_view> OnKey(const cfa635::KeyEvent& key,
                                        const obs::Status& status,
                                        Clock::time_point now);

  // Drops a prompt that has waited too long, or that OBS's state made moot
  // (disconnected, or the output changed on its own). True if it changed.
  bool Expire(const obs::Status& status, Clock::time_point now);

  // Drops any prompt (the OBS page was left).
  void Cancel() { prompt_ = Prompt::kNone; }

  Prompt prompt() const { return prompt_; }

 private:
  Prompt prompt_ = Prompt::kNone;
  Clock::time_point prompt_since_;
};

ObsFrame RenderObs(const obs::Status& status, ObsPanel::Prompt prompt);

// One line for the tray icon's tooltip: "OBS: live, recording".
std::string ObsSummary(const obs::Status& status);

}  // namespace lcdn

#endif  // LCDN_SRC_OBS_PANEL_H_
