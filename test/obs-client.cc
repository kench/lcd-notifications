#undef NDEBUG
#include <ixwebsocket/IXGetFreePort.h>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocketServer.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

#include "obs/client.h"
#include "obs/protocol.h"

namespace {

using lcdn::obs::Client;
using lcdn::obs::Connection;
using lcdn::obs::OutputState;
using lcdn::obs::Settings;
using nlohmann::json;
using std::chrono::milliseconds;

constexpr char kSalt[] = "lM1GncleQOaCu9lT1yeUZhFYnqhsLLP1G5lAGo3ixaI=";
constexpr char kChallenge[] = "+IxH4CnCiqpX1rM9scsNynZzbOe4KhDeYcTNS3PDaeY=";

// Waits up to five seconds for `done`.
bool WaitFor(const std::function<bool()>& done) {
  const auto deadline = std::chrono::steady_clock::now() + milliseconds(5000);
  while (std::chrono::steady_clock::now() < deadline) {
    if (done()) {
      return true;
    }
    std::this_thread::sleep_for(milliseconds(5));
  }
  return done();
}

std::string Event(const std::string& type, bool active,
                  const std::string& state) {
  return json{{"op", 5},
              {"d",
               {{"eventType", type},
                {"eventIntent", 64},
                {"eventData",
                 {{"outputActive", active},
                  {"outputState", "OBS_WEBSOCKET_OUTPUT_" + state}}}}}}
      .dump();
}

// A pretend OBS: Hello (asking for `password` if it isn't empty), checks
// Identify, answers status and start/stop requests, and sends the events OBS
// would.
class FakeObs {
 public:
  explicit FakeObs(std::string password, int port = ix::getFreePort())
      : password_(std::move(password)),
        port_(port),
        server_(port, "127.0.0.1") {
    server_.disablePerMessageDeflate();
    server_.setOnClientMessageCallback(
        [this](const std::shared_ptr<ix::ConnectionState>& /*state*/,
               ix::WebSocket& socket, const ix::WebSocketMessagePtr& message) {
          OnMessage(socket, *message);
        });
    const bool listening = server_.listenAndStart();
    assert(listening);
  }
  ~FakeObs() { server_.stop(); }

  FakeObs(const FakeObs&) = delete;
  FakeObs& operator=(const FakeObs&) = delete;

  int port() const { return port_; }
  int connections() const { return connections_; }
  std::vector<std::string> requests() const {
    const std::scoped_lock lock(mutex_);
    return requests_;
  }
  // Sends `text` to every connected client.
  void Broadcast(const std::string& text) {
    for (const auto& client : server_.getClients()) {
      client->sendText(text);
    }
  }
  void set_refuse_start(bool refuse) { refuse_start_ = refuse; }

 private:
  void OnMessage(ix::WebSocket& socket, const ix::WebSocketMessage& message) {
    if (message.type == ix::WebSocketMessageType::Open) {
      ++connections_;
      json d = {{"obsWebSocketVersion", "5.5.0"}, {"rpcVersion", 1}};
      if (!password_.empty()) {
        d["authentication"] = {{"challenge", kChallenge}, {"salt", kSalt}};
      }
      socket.sendText(json{{"op", 0}, {"d", d}}.dump());
      return;
    }
    if (message.type != ix::WebSocketMessageType::Message) {
      return;
    }
    const json in = json::parse(message.str);
    const json& d = in["d"];
    if (in["op"] == 1) {
      const bool ok =
          password_.empty() ||
          d.value("authentication", "") ==
              lcdn::obs::AuthenticationString(password_, kSalt, kChallenge);
      assert(d["eventSubscriptions"] == 65);
      if (!ok) {
        socket.close(lcdn::obs::kCloseAuthenticationFailed,
                     "Authentication failed.");
        return;
      }
      socket.sendText(
          json{{"op", 2}, {"d", {{"negotiatedRpcVersion", 1}}}}.dump());
      return;
    }
    if (in["op"] != 6) {
      return;
    }
    const std::string type = d["requestType"];
    {
      const std::scoped_lock lock(mutex_);
      requests_.push_back(type);
    }
    json status = {{"result", true}, {"code", 100}};
    json data = json::object();
    if (type == lcdn::obs::kGetStreamStatus) {
      data = {{"outputActive", streaming_.load()},
              {"outputReconnecting", false},
              {"outputTimecode", streaming_ ? "00:00:42.100" : "00:00:00.000"}};
    } else if (type == lcdn::obs::kGetRecordStatus) {
      data = {{"outputActive", false}, {"outputPaused", false}};
    } else if (type == lcdn::obs::kStartStream && refuse_start_) {
      status = {{"result", false}, {"code", 500}, {"comment", "Already live."}};
    }
    socket.sendText(json{{"op", 7},
                         {"d",
                          {{"requestType", type},
                           {"requestId", d["requestId"]},
                           {"requestStatus", status},
                           {"responseData", data}}}}
                        .dump());
    if (type == lcdn::obs::kStartStream && !refuse_start_) {
      socket.sendText(Event("StreamStateChanged", false, "STARTING"));
      streaming_ = true;
      socket.sendText(Event("StreamStateChanged", true, "STARTED"));
    } else if (type == lcdn::obs::kStopStream) {
      socket.sendText(Event("StreamStateChanged", true, "STOPPING"));
      streaming_ = false;
      socket.sendText(Event("StreamStateChanged", false, "STOPPED"));
    }
  }

