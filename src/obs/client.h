#ifndef LCDN_SRC_OBS_CLIENT_H_
#define LCDN_SRC_OBS_CLIENT_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "obs/protocol.h"

namespace ix {
class WebSocket;
struct WebSocketMessage;
}  // namespace ix

namespace lcdn::obs {

struct Settings {
  bool enabled = true;
  std::string host = "localhost";
  int port = kDefaultPort;
  // obs-websocket's server password; empty if authentication is off. Never
  // logged or shown.
  std::string password;
};

enum class Connection : uint8_t {
  kOff,            // Not enabled in the settings.
  kWaiting,        // OBS isn't reachable (not running?); trying again.
  kConnecting,     // Connected, identifying.
  kConnected,      // Identified: state and requests work.
  kNeedsPassword,  // OBS wants a password and none is set.
  kWrongPassword,  // OBS turned the password down.
  kRefused,        // OBS turned the connection down otherwise.
};

struct OutputView {
  OutputState state = OutputState::kStopped;
  bool active = false;
  // "HH:MM:SS.mmm" from the last status poll; empty if not active.
  std::string timecode;
};

struct Status {
  Connection connection = Connection::kOff;
  OutputView stream;
  OutputView record;
  // The last failed request's reason, from OBS.
  std::string last_error;
};

// A connection to OBS Studio's WebSocket server (obs-websocket 5), on
// ixwebsocket's own thread: identifies (with the password if OBS asks),
// follows the stream and record state, and reconnects whenever OBS comes
// back, except after a refused password. `on_change` is called on that
// thread whenever status() changed; the app uses it to wake its UI thread.
class Client {
 public:
  explicit Client(std::function<void()> on_change);
  ~Client();

  Client(const Client&) = delete;
  Client& operator=(const Client&) = delete;

  // (Re)connects with these settings, or stops if they're disabled.
  void Start(Settings settings);
  // Closes the connection and waits for ixwebsocket's thread.
  void Stop();

  Status status() const;

  // Sends a request with no data (kStartStream, ...). False if not
  // connected.
  bool Request(std::string_view request_type);
  // Asks for the stream and record status, for their timecodes. Nothing if
  // not connected.
  void PollStatus();

 private:
  void OnMessage(const ix::WebSocketMessage& message);
  void OnText(const std::string& text);
  // Sends under the lock-free path; false if the socket isn't open.
  bool Send(const std::string& text);
  // Updates the status under the lock, then reports the change.
  void Update(const std::function<void(Status&)>& change);

  std::function<void()> on_change_;
  std::unique_ptr<ix::WebSocket> socket_;

  mutable std::mutex mutex_;
  Status status_;
  std::string password_;
  uint64_t next_request_id_ = 1;
};

}  // namespace lcdn::obs

#endif  // LCDN_SRC_OBS_CLIENT_H_
