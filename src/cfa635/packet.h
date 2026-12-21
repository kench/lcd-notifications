#ifndef LCDN_SRC_CFA635_PACKET_H_
#define LCDN_SRC_CFA635_PACKET_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// The CFA635's packet protocol (CFA635-xxx-KU datasheet, "Host
// Communications"): <type><data_length><data><CRC>. The top two bits of the
// type say what the packet is, the low six bits are the command (or report)
// code. The host sends one command at a time and waits up to 250 ms for its
// response; reports (key presses) can arrive at any time in between.

namespace lcdn::cfa635 {

inline constexpr size_t kMaxDataLength = 22;
inline constexpr int kColumns = 20;
inline constexpr int kRows = 4;
inline constexpr int kLedCount = 4;

enum class PacketKind : uint8_t {
  kCommand = 0,   // Host to display.
  kResponse = 1,  // Display to host: the command succeeded.
  kReport = 2,    // Display to host, unprompted (key activity).
  kError = 3,     // Display to host: the command was well formed but invalid.
};

// Command codes (the low six bits of the type).
inline constexpr uint8_t kPing = 0x00;
inline constexpr uint8_t kGetVersion = 0x01;
inline constexpr uint8_t kStoreBootState = 0x04;
inline constexpr uint8_t kClearScreen = 0x06;
inline constexpr uint8_t kSetSpecialCharacter = 0x09;
inline constexpr uint8_t kSetContrast = 0x0D;
inline constexpr uint8_t kSetBacklight = 0x0E;
inline constexpr uint8_t kConfigureKeyReporting = 0x17;
inline constexpr uint8_t kSendDataToLcd = 0x1F;
inline constexpr uint8_t kSetGpio = 0x22;
// CFA835 only (cfa635/graphics.h).
inline constexpr uint8_t kDisplayGraphics = 0x28;

// The full type byte of a key activity report.
inline constexpr uint8_t kKeyActivityReport = 0x80;

struct Packet {
  uint8_t type = 0;
  std::vector<uint8_t> data;

  PacketKind kind() const { return static_cast<PacketKind>(type >> 6); }
  uint8_t code() const { return type & 0x3F; }

  bool operator==(const Packet&) const = default;
};

// The bytes to send for `packet`, CRC included, or nullopt if its data is
// longer than kMaxDataLength.
std::optional<std::vector<uint8_t>> Encode(const Packet& packet);

// The type byte of the response to a command with this code.
constexpr uint8_t ResponseType(uint8_t command) {
  return static_cast<uint8_t>(0x40U | (unsigned{command} & 0x3FU));
}

// The display echoes up to 16 bytes back; nullopt if `payload` is longer.
std::optional<Packet> Ping(std::span<const uint8_t> payload);
Packet GetVersion();
Packet ClearScreen();

// Writes `text` (bytes in the display's character set) at the given column
// and row. Nullopt if the position is off the screen, the text is empty, or
// it would run past the end of the row.
std::optional<Packet> SendDataToLcd(int column, int row, std::string_view text);

// Key masks for ConfigureKeyReporting (datasheet, command 23).
inline constexpr uint8_t kKeyMaskUp = 0x01;
inline constexpr uint8_t kKeyMaskEnter = 0x02;
inline constexpr uint8_t kKeyMaskExit = 0x04;
inline constexpr uint8_t kKeyMaskLeft = 0x08;
inline constexpr uint8_t kKeyMaskRight = 0x10;
inline constexpr uint8_t kKeyMaskDown = 0x20;
inline constexpr uint8_t kAllKeys = 0x3F;

// Which key presses and releases the display reports (0x80 packets).
// Nullopt if a mask has bits outside kAllKeys.
std::optional<Packet> ConfigureKeyReporting(uint8_t press_mask,
                                            uint8_t release_mask);

// Sets GPIO `index` (0-12) to `value` (0 low, 1-99 PWM duty cycle, 100
// high). Nullopt if either is out of range.
std::optional<Packet> SetGpio(int index, int value);

// The two packets that set front-panel LED `led` (0 is the top one, 3 the
// bottom) to the given red and green brightness (0-100 each): red first, then
// green. Nullopt if any argument is out of range.
std::optional<std::array<Packet, 2>> SetLed(int led, int red, int green);

enum class Key : uint8_t { kUp, kDown, kLeft, kRight, kEnter, kExit };

struct KeyEvent {
  Key key = Key::kUp;
  bool pressed = false;

  bool operator==(const KeyEvent&) const = default;
};

// The key event in a key activity report, or nullopt if `packet` isn't one.
std::optional<KeyEvent> ParseKeyActivity(const Packet& packet);

// Splits the bytes read from the display into packets. A byte that can't
// start a valid packet (a length over kMaxDataLength, or a CRC that doesn't
// match) is skipped, so the parser finds the next good packet after line
// noise or a partial read.
class PacketParser {
 public:
  void Feed(std::span<const uint8_t> bytes);

  // The next complete packet, or nullopt if more bytes are needed.
  std::optional<Packet> Next();

  // How many bytes were thrown away while looking for packets.
  size_t skipped_bytes() const { return skipped_bytes_; }

 private:
  std::vector<uint8_t> buffer_;
  size_t skipped_bytes_ = 0;
};

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_PACKET_H_
