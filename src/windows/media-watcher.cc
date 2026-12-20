#include "windows/media-watcher.h"

#include <windows.h>
// windows.h defines GetCurrentTime, a name C++/WinRT uses.
#undef GetCurrentTime

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include "media/now-playing.h"

namespace lcdn::windows {

namespace {

using winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession;
using winrt::Windows::Media::Control::
    GlobalSystemMediaTransportControlsSessionManager;
using winrt::Windows::Media::Control::
    GlobalSystemMediaTransportControlsSessionPlaybackStatus;

// Read again this often even without an event, in case one was missed.
constexpr DWORD kRefreshMs = 5000;
// After Windows refused the session manager (rare), try again this often.
constexpr DWORD kRetryMs = 10000;

media::PlaybackState ToState(
    GlobalSystemMediaTransportControlsSessionPlaybackStatus status) {
  using Status = GlobalSystemMediaTransportControlsSessionPlaybackStatus;
  switch (status) {
    case Status::Playing:
      return media::PlaybackState::kPlaying;
    case Status::Paused:
      return media::PlaybackState::kPaused;
    case Status::Opened:
    case Status::Changing:
      return media::PlaybackState::kChanging;
    default:
      return media::PlaybackState::kStopped;
  }
}

media::NowPlaying Read(
    const GlobalSystemMediaTransportControlsSession& session) {
  media::NowPlaying playing;
  playing.app_id = winrt::to_string(session.SourceAppUserModelId());

  const auto properties = session.TryGetMediaPropertiesAsync().get();
  if (properties) {
    playing.title = winrt::to_string(properties.Title());
    playing.artist = winrt::to_string(properties.Artist());
    playing.album = winrt::to_string(properties.AlbumTitle());
  }

  const auto info = session.GetPlaybackInfo();
  if (info) {
    playing.state = ToState(info.PlaybackStatus());
    const auto controls = info.Controls();
    playing.can_play_pause = controls.IsPlayPauseToggleEnabled();
    playing.can_next = controls.IsNextEnabled();
    playing.can_previous = controls.IsPreviousEnabled();
  }

  // The position as of the player's last report; PositionAt() moves it on.
  const auto timeline = session.GetTimelineProperties();
  playing.as_of = media::Clock::now();
  if (timeline) {
    const auto length = timeline.EndTime() - timeline.StartTime();
    if (length.count() > 0) {
      playing.duration =
          std::chrono::duration_cast<media::Milliseconds>(length);
      playing.position = std::chrono::duration_cast<media::Milliseconds>(
          timeline.Position() - timeline.StartTime());
      const winrt::Windows::Foundation::DateTime updated =
          timeline.LastUpdatedTime();
      if (updated.time_since_epoch().count() != 0) {
        const auto age = winrt::clock::now() - updated;
        if (age > age.zero() && age < std::chrono::hours{24}) {
          playing.as_of -=
              std::chrono::duration_cast<media::Clock::duration>(age);
        }
      }
    }
  }
  return playing;
}

void Run(const GlobalSystemMediaTransportControlsSession& session,
         media::Command command) {
  switch (command) {
    case media::Command::kPlayPause:
      session.TryTogglePlayPauseAsync().get();
      break;
    case media::Command::kNext:
      session.TrySkipNextAsync().get();
      break;
    case media::Command::kPrevious:
      session.TrySkipPreviousAsync().get();
      break;
  }
}

}  // namespace

struct MediaWatcher::Impl {
  std::function<void()> on_change;
  std::thread thread;
  // Auto-reset: set by Windows' events, Send() and Stop().
  HANDLE wake = nullptr;
  std::atomic<bool> stopping{false};
  // Set when Windows' current session changes: watch the new one's events.
  std::atomic<bool> session_changed{true};

  mutable std::mutex mutex;
  std::optional<media::NowPlaying> now_playing;
  std::deque<media::Command> commands;

