#include "windows/display-finder.h"

#include <windows.h>
// Before the GUID headers, so GUID_DEVCLASS_PORTS and DEVPKEY_* are defined
// here rather than needing a library.
#include <initguid.h>
// After initguid.h.
#include <devguid.h>
#include <devpkey.h>
#include <setupapi.h>

#include <cwchar>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/identify.h"
#include "cfa635/session.h"
#include "display-worker.h"
#include "windows/serial-port.h"

namespace lcdn::windows {

namespace {

// The ASCII part of a wide string; hardware IDs and port names are ASCII.
std::string Narrow(const std::wstring& wide) {
  std::string narrow;
  narrow.reserve(wide.size());
  for (const wchar_t c : wide) {
    narrow.push_back(c < 0x80 ? static_cast<char>(c) : '?');
  }
  return narrow;
}

// A REG_MULTI_SZ device property (hardware IDs) as separate strings.
std::vector<std::wstring> HardwareIds(HDEVINFO devices, SP_DEVINFO_DATA& info) {
  DEVPROPTYPE type = 0;
  DWORD size = 0;
  SetupDiGetDevicePropertyW(devices, &info, &DEVPKEY_Device_HardwareIds, &type,
                            nullptr, 0, &size, 0);
  if (size == 0) {
    return {};
  }
  std::vector<wchar_t> buffer(size / sizeof(wchar_t) + 2, L'\0');
  if (!SetupDiGetDevicePropertyW(
          devices, &info, &DEVPKEY_Device_HardwareIds, &type,
          reinterpret_cast<PBYTE>(buffer.data()),
          static_cast<DWORD>(buffer.size() * sizeof(wchar_t)), nullptr, 0) ||
      type != DEVPROP_TYPE_STRING_LIST) {
    return {};
  }
  std::vector<std::wstring> ids;
  for (const wchar_t* id = buffer.data(); *id != L'\0'; id += wcslen(id) + 1) {
    ids.emplace_back(id);
  }
  return ids;
}

// The device's "PortName" ("COM5") from its hardware registry key.
std::optional<std::wstring> PortName(HDEVINFO devices, SP_DEVINFO_DATA& info) {
  HKEY key = SetupDiOpenDevRegKey(devices, &info, DICS_FLAG_GLOBAL, 0,
                                  DIREG_DEV, KEY_QUERY_VALUE);
  if (key == INVALID_HANDLE_VALUE) {
    return std::nullopt;
  }
  wchar_t name[64] = {};
  DWORD size = sizeof(name) - sizeof(wchar_t);
  DWORD type = 0;
  const LSTATUS status = RegQueryValueExW(
      key, L"PortName", nullptr, &type, reinterpret_cast<LPBYTE>(name), &size);
  RegCloseKey(key);
  if (status != ERROR_SUCCESS || type != REG_SZ || name[0] == L'\0') {
    return std::nullopt;
  }
  return std::wstring(name);
}

}  // namespace

std::vector<std::wstring> FindCandidatePorts() {
  std::vector<std::wstring> ports;
  HDEVINFO devices = SetupDiGetClassDevsW(&GUID_DEVCLASS_PORTS, nullptr,
                                          nullptr, DIGCF_PRESENT);
  if (devices == INVALID_HANDLE_VALUE) {
    return ports;
  }
  SP_DEVINFO_DATA info{};
  info.cbSize = sizeof(info);
  for (DWORD i = 0; SetupDiEnumDeviceInfo(devices, i, &info); ++i) {
    bool matches = false;
    for (const std::wstring& id : HardwareIds(devices, info)) {
      matches = matches || cfa635::IsCfa635HardwareId(Narrow(id));
    }
    if (!matches) {
      continue;
    }
    if (std::optional<std::wstring> port = PortName(devices, info)) {
      ports.push_back(std::move(*port));
    }
  }
  SetupDiDestroyDeviceInfoList(devices);
  return ports;
}

OpenedDisplay OpenDisplay() {
  for (const std::wstring& port : FindCandidatePorts()) {
    std::unique_ptr<SerialPort> serial = SerialPort::Open(port);
    if (!serial) {
      continue;  // In use by another program, or just unplugged.
    }
    std::optional<std::string> version;
    {
      cfa635::Session session(*serial);
      version = cfa635::Identify(session);
    }
    if (version) {
      return {.transport = std::move(serial),
              .description = Narrow(port) + ", " + *version,
              .graphics = cfa635::HasGraphics(*version)};
    }
  }
  return {};
}

}  // namespace lcdn::windows
