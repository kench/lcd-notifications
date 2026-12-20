#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cfa635/crc.h"
#include "cfa635/packet.h"

namespace {

using lcdn::cfa635::Encode;
using lcdn::cfa635::Key;
using lcdn::cfa635::KeyEvent;
using lcdn::cfa635::Packet;
using lcdn::cfa635::PacketKind;
using lcdn::cfa635::PacketParser;

std::vector<uint8_t> MustEncode(const Packet& packet) {
  std::optional<std::vector<uint8_t>> bytes = Encode(packet);
  assert(bytes.has_value());
  return *bytes;
}

void TestEncode() {
  const std::vector<uint8_t> bytes = MustEncode(lcdn::cfa635::ClearScreen());
  assert(bytes.size() == 4);
  assert(bytes[0] == 0x06);
  assert(bytes[1] == 0x00);
  const uint16_t crc = lcdn::cfa635::Crc16(std::vector<uint8_t>{0x06, 0x00});
  assert(bytes[2] == (crc & 0xFF));  // LSB first.
  assert(bytes[3] == (crc >> 8));

  Packet too_long{.type = 0x1F, .data = std::vector<uint8_t>(23, 'x')};
  assert(!Encode(too_long).has_value());
  too_long.data.pop_back();
  assert(MustEncode(too_long).size() == 26);
}

void TestPacketFields() {
  const Packet response{.type = 0x5F, .data = {}};
  assert(response.kind() == PacketKind::kResponse);
  assert(response.code() == lcdn::cfa635::kSendDataToLcd);
  assert(lcdn::cfa635::ResponseType(lcdn::cfa635::kSendDataToLcd) == 0x5F);
  assert((Packet{.type = 0x80, .data = {}}.kind() == PacketKind::kReport));
  assert((Packet{.type = 0xDF, .data = {}}.kind() == PacketKind::kError));
  assert(lcdn::cfa635::GetVersion().kind() == PacketKind::kCommand);
}

void TestBuilders() {
  const std::vector<uint8_t> hello = {'h', 'e', 'l', 'l', 'o'};
  const std::optional<Packet> ping = lcdn::cfa635::Ping(hello);
  assert(ping.has_value() && ping->type == 0x00 && ping->data == hello);
  assert(!lcdn::cfa635::Ping(std::vector<uint8_t>(17, 0)).has_value());

  const std::optional<Packet> text = lcdn::cfa635::SendDataToLcd(2, 3, "Hi");
  assert(text.has_value());
  assert(text->type == 0x1F);
  assert((text->data == std::vector<uint8_t>{2, 3, 'H', 'i'}));
  // A full row fits; one more character doesn't.
  assert(lcdn::cfa635::SendDataToLcd(0, 0, std::string(20, 'x')).has_value());
  assert(!lcdn::cfa635::SendDataToLcd(1, 0, std::string(20, 'x')));
  assert(!lcdn::cfa635::SendDataToLcd(0, 4, "x"));
  assert(!lcdn::cfa635::SendDataToLcd(20, 0, "x"));
  assert(!lcdn::cfa635::SendDataToLcd(-1, 0, "x"));
  assert(!lcdn::cfa635::SendDataToLcd(0, 0, ""));

  const std::optional<Packet> gpio = lcdn::cfa635::SetGpio(12, 100);
  assert(gpio.has_value() && gpio->type == 0x22);
  assert((gpio->data == std::vector<uint8_t>{12, 100}));
  assert(!lcdn::cfa635::SetGpio(13, 0));
  assert(!lcdn::cfa635::SetGpio(0, 101));
  assert(!lcdn::cfa635::SetGpio(-1, 0));

  // LED 0 (top): red die GPO 12, green die GPO 11.
  const auto top = lcdn::cfa635::SetLed(0, 100, 0);
  assert(top.has_value());
  assert(((*top)[0].data == std::vector<uint8_t>{12, 100}));
  assert(((*top)[1].data == std::vector<uint8_t>{11, 0}));
  // LED 3 (bottom): red die GPO 6, green die GPO 5.
  const auto bottom = lcdn::cfa635::SetLed(3, 40, 60);
  assert(bottom.has_value());
  assert(((*bottom)[0].data == std::vector<uint8_t>{6, 40}));
  assert(((*bottom)[1].data == std::vector<uint8_t>{5, 60}));
  assert(!lcdn::cfa635::SetLed(4, 0, 0));
  assert(!lcdn::cfa635::SetLed(0, 0, 101));

  const auto keys = lcdn::cfa635::ConfigureKeyReporting(
      lcdn::cfa635::kKeyMaskEnter | lcdn::cfa635::kKeyMaskExit,
      lcdn::cfa635::kAllKeys);
  assert(keys.has_value());
  assert(keys->type == 0x17);
  assert((keys->data == std::vector<uint8_t>{0x06, 0x3F}));
  assert(!lcdn::cfa635::ConfigureKeyReporting(0x40, 0));
  assert(!lcdn::cfa635::ConfigureKeyReporting(0, 0x80));
}

void TestKeyActivity() {
  const auto key = [](uint8_t code) {
    return lcdn::cfa635::ParseKeyActivity(Packet{.type = 0x80, .data = {code}});
  };
  assert((key(1) == KeyEvent{.key = Key::kUp, .pressed = true}));
  assert((key(6) == KeyEvent{.key = Key::kExit, .pressed = true}));
  assert((key(7) == KeyEvent{.key = Key::kUp, .pressed = false}));
  assert((key(11) == KeyEvent{.key = Key::kEnter, .pressed = false}));
  assert(!key(0).has_value());
  assert(!key(13).has_value());
  assert(!lcdn::cfa635::ParseKeyActivity(Packet{.type = 0x40, .data = {1}}));
  assert(!lcdn::cfa635::ParseKeyActivity(Packet{.type = 0x80, .data = {}}));
}

void TestParserSplitsAndJoins() {
  const Packet response{.type = 0x5F, .data = {}};
  const Packet report{.type = 0x80, .data = {5}};
  std::vector<uint8_t> stream = MustEncode(response);
  const std::vector<uint8_t> second = MustEncode(report);
  stream.insert(stream.end(), second.begin(), second.end());

  // One byte at a time: nothing until a packet is complete.
  PacketParser parser;
  std::vector<Packet> packets;
  for (const uint8_t byte : stream) {
    parser.Feed(std::vector<uint8_t>{byte});
    while (std::optional<Packet> packet = parser.Next()) {
      packets.push_back(*packet);
    }
  }
  assert(packets.size() == 2);
  assert(packets[0] == response);
  assert(packets[1] == report);
  assert(parser.skipped_bytes() == 0);
  assert(!parser.Next().has_value());
}

void TestParserResynchronises() {
  const Packet report{.type = 0x80, .data = {3}};
  const std::vector<uint8_t> good = MustEncode(report);

  // Noise (including a length byte over 22), then a packet whose CRC is
  // wrong, then a good packet: only the good one comes out.
  std::vector<uint8_t> stream = {0xFF, 0x30, 0x40};
  std::vector<uint8_t> corrupt = good;
  corrupt.back() ^= 0x01;
  stream.insert(stream.end(), corrupt.begin(), corrupt.end());
  stream.insert(stream.end(), good.begin(), good.end());

  PacketParser parser;
  parser.Feed(stream);
  const std::optional<Packet> packet = parser.Next();
  assert(packet.has_value());
  assert(*packet == report);
  assert(parser.skipped_bytes() == 3 + corrupt.size());
  assert(!parser.Next().has_value());
}

}  // namespace

int main() {
  TestEncode();
  TestPacketFields();
  TestBuilders();
  TestKeyActivity();
  TestParserSplitsAndJoins();
  TestParserResynchronises();
  return 0;
}
