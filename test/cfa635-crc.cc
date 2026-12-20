#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <string_view>
#include <vector>

#include "cfa635/crc.h"

namespace {

uint16_t CrcOf(std::string_view text) {
  const std::vector<uint8_t> bytes(text.begin(), text.end());
  return lcdn::cfa635::Crc16(bytes);
}

}  // namespace

int main() {
  // The standard check value of CRC-16/X-25 (poly 0x1021 reflected, init
  // 0xFFFF, final XOR 0xFFFF): the datasheet's algorithm is that CRC.
  assert(CrcOf("123456789") == 0x906E);

  // Nothing at all: the initial value, complemented.
  assert(lcdn::cfa635::Crc16({}) == 0x0000);

  // A packet followed by its own CRC (LSB first) always leaves the same
  // residue (0xF0B8 in the register, 0x0F47 once complemented).
  const std::vector<uint8_t> ping = {0x00, 0x02, 'h', 'i'};
  const uint16_t crc = lcdn::cfa635::Crc16(ping);
  std::vector<uint8_t> with_crc = ping;
  with_crc.push_back(static_cast<uint8_t>(crc & 0xFF));
  with_crc.push_back(static_cast<uint8_t>(crc >> 8));
  assert(lcdn::cfa635::Crc16(with_crc) == 0x0F47);
  return 0;
}
