#include "obs/client.h"

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <ixwebsocket/IXWebSocketMessage.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "obs/protocol.h"

namespace lcdn::obs {

namespace {

// How long ixwebsocket waits between tries while OBS isn't reachable.
constexpr uint32_t kMinRetryMs = 1000;
constexpr uint32_t kMaxRetryMs = 5000;

// What an output's status answer says its state is. A starting output isn't
// active yet, so it stays starting until it is.
OutputState StateFromStatus(const OutputStatus& status, OutputState current) {
  if (status.active) {
    if (status.reconnecting) {
      return OutputState::kReconnecting;
    }
    return status.paused ? OutputState::kPaused : OutputState::kStarted;
  }
  return current == OutputState::kStarting ? current : OutputState::kStopped;
}

}  // namespace

Client::Client(std::function<void()> on_change)
    : on_change_(std::move(on_change)) {
  // WSAStartup on Windows; nothing elsewhere.
  ix::initNetSystem();
}

Client::~Client() {
  Stop();
  ix::uninitNetSystem();
}

void Client::Start(Settings settings) {
  Stop();
  {
    const std::scoped_lock lock(mutex_);
    password_ = std::move(settings.password);
    status_ = Status{.connection = settings.enabled ? Connection::kWaiting
                                                    : Connection::kOff,
                     .stream = {},
                     .record = {},
                     .last_error = {}};
  }
  if (on_change_) {
    on_change_();
  }
  if (!settings.enabled) {
    return;
  }
  socket_ = std::make_unique<ix::WebSocket>();
  socket_->setUrl("ws://" + settings.host + ":" +
                  std::to_string(settings.port));
  socket_->addSubProtocol(kSubprotocol);
  socket_->disablePerMessageDeflate();
  socket_->setMinWaitBetweenReconnectionRetries(kMinRetryMs);
  socket_->setMaxWaitBetweenReconnectionRetries(kMaxRetryMs);
  socket_->setOnMessageCallback(
      [this](const ix::WebSocketMessagePtr& message) { OnMessage(*message); });
  socket_->start();
}

void Client::Stop() {
  if (socket_) {
    socket_->stop();
    socket_.reset();
  }
}

Status Client::status() const {
  const std::scoped_lock lock(mutex_);
  return status_;
}

bool Client::Send(const std::string& text) {
  return socket_ && socket_->sendText(text).success;
}

bool Client::Request(std::string_view request_type) {
  std::string id;
  {
    const std::scoped_lock lock(mutex_);
    if (status_.connection != Connection::kConnected) {
      return false;
    }
    id = "lcdn-" + std::to_string(next_request_id_++);
  }
  return Send(RequestMessage(request_type, id));
}

void Client::PollStatus() {
  Request(kGetStreamStatus);
  Request(kGetRecordStatus);
}

void Client::Update(const std::function<void(Status&)>& change) {
  {
    const std::scoped_lock lock(mutex_);
    change(status_);
  }
  if (on_change_) {
    on_change_();
  }
}

void Client::OnMessage(const ix::WebSocketMessage& message) {
  switch (message.type) {
    case ix::WebSocketMessageType::Open:
      Update([](Status& s) { s.connection = Connection::kConnecting; });
      break;
    case ix::WebSocketMessageType::Message:
      OnText(message.str);
      break;
    case ix::WebSocketMessageType::Close: {
      const uint16_t code = message.closeInfo.code;
      const bool final_close = code == kCloseAuthenticationFailed ||
                               code == kCloseUnsupportedRpcVersion ||
                               code == kCloseSessionInvalidated;
      if (final_close) {
        // Trying again can't help: wait for new settings.
        socket_->disableAutomaticReconnection();
      }
      Update([code, final_close](Status& s) {
        // A missing password closes the socket from our side; keep saying so.
        if (s.connection == Connection::kNeedsPassword) {
          return;
        }
        if (code == kCloseAuthenticationFailed) {
          s.connection = Connection::kWrongPassword;
        } else {
          s.connection =
              final_close ? Connection::kRefused : Connection::kWaiting;
        }
        s.stream = {};
        s.record = {};
      });
      break;
    }
    case ix::WebSocketMessageType::Error:
      Update([](Status& s) {
        if (s.connection != Connection::kNeedsPassword) {
          s.connection = Connection::kWaiting;
        }
      });
      break;
    default:
      break;
  }
}

void Client::OnText(const std::string& text) {
  const std::optional<Message> message = ParseMessage(text);
  if (!message) {
    return;
  }
  if (const auto* hello = std::get_if<Hello>(&*message)) {
    std::optional<std::string> authentication;
    if (hello->challenge && hello->salt) {
      std::string password;
      {
        const std::scoped_lock lock(mutex_);
        password = password_;
      }
      if (password.empty()) {
        socket_->disableAutomaticReconnection();
        Update([](Status& s) { s.connection = Connection::kNeedsPassword; });
        socket_->close();
        return;
      }
      authentication =
          AuthenticationString(password, *hello->salt, *hello->challenge);
    }
    Send(
        IdentifyMessage(authentication, kSubscribeGeneral | kSubscribeOutputs));
  } else if (std::holds_alternative<Identified>(*message)) {
    Update([](Status& s) { s.connection = Connection::kConnected; });
    PollStatus();
  } else if (const auto* changed = std::get_if<OutputChanged>(&*message)) {
    Update([changed](Status& s) {
      OutputView& view =
          changed->output == Output::kStream ? s.stream : s.record;
      view.state = changed->state;
      view.active = changed->active;
      if (!changed->active) {
        view.timecode.clear();
      }
    });
  } else if (const auto* status = std::get_if<OutputStatus>(&*message)) {
    Update([status](Status& s) {
      OutputView& view =
          status->output == Output::kStream ? s.stream : s.record;
      view.state = StateFromStatus(*status, view.state);
      view.active = status->active;
      view.timecode = status->active ? status->timecode : "";
    });
  } else if (const auto* result = std::get_if<RequestResult>(&*message)) {
    if (!result->ok) {
      Update([result](Status& s) {
        s.last_error = result->request_type + ": " +
                       (result->comment.empty() ? std::to_string(result->code)
                                                : result->comment);
      });
    }
  } else if (std::holds_alternative<ExitStarted>(*message)) {
    // OBS is closing; the socket closes next and ixwebsocket keeps trying.
    Update([](Status& s) {
      s.connection = Connection::kWaiting;
      s.stream = {};
      s.record = {};
    });
  }
}

}  // namespace lcdn::obs
