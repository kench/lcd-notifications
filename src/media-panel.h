#ifndef LCDN_SRC_MEDIA_PANEL_H_
#define LCDN_SRC_MEDIA_PANEL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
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

// Marquee() in pixels, for text `width` px wide in a window `window` px wide:
// how far left of its place to draw it. Text that fits stays put; longer
// text waits kMarqueeHold, then moves kMarqueeSpeed px a second until it's
// back where it started (drawn again kPixelMarqueeGap px after its end), and
// again. At kScrollFrame a frame, that's 1 px each.
inline constexpr int kMarqueeSpeed = 32;
inline constexpr std::chrono::milliseconds kScrollFrame{1000 / kMarqueeSpeed};
inline constexpr int kPixelMarqueeGap = 32;
int PixelMarquee(int width, int window,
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

  // The page drawn as pixels for a CFA835, in `region`'s forms of Chinese
  // and Japanese characters (DisplayWorker::SetFrame()):
  //
  //   說好的幸福呢            the title, 32 px
  //   周杰倫 · 魔杰座          artist · album, 16 px
  //   ▶ Spotify  1:23/3:45    the status row, as text mode draws it
  //
  // Long text scrolls, as in Render(). The status row is kStatusTop px down,
  // 2 px lower than in text mode (its font leaves a cell's bottom 2 px
  // blank), so it doesn't touch the line above.
  static constexpr int kStatusTop = (3 * cfa635::kCellHeight) + 2;
  cfa635::Frame Draw(const std::optional<media::NowPlaying>& playing,
                     Clock::time_point now, const cfa635::CjkFont& font,
                     cfa635::Region region);
  // Whether the last Draw() had text too long for its line: then it should
  // be drawn again every kScrollFrame.
  bool scrolling() const { return scrolling_; }

  // A key event; returns the command for the player, if the key is one and
  // the player offers it.
  static std::optional<media::Command> OnKey(
      const cfa635::KeyEvent& key,
      const std::optional<media::NowPlaying>& playing);

 private:
  // How long `playing`'s track has been showing at `now`: from the start
  // again when it changes, or after nothing played.
  Clock::duration Showing(const std::optional<media::NowPlaying>& playing,
                          Clock::time_point now);

  // The track last rendered or drawn, and when it started showing.
  std::array<std::string, 3> track_;
  Clock::time_point track_since_;
  bool scrolling_ = false;
};

}  // namespace lcdn

#endif  // LCDN_SRC_MEDIA_PANEL_H_
