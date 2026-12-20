#ifndef LCDN_SRC_CFA635_CRC_H_
#define LCDN_SRC_CFA635_CRC_H_

#include <cstdint>
#include <span>

namespace lcdn::cfa635 {

// The CRC of a CFA635 packet: CRC-16 with the reflected polynomial 0x8408,
// starting at 0xFFFF and complemented at the end (CRC-16/X-25). It covers
// every byte of the packet before the CRC, which is sent LSB first. See the
// CFA635-xxx-KU datasheet, "Algorithms to Calculate the CRC".
uint16_t Crc16(std::span<const uint8_t> bytes);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_CRC_H_
