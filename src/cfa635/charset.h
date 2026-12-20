#ifndef LCDN_SRC_CFA635_CHARSET_H_
#define LCDN_SRC_CFA635_CHARSET_H_

#include <array>
#include <string>
#include <string_view>

#include "cfa635/packet.h"

namespace lcdn::cfa635 {

// `text` (UTF-8) in the display's character set (its CGROM, the same on the
// CFA635 and CFA835: datasheet section 8 and 9 respectively), one byte per
// character shown:
//
// - ASCII as is, except the characters the CGROM keeps elsewhere: $ @ [ \ ]
//   ^ _ { | } ~ (its codes 0x24, 0x40, 0x5B-0x5F, 0x60 and 0x7B-0x7F hold
//   ¤ ¡ Ä Ö Ñ Ü § ¿ ä ö ñ ü à), and ` (none: ').
// - The characters the CGROM has: Western European and some Central
//   European and Turkish letters (é, Å, ñ, ß, Š, ğ...), Greek capitals and
//   some lower case, superscripts, ½ ¼ ± µ £ ¥ ¢ § ¿ ¡, curly double
//   quotes, arrows, ▶ ◀ ▲ ▼ ♪ ♫ ♥ ● and a few more.
// - Anything else through FoldToAscii(): accents dropped (â is a), '?' if
//   there's no ASCII form.
//
// Codes 0x00-0x0F (the user-defined characters) are never produced.
std::string ToCgrom(std::string_view text);

// Four rows (UTF-8) to check the mapping against the real display: what
// they should look like is in the README.
std::array<std::string, kRows> CharsetTestRows();

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_CHARSET_H_
