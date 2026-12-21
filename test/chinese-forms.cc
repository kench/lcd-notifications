#undef NDEBUG
#include "chinese-forms.h"

#include <cassert>
#include <optional>

#include "cfa635/cjk-font.h"

namespace {

using lcdn::ChineseForms;
using lcdn::cfa635::Region;

void TestNames() {
  for (const ChineseForms forms :
       {ChineseForms::kAutomatic, ChineseForms::kHongKong,
        ChineseForms::kTaiwan, ChineseForms::kSimplified}) {
    assert(lcdn::ParseChineseForms(lcdn::ChineseFormsName(forms)) == forms);
  }
  assert(lcdn::ChineseFormsName(ChineseForms::kHongKong) == "HongKong");
  assert(!lcdn::ParseChineseForms(""));
  assert(!lcdn::ParseChineseForms("hongkong"));
  assert(!lcdn::ParseChineseForms("Japan"));
}

void TestRegions() {
  assert(lcdn::RegionForCountry("HK") == Region::kHongKong);
  assert(lcdn::RegionForCountry("MO") == Region::kHongKong);
  assert(lcdn::RegionForCountry("TW") == Region::kTaiwan);
  assert(lcdn::RegionForCountry("CN") == Region::kChina);
  assert(lcdn::RegionForCountry("SG") == Region::kChina);
  assert(lcdn::RegionForCountry("MY") == Region::kChina);
  assert(lcdn::RegionForCountry("JP") == Region::kJapan);
  assert(lcdn::RegionForCountry("US") == Region::kHongKong);
  assert(lcdn::RegionForCountry("") == Region::kHongKong);

  // The setting wins; Automatic follows the country.
  assert(lcdn::ChineseRegion(ChineseForms::kAutomatic, "TW") ==
         Region::kTaiwan);
  assert(lcdn::ChineseRegion(ChineseForms::kHongKong, "CN") ==
         Region::kHongKong);
  assert(lcdn::ChineseRegion(ChineseForms::kTaiwan, "JP") == Region::kTaiwan);
  assert(lcdn::ChineseRegion(ChineseForms::kSimplified, "HK") ==
         Region::kChina);
}

}  // namespace

int main() {
  TestNames();
  TestRegions();
  return 0;
}
