#include "media/now-playing.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace lcdn::media {

namespace {

bool EndsWithNoCase(std::string_view text, std::string_view suffix) {
  if (text.size() < suffix.size()) {
    return false;
  }
  return std::equal(suffix.begin(), suffix.end(),
                    text.end() - static_cast<std::ptrdiff_t>(suffix.size()),
                    [](char a, char b) {
                      return std::tolower(static_cast<unsigned char>(a)) ==
                             std::tolower(static_cast<unsigned char>(b));
                    });
}

}  // namespace

std::string PlayerName(std::string_view app_id) {
  // A packaged app: "<package family>!<app>"; the app's ID is the part after
  // the '!', often "Company.Product".
  if (const size_t bang = app_id.rfind('!'); bang != std::string_view::npos) {
    app_id.remove_prefix(bang + 1);
    if (const size_t dot = app_id.rfind('.'); dot != std::string_view::npos) {
      app_id.remove_prefix(dot + 1);
    }
  }
  // A desktop app: its .exe's name, sometimes with a path.
  if (const size_t slash = app_id.find_last_of("\\/");
      slash != std::string_view::npos) {
    app_id.remove_prefix(slash + 1);
  }
  if (EndsWithNoCase(app_id, ".exe")) {
    app_id.remove_suffix(4);
  }
  if (app_id.empty()) {
    return "Media";
  }
  std::string name(app_id);
  name[0] =
      static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
  return name;
}

std::optional<Milliseconds> PositionAt(const NowPlaying& playing,
                                       Clock::time_point now) {
  if (!playing.position) {
    return std::nullopt;
  }
  Milliseconds position = *playing.position;
  if (playing.state == PlaybackState::kPlaying && now > playing.as_of) {
    position += std::chrono::duration_cast<Milliseconds>(now - playing.as_of);
  }
  if (playing.duration) {
    position = std::min(position, *playing.duration);
  }
  return std::max(position, Milliseconds{0});
}

std::string FormatTime(Milliseconds time) {
  const auto seconds =
      std::chrono::duration_cast<std::chrono::seconds>(time).count();
  char text[24];
  if (seconds >= 3600) {
    std::snprintf(text, sizeof(text), "%lld:%02lld:%02lld",
                  static_cast<long long>(seconds / 3600),
                  static_cast<long long>(seconds / 60 % 60),
                  static_cast<long long>(seconds % 60));
  } else {
    std::snprintf(text, sizeof(text), "%lld:%02lld",
                  static_cast<long long>(seconds / 60),
                  static_cast<long long>(seconds % 60));
  }
  return text;
}

std::string MediaSummary(const std::optional<NowPlaying>& playing) {
  if (!playing) {
    return "Nothing playing";
  }
  std::string summary = PlayerName(playing->app_id) + ": ";
  if (playing->state == PlaybackState::kPaused) {
    return summary + "paused";
  }
  if (playing->state == PlaybackState::kStopped) {
    return summary + "stopped";
  }
  summary += playing->title.empty() ? "playing" : playing->title;
  if (!playing->artist.empty()) {
    summary += " - " + playing->artist;
  }
  return summary;
}

}  // namespace lcdn::media
