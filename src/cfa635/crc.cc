#include "cfa635/crc.h"

#include <cstdint>
#include <span>

namespace lcdn::cfa635 {

uint16_t Crc16(std::span<const uint8_t> bytes) {
  // Unsigned throughout: uint16_t and uint8_t would be promoted to int.
  unsigned crc = 0xFFFFU;
  for (const uint8_t value : bytes) {
    unsigned byte = value;
    for (int bit = 0; bit < 8; ++bit) {
      const bool low_bit_differs = ((crc ^ byte) & 0x01U) != 0U;
      crc >>= 1U;
      if (low_bit_differs) {
        crc ^= 0x8408U;
      }
      byte >>= 1U;
    }
  }
  return static_cast<uint16_t>(~crc & 0xFFFFU);
}

}  // namespace lcdn::cfa635
