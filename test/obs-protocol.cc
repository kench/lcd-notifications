#undef NDEBUG
#include <cassert>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <variant>

#include "obs/protocol.h"

namespace {

using lcdn::obs::Message;
using lcdn::obs::OutputState;
using lcdn::obs::ParseMessage;
using nlohmann::json;

void TestAuthenticationString() {
  // Worked out separately (Python's hashlib and base64).
  assert(lcdn::obs::AuthenticationString(
             "supersecretpassword",
             "lM1GncleQOaCu9lT1yeUZhFYnqhsLLP1G5lAGo3ixaI=",
             "+IxH4CnCiqpX1rM9scsNynZzbOe4KhDeYcTNS3PDaeY=") ==
         "1Ct943GAT+6YQUUX47Ia/ncufilbe6+oD6lY+5kaCu4=");
}

void TestBuilders() {
  const json identify = json::parse(lcdn::obs::IdentifyMessage("secret", 65));
  assert(identify["op"] == 1);
  assert(identify["d"]["rpcVersion"] == 1);
  assert(identify["d"]["eventSubscriptions"] == 65);
  assert(identify["d"]["authentication"] == "secret");
  const json open = json::parse(lcdn::obs::IdentifyMessage(std::nullopt, 64));
  assert(!open["d"].contains("authentication"));

  const json request =
      json::parse(lcdn::obs::RequestMessage("StartStream", "lcdn-7"));
  assert(request["op"] == 6);
  assert(request["d"]["requestType"] == "StartStream");
  assert(request["d"]["requestId"] == "lcdn-7");
}

void TestOutputStates() {
  assert(lcdn::obs::ParseOutputState("OBS_WEBSOCKET_OUTPUT_STARTED") ==
         OutputState::kStarted);
  assert(lcdn::obs::ParseOutputState("OBS_WEBSOCKET_OUTPUT_RECONNECTING") ==
         OutputState::kReconnecting);
  assert(lcdn::obs::ParseOutputState("OBS_WEBSOCKET_OUTPUT_RESUMED") ==
         OutputState::kResumed);
  assert(lcdn::obs::ParseOutputState("OBS_WEBSOCKET_OUTPUT_EXPLODED") ==
         OutputState::kUnknown);
  assert(lcdn::obs::ParseOutputState("STARTED") == OutputState::kUnknown);
}

void TestHello() {
  const std::optional<Message> open = ParseMessage(
      R"({"op":0,"d":{"obsWebSocketVersion":"5.5.0","rpcVersion":1}})");
  assert(open.has_value());
  const auto& hello = std::get<lcdn::obs::Hello>(*open);
  assert(hello.rpc_version == 1);
  assert(!hello.challenge && !hello.salt);

  const std::optional<Message> locked = ParseMessage(
      R"({"op":0,"d":{"rpcVersion":1,"authentication":{"challenge":"c","salt":"s"}}})");
  const auto& auth = std::get<lcdn::obs::Hello>(*locked);
  assert(auth.challenge == "c" && auth.salt == "s");

  assert(!ParseMessage(
      R"({"op":0,"d":{"rpcVersion":1,"authentication":{"salt":"s"}}})"));
  assert(!ParseMessage(R"({"op":0,"d":{"rpcVersion":"1"}})"));
}

void TestIdentified() {
  const std::optional<Message> identified =
      ParseMessage(R"({"op":2,"d":{"negotiatedRpcVersion":1}})");
  assert(std::get<lcdn::obs::Identified>(*identified).negotiated_rpc_version ==
         1);
  assert(!ParseMessage(R"({"op":2,"d":{}})"));
}

void TestEvents() {
  const std::optional<Message> stream = ParseMessage(
      R"({"op":5,"d":{"eventType":"StreamStateChanged","eventIntent":64,
          "eventData":{"outputActive":true,"outputState":"OBS_WEBSOCKET_OUTPUT_STARTED"}}})");
  const auto& live = std::get<lcdn::obs::OutputChanged>(*stream);
  assert(live.output == lcdn::obs::Output::kStream);
  assert(live.active && live.state == OutputState::kStarted);

  const std::optional<Message> record = ParseMessage(
      R"({"op":5,"d":{"eventType":"RecordStateChanged","eventIntent":64,
          "eventData":{"outputActive":false,"outputState":"OBS_WEBSOCKET_OUTPUT_STOPPED",
                       "outputPath":"C:/Videos/a.mkv"}}})");
  const auto& stopped = std::get<lcdn::obs::OutputChanged>(*record);
  assert(stopped.output == lcdn::obs::Output::kRecord);
  assert(!stopped.active && stopped.state == OutputState::kStopped);

  assert(std::holds_alternative<lcdn::obs::ExitStarted>(*ParseMessage(
      R"({"op":5,"d":{"eventType":"ExitStarted","eventIntent":1}})")));
  assert(std::holds_alternative<lcdn::obs::Ignored>(*ParseMessage(
      R"({"op":5,"d":{"eventType":"CurrentProgramSceneChanged","eventData":{}}})")));
  assert(!ParseMessage(R"({"op":5,"d":{"eventType":"StreamStateChanged"}})"));
  assert(!ParseMessage(R"({"op":5,"d":{}})"));
}

