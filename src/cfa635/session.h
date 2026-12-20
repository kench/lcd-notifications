#ifndef LCDN_SRC_CFA635_SESSION_H_
#define LCDN_SRC_CFA635_SESSION_H_

#include <chrono>
#include <functional>

#include "cfa635/packet.h"
#include "cfa635/transport.h"

namespace lcdn::cfa635 {

enum class CommandStatus : uint8_t {
  kOk,            // The display acknowledged the command.
  kRejected,      // It answered with an error packet: valid but not allowed.
  kNoResponse,    // No answer after every attempt.
  kDisconnected,  // The transport is gone.
};

struct CommandResult {
  CommandStatus status = CommandStatus::kNoResponse;
  // The response (or error) packet, when there was one.
  Packet response;
};

struct SessionOptions {
  // How long to wait for an answer before sending again: the CFA835 answers
  // within 500 ms, the CFA635 within 250 ms (their datasheets).
  std::chrono::milliseconds timeout{500};
  int attempts = 3;
};

// The datasheet's handshake: one command in flight at a time, each waiting
// for its response, retried on timeout. Reports (key presses) that arrive in
// between go to `on_report`.
class Session {
 public:
  using ReportHandler = std::function<void(const Packet&)>;

  explicit Session(Transport& transport, ReportHandler on_report = nullptr,
                   SessionOptions options = {});

  CommandResult Send(const Packet& command);

  // Reads for up to `duration`, handing any reports to the handler. False if
  // the transport is gone.
  bool Poll(std::chrono::milliseconds duration);

 private:
  // Reads once, waiting up to `timeout`, into the parser. False if the
  // transport is gone.
  bool ReadSome(std::chrono::milliseconds timeout);

  Transport& transport_;
  ReportHandler on_report_;
  SessionOptions options_;
  PacketParser parser_;
};

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_SESSION_H_
