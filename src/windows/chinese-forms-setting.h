#ifndef LCDN_SRC_WINDOWS_CHINESE_FORMS_SETTING_H_
#define LCDN_SRC_WINDOWS_CHINESE_FORMS_SETTING_H_

#include <string>

#include "chinese-forms.h"

namespace lcdn::windows {

// The "Chinese characters" setting: the ChineseCharacters value in
// HKCU\Software\LcdNotifications (ChineseFormsName()). Automatic if nothing
// (or nothing valid) is saved.
ChineseForms LoadChineseForms();
// True if it was saved.
bool SaveChineseForms(ChineseForms forms);

// Windows' region (Settings > Time & language > Language & region > Country
// or region) as ISO 3166-1 alpha-2, such as "HK"; empty if it has none.
std::string WindowsCountry();

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_CHINESE_FORMS_SETTING_H_
