#include "windows/obs-settings.h"

#include <windows.h>
// After windows.h, which it needs.
#include <wincred.h>

#include <cstdlib>
#include <cwchar>
#include <optional>
#include <string>

#include "obs/client.h"
#include "obs/protocol.h"
#include "windows/resource.h"

namespace lcdn::windows {

namespace {

constexpr wchar_t kKey[] = L"Software\\LcdNotifications\\OBS";
constexpr wchar_t kCredentialTarget[] = L"LcdNotifications:OBS";
constexpr wchar_t kCredentialUser[] = L"obs-websocket";

std::string ToUtf8(const std::wstring& wide) {
  if (wide.empty()) {
    return {};
  }
  const int size = WideCharToMultiByte(CP_UTF8, 0, wide.data(),
                                       static_cast<int>(wide.size()), nullptr,
                                       0, nullptr, nullptr);
  std::string utf8(static_cast<size_t>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                      utf8.data(), size, nullptr, nullptr);
  return utf8;
}

std::wstring ToWide(const std::string& utf8) {
  if (utf8.empty()) {
    return {};
  }
  const int size = MultiByteToWideChar(
      CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring wide(static_cast<size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                      wide.data(), size);
  return wide;
}

void Wipe(std::wstring& text) {
  SecureZeroMemory(text.data(), text.size() * sizeof(wchar_t));
  text.clear();
}

void Wipe(std::string& text) {
  SecureZeroMemory(text.data(), text.size());
  text.clear();
}

std::optional<DWORD> ReadDword(const wchar_t* name) {
  DWORD value = 0;
  DWORD size = sizeof(value);
  if (RegGetValueW(HKEY_CURRENT_USER, kKey, name, RRF_RT_REG_DWORD, nullptr,
                   &value, &size) != ERROR_SUCCESS) {
    return std::nullopt;
  }
  return value;
}

std::optional<std::wstring> ReadString(const wchar_t* name) {
  DWORD size = 0;
  if (RegGetValueW(HKEY_CURRENT_USER, kKey, name, RRF_RT_REG_SZ, nullptr,
                   nullptr, &size) != ERROR_SUCCESS ||
      size == 0) {
    return std::nullopt;
  }
  std::wstring value(size / sizeof(wchar_t), L'\0');
  if (RegGetValueW(HKEY_CURRENT_USER, kKey, name, RRF_RT_REG_SZ, nullptr,
                   value.data(), &size) != ERROR_SUCCESS) {
    return std::nullopt;
  }
  value.resize(wcsnlen(value.c_str(), value.size()));
  return value;
}

bool WriteDword(const wchar_t* name, DWORD value) {
  return RegSetKeyValueW(HKEY_CURRENT_USER, kKey, name, REG_DWORD, &value,
                         sizeof(value)) == ERROR_SUCCESS;
}

bool WriteString(const wchar_t* name, const std::wstring& value) {
  return RegSetKeyValueW(HKEY_CURRENT_USER, kKey, name, REG_SZ, value.c_str(),
                         static_cast<DWORD>((value.size() + 1) *
                                            sizeof(wchar_t))) == ERROR_SUCCESS;
}

// The saved password (UTF-8), or empty.
std::string ReadPassword() {
  PCREDENTIALW credential = nullptr;
  if (!CredReadW(kCredentialTarget, CRED_TYPE_GENERIC, 0, &credential)) {
    return {};
  }
  std::string password(
      reinterpret_cast<const char*>(credential->CredentialBlob),
      credential->CredentialBlobSize);
  SecureZeroMemory(credential->CredentialBlob, credential->CredentialBlobSize);
  CredFree(credential);
  return password;
}

bool WritePassword(std::string& password) {
  CREDENTIALW credential{};
  credential.Type = CRED_TYPE_GENERIC;
  credential.TargetName = const_cast<wchar_t*>(kCredentialTarget);
  credential.UserName = const_cast<wchar_t*>(kCredentialUser);
  credential.CredentialBlobSize = static_cast<DWORD>(password.size());
  credential.CredentialBlob = reinterpret_cast<LPBYTE>(password.data());
  credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
  const bool ok = CredWriteW(&credential, 0) != FALSE;
  Wipe(password);
  return ok;
}

void ForgetPassword() { CredDeleteW(kCredentialTarget, CRED_TYPE_GENERIC, 0); }

std::wstring GetText(HWND dialog, int id) {
  HWND control = GetDlgItem(dialog, id);
  const int length = GetWindowTextLengthW(control);
  std::wstring text(static_cast<size_t>(length) + 1, L'\0');
  GetWindowTextW(control, text.data(), length + 1);
  text.resize(static_cast<size_t>(length));
  return text;
}

// Saves the dialog's fields. False (and a message) if the port isn't valid.
bool Save(HWND dialog) {
  const std::wstring port_text = GetText(dialog, LCDN_IDC_OBS_PORT);
  const unsigned long port =
      port_text.empty() ? 0 : std::wcstoul(port_text.c_str(), nullptr, 10);
  if (port == 0 || port > 65535) {
    MessageBoxW(dialog, L"The port must be a number from 1 to 65535.",
                L"OBS connection", MB_OK | MB_ICONWARNING);
    SetFocus(GetDlgItem(dialog, LCDN_IDC_OBS_PORT));
    return false;
  }
  std::wstring host = GetText(dialog, LCDN_IDC_OBS_HOST);
  if (host.empty()) {
    host = L"localhost";
  }
  const bool enabled =
      IsDlgButtonChecked(dialog, LCDN_IDC_OBS_ENABLED) == BST_CHECKED;
  bool ok = WriteDword(L"Enabled", enabled ? 1 : 0) &&
            WriteString(L"Host", host) &&
            WriteDword(L"Port", static_cast<DWORD>(port));

  std::wstring password = GetText(dialog, LCDN_IDC_OBS_PASSWORD);
  SetDlgItemTextW(dialog, LCDN_IDC_OBS_PASSWORD, L"");
  if (IsDlgButtonChecked(dialog, LCDN_IDC_OBS_FORGET) == BST_CHECKED) {
    ForgetPassword();
  } else if (!password.empty()) {
    std::string utf8 = ToUtf8(password);
    ok = WritePassword(utf8) && ok;
  }
  Wipe(password);
  if (!ok) {
    MessageBoxW(dialog, L"Some settings couldn't be saved.", L"OBS connection",
                MB_OK | MB_ICONWARNING);
  }
  return true;
}

INT_PTR CALLBACK DialogProc(HWND dialog, UINT message, WPARAM wparam,
                            LPARAM /*lparam*/) {
  switch (message) {
    case WM_INITDIALOG: {
      obs::Settings settings = LoadObsSettings();
      CheckDlgButton(dialog, LCDN_IDC_OBS_ENABLED,
                     settings.enabled ? BST_CHECKED : BST_UNCHECKED);
      SetDlgItemTextW(dialog, LCDN_IDC_OBS_HOST, ToWide(settings.host).c_str());
      SetDlgItemInt(dialog, LCDN_IDC_OBS_PORT, static_cast<UINT>(settings.port),
                    FALSE);
      SendDlgItemMessageW(dialog, LCDN_IDC_OBS_PORT, EM_SETLIMITTEXT, 5, 0);
      // The saved password is never shown, only replaced or forgotten.
      Wipe(settings.password);
      return TRUE;
    }
    case WM_COMMAND:
      if (LOWORD(wparam) == IDOK) {
        if (Save(dialog)) {
          EndDialog(dialog, IDOK);
        }
        return TRUE;
      }
      if (LOWORD(wparam) == IDCANCEL) {
        SetDlgItemTextW(dialog, LCDN_IDC_OBS_PASSWORD, L"");
        EndDialog(dialog, IDCANCEL);
        return TRUE;
      }
      return FALSE;
    default:
      return FALSE;
  }
}

}  // namespace

obs::Settings LoadObsSettings() {
  obs::Settings settings;
  settings.enabled = ReadDword(L"Enabled").value_or(1) != 0;
  if (std::optional<std::wstring> host = ReadString(L"Host")) {
    if (!host->empty()) {
      settings.host = ToUtf8(*host);
    }
  }
  const DWORD port = ReadDword(L"Port").value_or(obs::kDefaultPort);
  settings.port =
      port >= 1 && port <= 65535 ? static_cast<int>(port) : obs::kDefaultPort;
  settings.password = ReadPassword();
  return settings;
}

bool EditObsSettings(HINSTANCE instance, HWND owner) {
  return DialogBoxParamW(instance, MAKEINTRESOURCEW(LCDN_IDD_OBS), owner,
                         DialogProc, 0) == IDOK;
}

}  // namespace lcdn::windows
