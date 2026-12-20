#ifndef LCDN_SRC_WINDOWS_MEDIA_WATCHER_H_
#define LCDN_SRC_WINDOWS_MEDIA_WATCHER_H_

#include <functional>
#include <memory>
#include <optional>

#include "media/now-playing.h"

namespace lcdn::windows {

// Follows what Windows says is playing: the current session of its media
// controls (Windows.Media.Control, the panel by the volume flyout), whichever
// app it is (Spotify, a browser, ...). It runs on its own thread, calls
// `on_change` from it after each change, and sends the keypad's commands to
// the player.
class MediaWatcher {
 public:
  explicit MediaWatcher(std::function<void()> on_change);
  ~MediaWatcher();
  MediaWatcher(const MediaWatcher&) = delete;
  MediaWatcher& operator=(const MediaWatcher&) = delete;

  void Start();
  void Stop();

  // nullopt if nothing is playing (no session).
  std::optional<media::NowPlaying> now_playing() const;

  // Sent from the watcher's thread; the change shows up as a new state.
  void Send(media::Command command);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_MEDIA_WATCHER_H_