  void Wake() { SetEvent(wake); }
  void Publish(std::optional<media::NowPlaying> playing);
  void Loop();
  void Watch(GlobalSystemMediaTransportControlsSessionManager& manager);
};

void MediaWatcher::Impl::Publish(std::optional<media::NowPlaying> playing) {
  {
    std::scoped_lock lock(mutex);
    if (now_playing == playing) {
      return;
    }
    now_playing = std::move(playing);
  }
  on_change();
}

// Calls into Windows (and the player, across processes) throw
// winrt::hresult_error when a player quits mid-call: such errors are caught
// here and the loop reads the state again. Nothing else in the app uses
// exceptions; C++/WinRT reports errors no other way.
void MediaWatcher::Impl::Loop() {
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  while (!stopping) {
    try {
      auto manager =
          GlobalSystemMediaTransportControlsSessionManager::RequestAsync()
              .get();
      Watch(manager);
    } catch (const winrt::hresult_error&) {
      Publish(std::nullopt);
      WaitForSingleObject(wake, kRetryMs);
    }
  }
  winrt::uninit_apartment();
}

void MediaWatcher::Impl::Watch(
    GlobalSystemMediaTransportControlsSessionManager& manager) {
  const auto on_event = [this](const auto&, const auto&) { Wake(); };
  const auto session_event = [this](const auto&, const auto&) {
    session_changed = true;
    Wake();
  };
  const auto current_changed =
      manager.CurrentSessionChanged(winrt::auto_revoke, session_event);
  const auto sessions_changed =
      manager.SessionsChanged(winrt::auto_revoke, session_event);

  GlobalSystemMediaTransportControlsSession session = nullptr;
  GlobalSystemMediaTransportControlsSession::MediaPropertiesChanged_revoker
      properties_changed;
  GlobalSystemMediaTransportControlsSession::PlaybackInfoChanged_revoker
      playback_changed;
  GlobalSystemMediaTransportControlsSession::TimelinePropertiesChanged_revoker
      timeline_changed;

  while (!stopping) {
    if (session_changed.exchange(false)) {
      properties_changed.revoke();
      playback_changed.revoke();
      timeline_changed.revoke();
      session = manager.GetCurrentSession();
      if (session) {
        properties_changed =
            session.MediaPropertiesChanged(winrt::auto_revoke, on_event);
        playback_changed =
            session.PlaybackInfoChanged(winrt::auto_revoke, on_event);
        timeline_changed =
            session.TimelinePropertiesChanged(winrt::auto_revoke, on_event);
      }
    }

    std::deque<media::Command> to_run;
    {
      std::scoped_lock lock(mutex);
      to_run.swap(commands);
    }
    try {
      if (session) {
        for (const media::Command command : to_run) {
          Run(session, command);
        }
        Publish(Read(session));
      } else {
        Publish(std::nullopt);
      }
    } catch (const winrt::hresult_error&) {
      // The player went away mid-call; its session's end comes as an event.
      session_changed = true;
    }
    WaitForSingleObject(wake, kRefreshMs);
  }
}

MediaWatcher::MediaWatcher(std::function<void()> on_change)
    : impl_(std::make_unique<Impl>()) {
  impl_->on_change = std::move(on_change);
  impl_->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

MediaWatcher::~MediaWatcher() {
  Stop();
  if (impl_->wake != nullptr) {
    CloseHandle(impl_->wake);
  }
}

void MediaWatcher::Start() {
  if (impl_->thread.joinable() || impl_->wake == nullptr) {
    return;
  }
  impl_->stopping = false;
  impl_->thread = std::thread([impl = impl_.get()] { impl->Loop(); });
}

void MediaWatcher::Stop() {
  if (!impl_->thread.joinable()) {
    return;
  }
  impl_->stopping = true;
  impl_->Wake();
  impl_->thread.join();
}

std::optional<media::NowPlaying> MediaWatcher::now_playing() const {
  std::scoped_lock lock(impl_->mutex);
  return impl_->now_playing;
}

void MediaWatcher::Send(media::Command command) {
  {
    std::scoped_lock lock(impl_->mutex);
    impl_->commands.push_back(command);
  }
  impl_->Wake();
}

}  // namespace lcdn::windows
