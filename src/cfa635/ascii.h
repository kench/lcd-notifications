#ifndef LCDN_SRC_CFA635_ASCII_H_
#define LCDN_SRC_CFA635_ASCII_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace lcdn::cfa635 {

// Decodes the UTF-8 sequence at text[*i] (i < text.size()) and advances *i
// past it. A malformed sequence decodes as nullopt, and *i moves past the
// bytes read so far, at least one.
std::optional<char32_t> DecodeUtf8(std::string_view text, size_t* i);

// `text` (UTF-8) in printable ASCII, which the display shows as is: accented
// Latin letters lose their accents ("Beyoncé" is "Beyonce", "Ø" is "O", "ß"
// is "ss"), typographic quotes, dashes and the ellipsis become their ASCII
// forms, and any other character (a control character, a letter from
// another script, an emoji, malformed UTF-8) becomes one '?'.
std::string FoldToAscii(std::string_view text);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_ASCII_H_
