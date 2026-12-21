#ifndef LCDN_SRC_CFA635_SESSION_H_
#define LCDN_SRC_CFA635_SESSION_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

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

  // Sends `command`, then `stream` raw, straight after it (the CFA835's
  // image streaming, command 40 subcommand 2), and waits for the answer,
  // which comes once the whole stream has arrived. Sent once, never retried:
  // a display still taking pixels would read a resent command as more of
  // them. kRejected, without sending anything, if `stream` isn't
  // IsStreamSafe().
  CommandResult SendWithStream(const Packet& command,
                               std::span<const uint8_t> stream);

  // Reads for up to `duration`, handing any reports to the handler. False if
  // the transport is gone.
  bool Poll(std::chrono::milliseconds duration);

 private:
  // Reads once, waiting up to `timeout`, into the parser. False if the
  // transport is gone.
  bool ReadSome(std::chrono::milliseconds timeout);
  // Waits up to the timeout for the answer to the command with `code`,
  // handing reports on. Nullopt if none came in time.
  std::optional<CommandResult> Await(uint8_t code);

  Transport& transport_;
  ReportHandler on_report_;
  SessionOptions options_;
  PacketParser parser_;
};

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_SESSION_H_
