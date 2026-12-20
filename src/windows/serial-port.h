#ifndef LCDN_SRC_WINDOWS_SERIAL_PORT_H_
#define LCDN_SRC_WINDOWS_SERIAL_PORT_H_

#include <windows.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "cfa635/transport.h"

namespace lcdn::windows {

// A COM port opened for overlapped I/O, as a cfa635::Transport. Once any call
// fails (the device was unplugged), every later call fails too.
class SerialPort final : public cfa635::Transport {
 public:
  // Opens `name` ("COM5") at 115200 8N1 with no flow control. Nullptr if it
  // can't be opened (missing, or in use by another program).
  static std::unique_ptr<SerialPort> Open(const std::wstring& name);

  ~SerialPort() override;
  SerialPort(const SerialPort&) = delete;
  SerialPort& operator=(const SerialPort&) = delete;

  bool Write(std::span<const uint8_t> bytes) override;
  std::optional<size_t> Read(std::span<uint8_t> buffer,
                             std::chrono::milliseconds timeout) override;

 private:
  SerialPort(HANDLE port, HANDLE read_event, HANDLE write_event);

  // Sets the read timeout, if it changed: a read returns as soon as any
  // bytes are there, or after `timeout` with none.
  bool SetReadTimeout(DWORD timeout_ms);

  HANDLE port_;
  HANDLE read_event_;
  HANDLE write_event_;
  std::optional<DWORD> read_timeout_ms_;
  bool failed_ = false;
};

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_SERIAL_PORT_H_
