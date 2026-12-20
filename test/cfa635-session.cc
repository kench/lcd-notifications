#undef NDEBUG
#include <cassert>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "cfa635/packet.h"
#include "cfa635/session.h"
#include "cfa635/transport.h"
#include "fake-cfa635.h"

namespace {

using lcdn::cfa635::CommandResult;
using lcdn::cfa635::CommandStatus;
using lcdn::cfa635::Packet;
using lcdn::cfa635::Session;
using lcdn::cfa635::SessionOptions;
using lcdn::testing::FakeCfa635;

// Short, so the tests that wait for no answer stay quick.
constexpr SessionOptions kFast{.timeout = std::chrono::milliseconds(20),
                               .attempts = 3};

void TestPingIsAnswered() {
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  const std::vector<uint8_t> payload = {'h', 'i'};
  const CommandResult result = session.Send(*lcdn::cfa635::Ping(payload));
  assert(result.status == CommandStatus::kOk);
  assert(result.response.type == 0x40);
  assert(result.response.data == payload);
  assert(display.count(lcdn::cfa635::kPing) == 1);
}

void TestReportsDuringACommandAreHandedOn() {
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  std::vector<Packet> reports;
  Session session(
      *transport, [&reports](const Packet& p) { reports.push_back(p); }, kFast);
  // A key report and a late answer to another command arrive first.
  display.SendKey(5);
  display.Queue(Packet{.type = 0x5F, .data = {}});
  assert(session.Send(lcdn::cfa635::ClearScreen()).status ==
         CommandStatus::kOk);
  assert(reports.size() == 1);
  assert((reports[0] == Packet{.type = 0x80, .data = {5}}));

  // Poll() hands on reports between commands.
  display.SendKey(11);
  assert(session.Poll(std::chrono::milliseconds(5)));
  assert(reports.size() == 2);
}

void TestRefusedCommand() {
  FakeCfa635 display;
  display.Refuse(lcdn::cfa635::kClearScreen);
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  const CommandResult result = session.Send(lcdn::cfa635::ClearScreen());
  assert(result.status == CommandStatus::kRejected);
  assert(result.response.type == 0xC6);
  assert(display.count(lcdn::cfa635::kClearScreen) == 1);
}

void TestNoAnswerIsRetried() {
  FakeCfa635 display;
  display.set_silent(true);
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  assert(session.Send(lcdn::cfa635::ClearScreen()).status ==
         CommandStatus::kNoResponse);
  assert(display.count(lcdn::cfa635::kClearScreen) == 3);
}

void TestUnplugged() {
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  display.set_unplugged(true);
  assert(session.Send(lcdn::cfa635::ClearScreen()).status ==
         CommandStatus::kDisconnected);
  assert(!session.Poll(std::chrono::milliseconds(5)));
}

// The write goes through, then the port goes away while waiting.
class UnplugsAfterWrite : public lcdn::cfa635::Transport {
 public:
  bool Write(std::span<const uint8_t> /*bytes*/) override { return true; }
  std::optional<size_t> Read(std::span<uint8_t> /*buffer*/,
                             std::chrono::milliseconds /*timeout*/) override {
    return std::nullopt;
  }
};

void TestUnpluggedWhileWaiting() {
  UnplugsAfterWrite transport;
  Session session(transport, nullptr, kFast);
  assert(session.Send(lcdn::cfa635::ClearScreen()).status ==
         CommandStatus::kDisconnected);
}

void TestPacketTooLongIsRejected() {
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  const Packet too_long{.type = lcdn::cfa635::kSendDataToLcd,
                        .data = std::vector<uint8_t>(23, 'x')};
  assert(session.Send(too_long).status == CommandStatus::kRejected);
  assert(display.count(lcdn::cfa635::kSendDataToLcd) == 0);
}

}  // namespace

int main() {
  TestPingIsAnswered();
  TestReportsDuringACommandAreHandedOn();
  TestRefusedCommand();
  TestNoAnswerIsRetried();
  TestUnplugged();
  TestUnpluggedWhileWaiting();
  TestPacketTooLongIsRejected();
  return 0;
}
