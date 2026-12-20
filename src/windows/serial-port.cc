#include "windows/serial-port.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace lcdn::windows {

namespace {

// How long a write may take before the port counts as gone. A packet is at
// most 26 bytes, a few milliseconds even over a real UART.
constexpr DWORD kWriteTimeoutMs = 500;
// Extra time past the driver's own read timeout before giving up on it.
constexpr DWORD kReadGraceMs = 500;

// Waits for an overlapped operation; cancels it if it takes longer than
// `wait_ms`. The number of bytes it moved, or nullopt if it failed.
std::optional<DWORD> Finish(HANDLE port, OVERLAPPED& overlapped,
                            DWORD wait_ms) {
  if (WaitForSingleObject(overlapped.hEvent, wait_ms) != WAIT_OBJECT_0) {
    CancelIoEx(port, &overlapped);
  }
  DWORD moved = 0;
  if (!GetOverlappedResult(port, &overlapped, &moved, TRUE)) {
    return std::nullopt;
  }
  return moved;
}

}  // namespace

std::unique_ptr<SerialPort> SerialPort::Open(const std::wstring& name) {
  const std::wstring path = L"\\\\.\\" + name;
  HANDLE port =
      CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                  OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
  if (port == INVALID_HANDLE_VALUE) {
    return nullptr;
  }

  DCB dcb{};
  dcb.DCBlength = sizeof(dcb);
  COMMTIMEOUTS timeouts{};
  timeouts.WriteTotalTimeoutConstant = kWriteTimeoutMs;
  bool ok = GetCommState(port, &dcb) != FALSE;
  if (ok) {
    // Ignored over USB (the datasheet), but some drivers want a sane setup.
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fAbortOnError = FALSE;
    ok = SetCommState(port, &dcb) != FALSE &&
         SetCommTimeouts(port, &timeouts) != FALSE &&
         // Old bytes from before the port was opened aren't answers to us.
         PurgeComm(port, PURGE_RXCLEAR | PURGE_TXCLEAR) != FALSE;
  }
  HANDLE read_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  HANDLE write_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ok || read_event == nullptr || write_event == nullptr) {
    if (read_event != nullptr) {
      CloseHandle(read_event);
    }
    if (write_event != nullptr) {
      CloseHandle(write_event);
    }
    CloseHandle(port);
    return nullptr;
  }
  return std::unique_ptr<SerialPort>(
      new SerialPort(port, read_event, write_event));
}

SerialPort::SerialPort(HANDLE port, HANDLE read_event, HANDLE write_event)
    : port_(port), read_event_(read_event), write_event_(write_event) {}

SerialPort::~SerialPort() {
  CancelIoEx(port_, nullptr);
  CloseHandle(port_);
  CloseHandle(read_event_);
  CloseHandle(write_event_);
}

bool SerialPort::SetReadTimeout(DWORD timeout_ms) {
  if (read_timeout_ms_ == timeout_ms) {
    return true;
  }
  // MAXDWORD, MAXDWORD and a constant: a read returns at once with whatever
  // has arrived, or waits up to the constant for the first byte (the
  // constant must be between 1 and MAXDWORD - 1).
  COMMTIMEOUTS timeouts{};
  timeouts.ReadIntervalTimeout = MAXDWORD;
  timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
  timeouts.ReadTotalTimeoutConstant = timeout_ms;
  timeouts.WriteTotalTimeoutConstant = kWriteTimeoutMs;
  if (!SetCommTimeouts(port_, &timeouts)) {
    return false;
  }
  read_timeout_ms_ = timeout_ms;
  return true;
}

bool SerialPort::Write(std::span<const uint8_t> bytes) {
  if (failed_) {
    return false;
  }
  OVERLAPPED overlapped{};
  overlapped.hEvent = write_event_;
  ResetEvent(write_event_);
  const auto size = static_cast<DWORD>(bytes.size());
  if (!WriteFile(port_, bytes.data(), size, nullptr, &overlapped) &&
      GetLastError() != ERROR_IO_PENDING) {
    failed_ = true;
    return false;
  }
  const std::optional<DWORD> written =
      Finish(port_, overlapped, kWriteTimeoutMs + kReadGraceMs);
  if (written != size) {
    failed_ = true;
    return false;
  }
  return true;
}

std::optional<size_t> SerialPort::Read(std::span<uint8_t> buffer,
                                       std::chrono::milliseconds timeout) {
  if (failed_) {
    return std::nullopt;
  }
  const auto timeout_ms =
      static_cast<DWORD>(std::clamp<long long>(timeout.count(), 1, 60'000));
  if (!SetReadTimeout(timeout_ms)) {
    failed_ = true;
    return std::nullopt;
  }
  OVERLAPPED overlapped{};
  overlapped.hEvent = read_event_;
  ResetEvent(read_event_);
  const auto size = static_cast<DWORD>(buffer.size());
  if (!ReadFile(port_, buffer.data(), size, nullptr, &overlapped) &&
      GetLastError() != ERROR_IO_PENDING) {
    failed_ = true;
    return std::nullopt;
  }
  const std::optional<DWORD> read =
      Finish(port_, overlapped, timeout_ms + kReadGraceMs);
  if (!read) {
    // Cancelled by Finish() (the driver ignored its timeout) or failed: an
    // unplugged USB serial port fails every read from then on.
    failed_ = true;
    return std::nullopt;
  }
  return *read;
}

}  // namespace lcdn::windows
