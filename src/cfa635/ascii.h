#ifndef LCDN_SRC_CFA635_ASCII_H_
#define LCDN_SRC_CFA635_ASCII_H_

#include <string>
#include <string_view>

namespace lcdn::cfa635 {

// `text` (UTF-8) in printable ASCII, which the display shows as is: accented
// Latin letters lose their accents ("Beyoncé" is "Beyonce", "Ø" is "O", "ß"
// is "ss"), typographic quotes, dashes and the ellipsis become their ASCII
// forms, and any other character (a control character, a letter from
// another script, an emoji, malformed UTF-8) becomes one '?'.
std::string FoldToAscii(std::string_view text);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_ASCII_H_
