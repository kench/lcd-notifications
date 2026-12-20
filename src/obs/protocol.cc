#include "obs/protocol.h"

#include <array>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "obs/base64.h"
#include "obs/sha256.h"

namespace lcdn::obs {

namespace {

using nlohmann::json;

enum Op : int {
  kOpHello = 0,
  kOpIdentify = 1,
  kOpIdentified = 2,
  kOpEvent = 5,
  kOpRequest = 6,
  kOpRequestResponse = 7,
};

// Typed reads that never throw: nullopt if the key is missing or of another
// type.
const json* Find(const json& object, std::string_view key) {
  if (!object.is_object()) {
    return nullptr;
  }
  const auto it = object.find(key);
  return it == object.end() ? nullptr : &*it;
}

std::optional<std::string> GetString(const json& object, std::string_view key) {
  const json* value = Find(object, key);
  if (value == nullptr || !value->is_string()) {
    return std::nullopt;
  }
  return value->get<std::string>();
}

std::optional<bool> GetBool(const json& object, std::string_view key) {
  const json* value = Find(object, key);
  if (value == nullptr || !value->is_boolean()) {
    return std::nullopt;
  }
  return value->get<bool>();
}

std::optional<int> GetInt(const json& object, std::string_view key) {
  const json* value = Find(object, key);
  if (value == nullptr || !value->is_number_integer()) {
    return std::nullopt;
  }
  return value->get<int>();
}

std::string Base64Sha256(std::string_view text) {
  const Sha256Digest digest = Sha256(text);
  return Base64Encode(digest);
}

std::optional<Message> ParseHello(const json& d) {
  const std::optional<int> rpc_version = GetInt(d, "rpcVersion");
  if (!rpc_version) {
    return std::nullopt;
  }
  Hello hello{.rpc_version = *rpc_version, .challenge = {}, .salt = {}};
  if (const json* auth = Find(d, "authentication")) {
    hello.challenge = GetString(*auth, "challenge");
    hello.salt = GetString(*auth, "salt");
    if (!hello.challenge || !hello.salt) {
      return std::nullopt;
    }
  }
  return hello;
}

std::optional<Message> ParseEvent(const json& d) {
  const std::optional<std::string> type = GetString(d, "eventType");
  if (!type) {
    return std::nullopt;
  }
  if (*type == "ExitStarted") {
    return ExitStarted{};
  }
  const bool stream = *type == "StreamStateChanged";
  if (!stream && *type != "RecordStateChanged") {
    return Ignored{};
  }
  const json* data = Find(d, "eventData");
  const std::optional<bool> active =
      data != nullptr ? GetBool(*data, "outputActive") : std::nullopt;
  const std::optional<std::string> state =
      data != nullptr ? GetString(*data, "outputState") : std::nullopt;
  if (!active || !state) {
    return std::nullopt;
  }
  return OutputChanged{.output = stream ? Output::kStream : Output::kRecord,
                       .active = *active,
                       .state = ParseOutputState(*state)};
}

std::optional<Message> ParseRequestResponse(const json& d) {
  std::optional<std::string> type = GetString(d, "requestType");
  std::optional<std::string> id = GetString(d, "requestId");
  const json* status = Find(d, "requestStatus");
  const std::optional<bool> ok =
      status != nullptr ? GetBool(*status, "result") : std::nullopt;
  const std::optional<int> code =
      status != nullptr ? GetInt(*status, "code") : std::nullopt;
  if (!type || !id || !ok || !code) {
    return std::nullopt;
  }
  const bool stream = *type == kGetStreamStatus;
  if (*ok && (stream || *type == kGetRecordStatus)) {
    const json* data = Find(d, "responseData");
    const std::optional<bool> active =
        data != nullptr ? GetBool(*data, "outputActive") : std::nullopt;
    if (!active) {
      return std::nullopt;
    }
    return OutputStatus{
        .output = stream ? Output::kStream : Output::kRecord,
        .active = *active,
        .reconnecting =
            stream && GetBool(*data, "outputReconnecting").value_or(false),
        .paused = !stream && GetBool(*data, "outputPaused").value_or(false),
        .timecode = GetString(*data, "outputTimecode").value_or(""),
    };
  }
  return RequestResult{
      .request_type = std::move(*type),
      .request_id = std::move(*id),
      .ok = *ok,
      .code = *code,
      .comment = GetString(*status, "comment").value_or(""),
  };
}

}  // namespace

OutputState ParseOutputState(std::string_view text) {
  constexpr std::string_view kPrefix = "OBS_WEBSOCKET_OUTPUT_";
  if (!text.starts_with(kPrefix)) {
    return OutputState::kUnknown;
  }
  text.remove_prefix(kPrefix.size());
  constexpr std::array<std::pair<std::string_view, OutputState>, 8> kStates = {{
      {"STARTING", OutputState::kStarting},
      {"STARTED", OutputState::kStarted},
      {"STOPPING", OutputState::kStopping},
      {"STOPPED", OutputState::kStopped},
      {"RECONNECTING", OutputState::kReconnecting},
      {"RECONNECTED", OutputState::kReconnected},
      {"PAUSED", OutputState::kPaused},
      {"RESUMED", OutputState::kResumed},
  }};
  for (const auto& [name, state] : kStates) {
    if (text == name) {
      return state;
    }
  }
  return OutputState::kUnknown;
}

std::string AuthenticationString(std::string_view password,
                                 std::string_view salt,
                                 std::string_view challenge) {
  const std::string secret =
      Base64Sha256(std::string(password) + std::string(salt));
  return Base64Sha256(secret + std::string(challenge));
}

std::string IdentifyMessage(const std::optional<std::string>& authentication,
                            uint32_t event_subscriptions) {
  json d = {{"rpcVersion", kRpcVersion},
            {"eventSubscriptions", event_subscriptions}};
  if (authentication) {
    d["authentication"] = *authentication;
  }
  return json{{"op", kOpIdentify}, {"d", std::move(d)}}.dump();
}

std::string RequestMessage(std::string_view request_type,
                           std::string_view request_id) {
  return json{{"op", kOpRequest},
              {"d", {{"requestType", request_type}, {"requestId", request_id}}}}
      .dump();
}

std::optional<Message> ParseMessage(std::string_view text) {
  const json message = json::parse(text, nullptr, /*allow_exceptions=*/false);
  const std::optional<int> op = GetInt(message, "op");
  const json* d = Find(message, "d");
  if (!op || d == nullptr || !d->is_object()) {
    return std::nullopt;
  }
  switch (*op) {
    case kOpHello:
      return ParseHello(*d);
    case kOpIdentified: {
      const std::optional<int> version = GetInt(*d, "negotiatedRpcVersion");
      if (!version) {
        return std::nullopt;
      }
      return Identified{.negotiated_rpc_version = *version};
    }
    case kOpEvent:
      return ParseEvent(*d);
    case kOpRequestResponse:
      return ParseRequestResponse(*d);
    default:
      return Ignored{};
  }
}

}  // namespace lcdn::obs