void TestResponses() {
  const std::optional<Message> stream = ParseMessage(
      R"({"op":7,"d":{"requestType":"GetStreamStatus","requestId":"lcdn-1",
          "requestStatus":{"result":true,"code":100},
          "responseData":{"outputActive":true,"outputReconnecting":true,
                          "outputTimecode":"01:02:03.456"}}})");
  const auto& live = std::get<lcdn::obs::OutputStatus>(*stream);
  assert(live.output == lcdn::obs::Output::kStream);
  assert(live.active && live.reconnecting && !live.paused);
  assert(live.timecode == "01:02:03.456");

  const std::optional<Message> record = ParseMessage(
      R"({"op":7,"d":{"requestType":"GetRecordStatus","requestId":"lcdn-2",
          "requestStatus":{"result":true,"code":100},
          "responseData":{"outputActive":true,"outputPaused":true}}})");
  const auto& paused = std::get<lcdn::obs::OutputStatus>(*record);
  assert(paused.output == lcdn::obs::Output::kRecord);
  assert(paused.paused && paused.timecode.empty());

  const std::optional<Message> refused = ParseMessage(
      R"({"op":7,"d":{"requestType":"StartStream","requestId":"lcdn-3",
          "requestStatus":{"result":false,"code":500,"comment":"already live"}}})");
  const auto& result = std::get<lcdn::obs::RequestResult>(*refused);
  assert(!result.ok && result.code == 500 && result.comment == "already live");
  assert(result.request_type == "StartStream" && result.request_id == "lcdn-3");

  // A failed status request is a plain result, not a status.
  assert(std::holds_alternative<lcdn::obs::RequestResult>(*ParseMessage(
      R"({"op":7,"d":{"requestType":"GetStreamStatus","requestId":"x",
          "requestStatus":{"result":false,"code":207}}})")));
  assert(!ParseMessage(
      R"({"op":7,"d":{"requestType":"GetStreamStatus","requestId":"x",
          "requestStatus":{"result":true,"code":100},"responseData":{}}})"));
  assert(!ParseMessage(R"({"op":7,"d":{"requestType":"StartStream"}})"));
}

void TestMalformed() {
  assert(!ParseMessage("not json"));
  assert(!ParseMessage("[1,2]"));
  assert(!ParseMessage(R"({"op":"0","d":{}})"));
  assert(!ParseMessage(R"({"op":0})"));
  assert(!ParseMessage(R"({"op":0,"d":[]})"));
  assert(std::holds_alternative<lcdn::obs::Ignored>(
      *ParseMessage(R"({"op":9,"d":{"requestId":"b","results":[]}})")));
}

}  // namespace

int main() {
  TestAuthenticationString();
  TestBuilders();
  TestOutputStates();
  TestHello();
  TestIdentified();
  TestEvents();
  TestResponses();
  TestMalformed();
  return 0;
}
