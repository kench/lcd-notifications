#ifndef LCDN_SRC_OBS_PROTOCOL_H_
#define LCDN_SRC_OBS_PROTOCOL_H_

// obs-websocket 5 (OBS Studio 28 and later): the JSON messages this app sends
// and the ones it reads. See docs/generated/protocol.md in
// obsproject/obs-websocket.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace lcdn::obs {

inline constexpr int kRpcVersion = 1;
// OBS's default port (Tools > WebSocket Server Settings).
inline constexpr int kDefaultPort = 4455;
inline constexpr char kSubprotocol[] = "obswebsocket.json";

// Event subscriptions: General (ExitStarted) and Outputs (stream and record
// state).
inline constexpr uint32_t kSubscribeGeneral = 1U << 0U;
inline constexpr uint32_t kSubscribeOutputs = 1U << 6U;

// WebSocket close codes the server uses that change what the client does.
inline constexpr uint16_t kCloseAuthenticationFailed = 4009;
inline constexpr uint16_t kCloseUnsupportedRpcVersion = 4010;
// "You must not automatically reconnect."
inline constexpr uint16_t kCloseSessionInvalidated = 4011;

// The request types this app sends.
inline constexpr char kGetStreamStatus[] = "GetStreamStatus";
inline constexpr char kGetRecordStatus[] = "GetRecordStatus";
inline constexpr char kStartStream[] = "StartStream";
inline constexpr char kStopStream[] = "StopStream";
inline constexpr char kStartRecord[] = "StartRecord";
inline constexpr char kStopRecord[] = "StopRecord";

enum class Output : uint8_t { kStream, kRecord };

// ObsOutputState, without its OBS_WEBSOCKET_OUTPUT_ prefix.
enum class OutputState : uint8_t {
  kUnknown,
  kStarting,
  kStarted,
  kStopping,
  kStopped,
  kReconnecting,
  kReconnected,
  kPaused,
  kResumed,
};

OutputState ParseOutputState(std::string_view text);

// obs-websocket's authentication string: base64(sha256(base64(sha256(
// password + salt)) + challenge)).
std::string AuthenticationString(std::string_view password,
                                 std::string_view salt,
                                 std::string_view challenge);

// Op 1. `authentication` only when Hello asked for it.
std::string IdentifyMessage(const std::optional<std::string>& authentication,
                            uint32_t event_subscriptions);
// Op 6, with no request data.
std::string RequestMessage(std::string_view request_type,
                           std::string_view request_id);

// Op 0. `challenge` and `salt` are set when the server wants a password.
struct Hello {
  int rpc_version = 0;
  std::optional<std::string> challenge;
  std::optional<std::string> salt;
};

// Op 2.
struct Identified {
  int negotiated_rpc_version = 0;
};

// StreamStateChanged or RecordStateChanged.
struct OutputChanged {
  Output output = Output::kStream;
  bool active = false;
  OutputState state = OutputState::kUnknown;
};

// ExitStarted: OBS is closing.
struct ExitStarted {};

// A successful GetStreamStatus or GetRecordStatus answer.
struct OutputStatus {
  Output output = Output::kStream;
  bool active = false;
  // Stream only.
  bool reconnecting = false;
  // Record only.
  bool paused = false;
  // "HH:MM:SS.mmm".
  std::string timecode;
};

// Any other request's answer, or a failed status request.
struct RequestResult {
  std::string request_type;
  std::string request_id;
  bool ok = false;
  int code = 0;
  std::string comment;
};

// A well-formed message this app doesn't use (other events, ops).
struct Ignored {};

using Message = std::variant<Hello, Identified, OutputChanged, ExitStarted,
                             OutputStatus, RequestResult, Ignored>;

// Nullopt if `text` isn't JSON or lacks a field the message must have.
std::optional<Message> ParseMessage(std::string_view text);

}  // namespace lcdn::obs

#endif  // LCDN_SRC_OBS_PROTOCOL_H_
