#include "media-panel.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/charset.h"
#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
#include "cfa635/packet.h"
#include "media/now-playing.h"

namespace lcdn {

namespace {

using media::Command;
using media::NowPlaying;
using media::PlaybackState;

constexpr auto kWidth = static_cast<size_t>(cfa635::kColumns);
// Between the end of scrolling text and its start coming round again.
constexpr std::string_view kMarqueeGap = "   ";

std::string_view StateMark(PlaybackState state) {
  switch (state) {
    case PlaybackState::kPlaying:
      return "\u25B6";  // ▶
    case PlaybackState::kPaused:
      return "||";
    case PlaybackState::kChanging:
      return "..";
    case PlaybackState::kStopped:
      break;
  }
  return "\u25A1";  // □
}

// "> Spotify  1:23/3:45": the state, the player, and the time on the right.
std::string StatusRow(const NowPlaying& playing,
                      MediaPanel::Clock::time_point now) {
  std::string time;
  if (const std::optional<media::Milliseconds> position =
          media::PositionAt(playing, now)) {
    time = media::FormatTime(*position);
    if (playing.duration && playing.duration->count() > 0 &&
        time.size() + 1 + media::FormatTime(*playing.duration).size() <= 11) {
      time += "/" + media::FormatTime(*playing.duration);
    }
  }
  std::string left = cfa635::ToCgrom(std::string(StateMark(playing.state)) +
                                     " " + media::PlayerName(playing.app_id));
  const size_t room = time.empty() ? kWidth : kWidth - time.size() - 1;
  if (left.size() > room) {
    left.resize(room);
  }
  left.resize(kWidth - time.size(), ' ');
  return left + time;
}

// Draws `text` at y across the frame, scrolling if it's too wide
// (PixelMarquee()); true if it is.
bool DrawMarquee(cfa635::Frame& frame, int y, std::string_view text,
                 const cfa635::CjkFont& font, cfa635::Region region, int size,
                 std::chrono::steady_clock::duration elapsed) {
  const int width = cfa635::LineWidth(text, font, region, size);
  const int x = -PixelMarquee(width, cfa635::kFrameWidth, elapsed);
  cfa635::DrawLine(frame, x, y, text, font, region, size);
  if (width <= cfa635::kFrameWidth) {
    return false;
  }
  cfa635::DrawLine(frame, x + width + kPixelMarqueeGap, y, text, font, region,
                   size);
  return true;
}

}  // namespace

int PixelMarquee(int width, int window,
                 std::chrono::steady_clock::duration elapsed) {
  if (width <= window) {
    return 0;
  }
  using std::chrono::milliseconds;
  const int loop = width + kPixelMarqueeGap;
  const milliseconds travel{(static_cast<int64_t>(loop) * 1000) /
                            kMarqueeSpeed};
  const milliseconds into_cycle =
      std::chrono::duration_cast<milliseconds>(
          elapsed < elapsed.zero() ? elapsed.zero() : elapsed) %
      (kMarqueeHold + travel);
  if (into_cycle < kMarqueeHold) {
    return 0;
  }
  return static_cast<int>(
      ((into_cycle - kMarqueeHold).count() * kMarqueeSpeed) / 1000);
}

std::string Marquee(std::string_view text, size_t width,
                    std::chrono::steady_clock::duration elapsed) {
  if (text.size() <= width) {
    std::string row(text);
    row.resize(width, ' ');
    return row;
  }
  const std::string loop = std::string(text) + std::string(kMarqueeGap);
  const auto cycle = kMarqueeHold + kMarqueeStep * loop.size();
  const auto into_cycle =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          elapsed < elapsed.zero() ? elapsed.zero() : elapsed) %
      cycle;
  size_t offset = 0;
  if (into_cycle >= kMarqueeHold) {
    offset = static_cast<size_t>((into_cycle - kMarqueeHold) / kMarqueeStep);
  }
  return (loop + loop).substr(offset, width);
}

MediaPanel::Clock::duration MediaPanel::Showing(
    const std::optional<NowPlaying>& playing, Clock::time_point now) {
  if (!playing) {
    track_ = {};
    return {};
  }
  const std::array<std::string, 3> track = {playing->title, playing->artist,
                                            playing->album};
  if (track != track_) {
    track_ = track;
    track_since_ = now;
  }
  return now - track_since_;
}

std::array<std::string, cfa635::kRows> MediaPanel::Render(
    const std::optional<NowPlaying>& playing, Clock::time_point now) {
  const Clock::duration showing = Showing(playing, now);
  std::array<std::string, cfa635::kRows> rows;
  if (!playing) {
    rows[0] = Marquee("Nothing playing", kWidth, {});
    for (size_t row = 1; row < rows.size(); ++row) {
      rows[row] = std::string(kWidth, ' ');
    }
    return rows;
  }
  rows[0] = StatusRow(*playing, now);
  rows[1] = Marquee(cfa635::ToCgrom(playing->title), kWidth, showing);
  rows[2] = Marquee(cfa635::ToCgrom(playing->artist), kWidth, showing);
  rows[3] = Marquee(cfa635::ToCgrom(playing->album), kWidth, showing);
  return rows;
}

cfa635::Frame MediaPanel::Draw(const std::optional<NowPlaying>& playing,
                               Clock::time_point now,
                               const cfa635::CjkFont& font,
                               cfa635::Region region) {
  const Clock::duration showing = Showing(playing, now);
  cfa635::Frame frame;
  scrolling_ = false;
  if (!playing) {
    cfa635::DrawText(frame, 0, 0, cfa635::ToCgrom("Nothing playing"));
    return frame;
  }
  std::string line = playing->artist;
  if (!line.empty() && !playing->album.empty()) {
    line += " \u00B7 ";  // ·
  }
  line += playing->album;
  const bool title_scrolls = DrawMarquee(frame, 0, playing->title, font, region,
                                         cfa635::kLargeText, showing);
  const bool line_scrolls = DrawMarquee(frame, cfa635::kLargeText, line, font,
                                        region, cfa635::kSmallText, showing);
  scrolling_ = title_scrolls || line_scrolls;
  cfa635::DrawTextAt(frame, 0, kStatusTop, StatusRow(*playing, now));
  return frame;
}

std::optional<Command> MediaPanel::OnKey(
    const cfa635::KeyEvent& key, const std::optional<NowPlaying>& playing) {
  if (!key.pressed || !playing) {
    return std::nullopt;
  }
  switch (key.key) {
    case cfa635::Key::kEnter:
      if (playing->can_play_pause) {
        return Command::kPlayPause;
      }
      break;
    case cfa635::Key::kUp:
      if (playing->can_previous) {
        return Command::kPrevious;
      }
      break;
    case cfa635::Key::kDown:
      if (playing->can_next) {
        return Command::kNext;
      }
      break;
    case cfa635::Key::kLeft:
    case cfa635::Key::kRight:
    case cfa635::Key::kExit:
      break;
  }
  return std::nullopt;
}

}  // namespace lcdn
