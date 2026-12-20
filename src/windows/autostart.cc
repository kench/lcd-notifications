#include "windows/autostart.h"

#include <windows.h>

#include <string>

namespace lcdn::windows {

namespace {

constexpr wchar_t kRunKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

// This .exe's path, quoted, as the Run value wants it.
std::wstring QuotedExePath() {
  std::wstring path(MAX_PATH, L'\0');
  while (true) {
    const DWORD length = GetModuleFileNameW(nullptr, path.data(),
                                            static_cast<DWORD>(path.size()));
    if (length == 0) {
      return {};
    }
    if (length < path.size()) {
      path.resize(length);
      return L"\"" + path + L"\"";
    }
    path.resize(path.size() * 2);
  }
}

}  // namespace

bool StartsAtSignIn() {
  return RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValueName, RRF_RT_REG_SZ,
                      nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

bool SetStartAtSignIn(bool enabled) {
  if (!enabled) {
    const LSTATUS status =
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValueName);
    return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
  }
  const std::wstring command = QuotedExePath();
  if (command.empty()) {
    return false;
  }
  return RegSetKeyValueW(
             HKEY_CURRENT_USER, kRunKey, kRunValueName, REG_SZ, command.c_str(),
             static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) ==
         ERROR_SUCCESS;
}

}  // namespace lcdn::windows
