#ifndef LCDN_SRC_CHINESE_FORMS_H_
#define LCDN_SRC_CHINESE_FORMS_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "cfa635/cjk-font.h"

// The "Chinese characters" setting (tray menu): whose forms Now Playing
// draws Chinese characters in on a CFA835.

namespace lcdn {

enum class ChineseForms : uint8_t {
  kAutomatic,  // From Windows' region: RegionForCountry().
  kHongKong,
  kTaiwan,
  kSimplified,
};

// The name it's saved under ("Automatic", "HongKong", "Taiwan",
// "Simplified"), and back; nullopt for anything else.
std::string_view ChineseFormsName(ChineseForms forms);
std::optional<ChineseForms> ParseChineseForms(std::string_view name);

// The forms for a country (ISO 3166-1 alpha-2, as Windows' region gives it):
// Hong Kong's for Hong Kong and Macau, Taiwan's for Taiwan, simplified for
// mainland China, Singapore and Malaysia, Japan's for Japan; Hong Kong's
// elsewhere, as its set has Taiwan's characters too.
cfa635::Region RegionForCountry(std::string_view country);

// The forms the setting picks, `country` being Windows' region.
cfa635::Region ChineseRegion(ChineseForms forms, std::string_view country);

}  // namespace lcdn

#endif  // LCDN_SRC_CHINESE_FORMS_H_
