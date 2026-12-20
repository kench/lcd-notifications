#include "cfa635/packet.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "cfa635/crc.h"

namespace lcdn::cfa635 {

namespace {

constexpr size_t kMaxPingLength = 16;
constexpr int kMaxGpioIndex = 12;
constexpr int kMaxGpioValue = 100;
// GPO 5-12 drive the LEDs' dies: LED n's green die is 11 - 2n, its red die
// the one after.
constexpr int kTopLedGreenGpio = 11;

// Type, length and the two CRC bytes.
constexpr size_t kOverhead = 4;

Packet MakeCommand(uint8_t command, std::vector<uint8_t> data = {}) {
  return Packet{.type = command, .data = std::move(data)};
}

}  // namespace

std::optional<std::vector<uint8_t>> Encode(const Packet& packet) {
  if (packet.data.size() > kMaxDataLength) {
    return std::nullopt;
  }
  std::vector<uint8_t> bytes;
  bytes.reserve(packet.data.size() + kOverhead);
  bytes.push_back(packet.type);
  bytes.push_back(static_cast<uint8_t>(packet.data.size()));
  bytes.insert(bytes.end(), packet.data.begin(), packet.data.end());
  const uint16_t crc = Crc16(bytes);
  bytes.push_back(static_cast<uint8_t>(crc & 0xFF));
  bytes.push_back(static_cast<uint8_t>(crc >> 8));
  return bytes;
}

std::optional<Packet> Ping(std::span<const uint8_t> payload) {
  if (payload.size() > kMaxPingLength) {
    return std::nullopt;
  }
  return MakeCommand(kPing, {payload.begin(), payload.end()});
}

Packet GetVersion() { return MakeCommand(kGetVersion); }

Packet ClearScreen() { return MakeCommand(kClearScreen); }

std::optional<Packet> SendDataToLcd(int column, int row,
                                    std::string_view text) {
  if (column < 0 || column >= kColumns || row < 0 || row >= kRows ||
      text.empty() || text.size() > static_cast<size_t>(kColumns - column)) {
    return std::nullopt;
  }
  std::vector<uint8_t> data;
  data.reserve(text.size() + 2);
  data.push_back(static_cast<uint8_t>(column));
  data.push_back(static_cast<uint8_t>(row));
  for (const char c : text) {
    data.push_back(static_cast<uint8_t>(c));
  }
  return MakeCommand(kSendDataToLcd, std::move(data));
}

std::optional<Packet> ConfigureKeyReporting(uint8_t press_mask,
                                            uint8_t release_mask) {
  constexpr unsigned kOtherBits = ~unsigned{kAllKeys};
  if ((press_mask & kOtherBits) != 0U || (release_mask & kOtherBits) != 0U) {
    return std::nullopt;
  }
  return MakeCommand(kConfigureKeyReporting, {press_mask, release_mask});
}

std::optional<Packet> SetGpio(int index, int value) {
  if (index < 0 || index > kMaxGpioIndex || value < 0 ||
      value > kMaxGpioValue) {
    return std::nullopt;
  }
  return MakeCommand(
      kSetGpio, {static_cast<uint8_t>(index), static_cast<uint8_t>(value)});
}

std::optional<std::array<Packet, 2>> SetLed(int led, int red, int green) {
  if (led < 0 || led >= kLedCount) {
    return std::nullopt;
  }
  const int green_gpio = kTopLedGreenGpio - (2 * led);
  std::optional<Packet> red_packet = SetGpio(green_gpio + 1, red);
  std::optional<Packet> green_packet = SetGpio(green_gpio, green);
  if (!red_packet || !green_packet) {
    return std::nullopt;
  }
  return std::array<Packet, 2>{std::move(*red_packet),
                               std::move(*green_packet)};
}

std::optional<KeyEvent> ParseKeyActivity(const Packet& packet) {
  // Codes 1-6 are presses of up, down, left, right, enter and exit; 7-12
  // are their releases.
  constexpr int kKeyCount = 6;
  if (packet.type != kKeyActivityReport || packet.data.size() != 1) {
    return std::nullopt;
  }
  const int code = packet.data[0];
  if (code < 1 || code > 2 * kKeyCount) {
    return std::nullopt;
  }
  const bool pressed = code <= kKeyCount;
  const int key = (code - 1) % kKeyCount;
  return KeyEvent{.key = static_cast<Key>(key), .pressed = pressed};
}

void PacketParser::Feed(std::span<const uint8_t> bytes) {
  buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
}

std::optional<Packet> PacketParser::Next() {
  while (buffer_.size() >= 2) {
    const size_t length = buffer_[1];
    if (length > kMaxDataLength) {
      buffer_.erase(buffer_.begin());
      ++skipped_bytes_;
      continue;
    }
    if (buffer_.size() < length + kOverhead) {
      return std::nullopt;
    }
    const size_t crc_at = length + 2;
    const uint16_t expected = Crc16(std::span(buffer_).first(crc_at));
    const auto received = static_cast<uint16_t>(
        unsigned{buffer_[crc_at]} | (unsigned{buffer_[crc_at + 1]} << 8U));
    if (received != expected) {
      buffer_.erase(buffer_.begin());
      ++skipped_bytes_;
      continue;
    }
    const auto data_end = buffer_.begin() + static_cast<std::ptrdiff_t>(crc_at);
    Packet packet{.type = buffer_[0], .data = {buffer_.begin() + 2, data_end}};
    buffer_.erase(buffer_.begin(), data_end + 2);
    return packet;
  }
  return std::nullopt;
}

}  // namespace lcdn::cfa635