  std::string password_;
  int port_;
  ix::WebSocketServer server_;
  std::atomic<int> connections_ = 0;
  std::atomic<bool> streaming_ = false;
  std::atomic<bool> refuse_start_ = false;
  mutable std::mutex mutex_;
  std::vector<std::string> requests_;
};

Settings At(int port, std::string password = "") {
  return Settings{.enabled = true,
                  .host = "127.0.0.1",
                  .port = port,
                  .password = std::move(password)};
}

void TestConnectsAndControlsTheStream() {
  FakeObs obs("");
  std::atomic<int> changes = 0;
  Client client([&] { ++changes; });
  assert(client.status().connection == Connection::kOff);
  assert(!client.Request(lcdn::obs::kStartStream));
  client.Start(At(obs.port()));
  assert(WaitFor(
      [&] { return client.status().connection == Connection::kConnected; }));
  assert(changes > 0);
  // Identified: it asks for both outputs' status.
  assert(WaitFor([&] { return obs.requests().size() >= 2; }));

  assert(client.Request(lcdn::obs::kStartStream));
  assert(WaitFor(
      [&] { return client.status().stream.state == OutputState::kStarted; }));
  assert(client.status().stream.active);
  client.PollStatus();
  assert(WaitFor(
      [&] { return client.status().stream.timecode == "00:00:42.100"; }));

  assert(client.Request(lcdn::obs::kStopStream));
  assert(WaitFor(
      [&] { return client.status().stream.state == OutputState::kStopped; }));
  assert(client.status().stream.timecode.empty());

  // A refused request leaves OBS's reason.
  obs.set_refuse_start(true);
  assert(client.Request(lcdn::obs::kStartStream));
  assert(WaitFor([&] {
    return client.status().last_error == "StartStream: Already live.";
  }));

  // OBS closing: waiting, then back when it returns (here, the same server).
  obs.Broadcast(R"({"op":5,"d":{"eventType":"ExitStarted","eventIntent":1}})");
  assert(WaitFor(
      [&] { return client.status().connection == Connection::kWaiting; }));
  client.Stop();
}

void TestPassword() {
  FakeObs obs("hunter2");
  Client client(nullptr);
  client.Start(At(obs.port(), "hunter2"));
  assert(WaitFor(
      [&] { return client.status().connection == Connection::kConnected; }));
  client.Stop();
}

void TestWrongPasswordStopsTrying() {
  FakeObs obs("hunter2");
  Client client(nullptr);
  client.Start(At(obs.port(), "hunter3"));
  assert(WaitFor([&] {
    return client.status().connection == Connection::kWrongPassword;
  }));
  // Retrying (every second or more) would connect again; it doesn't.
  std::this_thread::sleep_for(milliseconds(2500));
  assert(obs.connections() == 1);
  assert(client.status().connection == Connection::kWrongPassword);

  // New settings try again.
  client.Start(At(obs.port(), "hunter2"));
  assert(WaitFor(
      [&] { return client.status().connection == Connection::kConnected; }));
}

void TestMissingPassword() {
  FakeObs obs("hunter2");
  Client client(nullptr);
  client.Start(At(obs.port()));
  assert(WaitFor([&] {
    return client.status().connection == Connection::kNeedsPassword;
  }));
  std::this_thread::sleep_for(milliseconds(1500));
  assert(client.status().connection == Connection::kNeedsPassword);
  assert(obs.connections() == 1);
}

void TestWaitsForObs() {
  const int port = ix::getFreePort();
  Client client(nullptr);
  client.Start(At(port));
  std::this_thread::sleep_for(milliseconds(300));
  assert(client.status().connection == Connection::kWaiting);
  // OBS starts: the client finds it on its next try.
  FakeObs obs("", port);
  assert(WaitFor(
      [&] { return client.status().connection == Connection::kConnected; }));
  client.Stop();
}

void TestDisabled() {
  Client client(nullptr);
  Settings off = At(4455);
  off.enabled = false;
  client.Start(off);
  assert(client.status().connection == Connection::kOff);
  client.PollStatus();  // Nothing to poll; doesn't crash.
}

}  // namespace

int main() {
  ix::initNetSystem();
  TestConnectsAndControlsTheStream();
  TestPassword();
  TestWrongPasswordStopsTrying();
  TestMissingPassword();
  TestWaitsForObs();
  TestDisabled();
  ix::uninitNetSystem();
  return 0;
}
