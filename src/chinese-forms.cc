#include "chinese-forms.h"

#include <optional>
#include <string_view>

#include "cfa635/cjk-font.h"

namespace lcdn {

std::string_view ChineseFormsName(ChineseForms forms) {
  switch (forms) {
    case ChineseForms::kHongKong:
      return "HongKong";
    case ChineseForms::kTaiwan:
      return "Taiwan";
    case ChineseForms::kSimplified:
      return "Simplified";
    case ChineseForms::kAutomatic:
      break;
  }
  return "Automatic";
}

std::optional<ChineseForms> ParseChineseForms(std::string_view name) {
  for (const ChineseForms forms :
       {ChineseForms::kAutomatic, ChineseForms::kHongKong,
        ChineseForms::kTaiwan, ChineseForms::kSimplified}) {
    if (name == ChineseFormsName(forms)) {
      return forms;
    }
  }
  return std::nullopt;
}

cfa635::Region RegionForCountry(std::string_view country) {
  if (country == "TW") {
    return cfa635::Region::kTaiwan;
  }
  if (country == "CN" || country == "SG" || country == "MY") {
    return cfa635::Region::kChina;
  }
  if (country == "JP") {
    return cfa635::Region::kJapan;
  }
  return cfa635::Region::kHongKong;
}

cfa635::Region ChineseRegion(ChineseForms forms, std::string_view country) {
  switch (forms) {
    case ChineseForms::kHongKong:
      return cfa635::Region::kHongKong;
    case ChineseForms::kTaiwan:
      return cfa635::Region::kTaiwan;
    case ChineseForms::kSimplified:
      return cfa635::Region::kChina;
    case ChineseForms::kAutomatic:
      break;
  }
  return RegionForCountry(country);
}

}  // namespace lcdn
