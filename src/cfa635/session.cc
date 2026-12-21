#include "cfa635/session.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/transport.h"

namespace lcdn::cfa635 {

namespace {

using Clock = std::chrono::steady_clock;

std::chrono::milliseconds Remaining(Clock::time_point deadline) {
  const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
      deadline - Clock::now());
  return left.count() > 0 ? left : std::chrono::milliseconds(0);
}

}  // namespace

Session::Session(Transport& transport, ReportHandler on_report,
                 SessionOptions options)
    : transport_(transport),
      on_report_(std::move(on_report)),
      options_(options) {}

bool Session::ReadSome(std::chrono::milliseconds timeout) {
  std::array<uint8_t, 64> buffer{};
  const std::optional<size_t> count = transport_.Read(buffer, timeout);
  if (!count) {
    return false;
  }
  parser_.Feed(std::span(buffer).first(*count));
  return true;
}

std::optional<CommandResult> Session::Await(uint8_t code) {
  const Clock::time_point deadline = Clock::now() + options_.timeout;
  while (true) {
    while (std::optional<Packet> packet = parser_.Next()) {
      if (packet->kind() == PacketKind::kReport) {
        if (on_report_) {
          on_report_(*packet);
        }
        continue;
      }
      // A late answer to an earlier command (one that timed out) has
      // another code: skip it.
      if (packet->code() != code) {
        continue;
      }
      if (packet->kind() == PacketKind::kResponse) {
        return CommandResult{.status = CommandStatus::kOk,
                             .response = std::move(*packet)};
      }
      if (packet->kind() == PacketKind::kError) {
        return CommandResult{.status = CommandStatus::kRejected,
                             .response = std::move(*packet)};
      }
    }
    const std::chrono::milliseconds left = Remaining(deadline);
    if (left.count() == 0) {
      return std::nullopt;
    }
    if (!ReadSome(left)) {
      return CommandResult{.status = CommandStatus::kDisconnected,
                           .response = {}};
    }
  }
}

CommandResult Session::Send(const Packet& command) {
  const std::optional<std::vector<uint8_t>> bytes = Encode(command);
  if (!bytes) {
    return {.status = CommandStatus::kRejected, .response = {}};
  }
  for (int attempt = 0; attempt < options_.attempts; ++attempt) {
    if (!transport_.Write(*bytes)) {
      return {.status = CommandStatus::kDisconnected, .response = {}};
    }
    if (std::optional<CommandResult> result = Await(command.code())) {
      return std::move(*result);
    }
  }
  return {.status = CommandStatus::kNoResponse, .response = {}};
}

CommandResult Session::SendWithStream(const Packet& command,
                                      std::span<const uint8_t> stream) {
  const std::optional<std::vector<uint8_t>> bytes = Encode(command);
  if (!bytes || !IsStreamSafe(stream)) {
    return {.status = CommandStatus::kRejected, .response = {}};
  }
  if (!transport_.Write(*bytes) || !transport_.Write(stream)) {
    return {.status = CommandStatus::kDisconnected, .response = {}};
  }
  if (std::optional<CommandResult> result = Await(command.code())) {
    return std::move(*result);
  }
  return {.status = CommandStatus::kNoResponse, .response = {}};
}

bool Session::Poll(std::chrono::milliseconds duration) {
  const Clock::time_point deadline = Clock::now() + duration;
  do {
    if (!ReadSome(Remaining(deadline))) {
      return false;
    }
    while (std::optional<Packet> packet = parser_.Next()) {
      if (packet->kind() == PacketKind::kReport && on_report_) {
        on_report_(*packet);
      }
    }
  } while (Remaining(deadline).count() > 0);
  return true;
}

}  // namespace lcdn::cfa635
