#ifndef LCDN_SRC_MEDIA_NOW_PLAYING_H_
#define LCDN_SRC_MEDIA_NOW_PLAYING_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lcdn::media {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::milliseconds;

enum class PlaybackState : uint8_t { kStopped, kChanging, kPlaying, kPaused };

// What Windows says is playing (its media controls' current session): the
// player, the track, and where it is.
struct NowPlaying {
  // The player's app ID, as Windows gives it: "Spotify.exe",
  // "Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic".
  std::string app_id;
  // UTF-8; any of them may be empty.
  std::string title;
  std::string artist;
  std::string album;
  PlaybackState state = PlaybackState::kStopped;
  // The position at `as_of`, and the track's length; unknown for some
  // players and streams.
  std::optional<Milliseconds> position;
  std::optional<Milliseconds> duration;
  Clock::time_point as_of;
  // Which controls the player offers now.
  bool can_play_pause = false;
  bool can_next = false;
  bool can_previous = false;

  bool operator==(const NowPlaying&) const = default;
};

// What the keypad asks the player to do.
enum class Command : uint8_t { kPlayPause, kNext, kPrevious };

// A short name for the player: "Spotify" for "Spotify.exe", "ZuneMusic" for
// "Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic", "Media" if
// `app_id` is empty.
std::string PlayerName(std::string_view app_id);

// The position at `now`: it moves on while the track plays, and stops at
// the track's end.
std::optional<Milliseconds> PositionAt(const NowPlaying& playing,
                                       Clock::time_point now);

// "3:07" or "1:02:03".
std::string FormatTime(Milliseconds time);

// One line for the tray icon's tooltip, in UTF-8: "Spotify: Title - Artist",
// "Spotify: paused", or "Nothing playing".
std::string MediaSummary(const std::optional<NowPlaying>& playing);

}  // namespace lcdn::media

#endif  // LCDN_SRC_MEDIA_NOW_PLAYING_H_
