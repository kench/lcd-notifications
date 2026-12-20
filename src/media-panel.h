#ifndef LCDN_SRC_MEDIA_PANEL_H_
#define LCDN_SRC_MEDIA_PANEL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/packet.h"
#include "media/now-playing.h"

namespace lcdn {

// `text` (display bytes, from cfa635::ToCgrom()) in a window `width` wide. Text
// that fits is padded with spaces; longer text waits kMarqueeHold, then scrolls
// left one character per kMarqueeStep until it's back at its start, and again.
inline constexpr std::chrono::milliseconds kMarqueeHold{2000};
inline constexpr std::chrono::milliseconds kMarqueeStep{300};
std::string Marquee(std::string_view text, size_t width,
                    std::chrono::steady_clock::duration elapsed);

// The Now Playing page: four rows for the display, and the keypad's control
// of the player: Enter plays or pauses, Up goes to the previous track, Down
// to the next. (Left and Right switch pages: see Pager.)
//
//   ▶ Spotify  1:23/3:45
//   Title, scrolling if it's long
//   Artist
//   Album
class MediaPanel {
 public:
  using Clock = media::Clock;

  // The rows for `playing` at `now`, in the display's character set (for
  // DisplayWorker::SetDisplayRow()). Long text scrolls, from the start again
  // when the track changes.
  std::array<std::string, cfa635::kRows> Render(
      const std::optional<media::NowPlaying>& playing, Clock::time_point now);

  // A key event; returns the command for the player, if the key is one and
  // the player offers it.
  static std::optional<media::Command> OnKey(
      const cfa635::KeyEvent& key,
      const std::optional<media::NowPlaying>& playing);

 private:
  // The track last rendered, and when it started showing.
  std::array<std::string, 3> track_;
  Clock::time_point track_since_;
};

}  // namespace lcdn

#endif  // LCDN_SRC_MEDIA_PANEL_H_
