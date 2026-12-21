#include "windows/chinese-forms-setting.h"

#include <windows.h>

#include <array>
#include <optional>
#include <string>

#include "chinese-forms.h"

namespace lcdn::windows {

namespace {

constexpr wchar_t kKey[] = L"Software\\LcdNotifications";
constexpr wchar_t kValue[] = L"ChineseCharacters";

// ASCII only: the names and country codes are.
std::string Narrow(const wchar_t* text) {
  std::string narrow;
  for (; *text != L'\0'; ++text) {
    if (*text > 0x7F) {
      return {};
    }
    narrow.push_back(static_cast<char>(*text));
  }
  return narrow;
}

}  // namespace

ChineseForms LoadChineseForms() {
  std::array<wchar_t, 32> value{};
  auto size = static_cast<DWORD>(value.size() * sizeof(wchar_t));
  if (RegGetValueW(HKEY_CURRENT_USER, kKey, kValue, RRF_RT_REG_SZ, nullptr,
                   value.data(), &size) != ERROR_SUCCESS) {
    return ChineseForms::kAutomatic;
  }
  value.back() = L'\0';
  return ParseChineseForms(Narrow(value.data()))
      .value_or(ChineseForms::kAutomatic);
}

bool SaveChineseForms(ChineseForms forms) {
  std::wstring value;
  for (const char c : ChineseFormsName(forms)) {
    value.push_back(static_cast<wchar_t>(c));
  }
  return RegSetKeyValueW(HKEY_CURRENT_USER, kKey, kValue, REG_SZ, value.c_str(),
                         static_cast<DWORD>((value.size() + 1) *
                                            sizeof(wchar_t))) == ERROR_SUCCESS;
}

std::string WindowsCountry() {
  std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
  if (GetUserDefaultGeoName(name.data(), static_cast<int>(name.size())) <= 0) {
    return {};
  }
  return Narrow(name.data());
}

}  // namespace lcdn::windows
