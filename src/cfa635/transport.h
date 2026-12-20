#ifndef LCDN_SRC_CFA635_TRANSPORT_H_
#define LCDN_SRC_CFA635_TRANSPORT_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace lcdn::cfa635 {

// A byte stream to the display: the serial port on Windows, a fake display
// in tests. Used from one thread at a time.
class Transport {
 public:
  virtual ~Transport() = default;

  // Writes all of `bytes`. False if the port is gone (unplugged).
  virtual bool Write(std::span<const uint8_t> bytes) = 0;

  // Reads whatever has arrived into `buffer`, waiting up to `timeout` for the
  // first byte. The number of bytes read (0 if none came in time), or
  // nullopt if the port is gone.
  virtual std::optional<size_t> Read(std::span<uint8_t> buffer,
                                     std::chrono::milliseconds timeout) = 0;
};

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_TRANSPORT_H_
