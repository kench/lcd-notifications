#include "cfa635/ascii.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lcdn::cfa635 {

namespace {

// U+00C0 to U+00FF (Latin-1 letters), one ASCII string each.
constexpr std::string_view kLatin1[] = {
    "A", "A", "A", "A", "A",  "A",  "AE", "C", "E", "E", "E",  "E", "I",
    "I", "I", "I", "D", "N",  "O",  "O",  "O", "O", "O", "x",  "O", "U",
    "U", "U", "U", "Y", "Th", "ss", "a",  "a", "a", "a", "a",  "a", "ae",
    "c", "e", "e", "e", "e",  "i",  "i",  "i", "i", "d", "n",  "o", "o",
    "o", "o", "o", "/", "o",  "u",  "u",  "u", "u", "y", "th", "y",
};
static_assert(std::size(kLatin1) == 0x40);

// U+0100 to U+017F (Latin Extended-A): each letter without its accent.
// U+0132/0133 (IJ) and U+0152/0153 (OE) are two letters, handled apart.
constexpr std::string_view kLatinExtendedA =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNn"
    "nNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
static_assert(kLatinExtendedA.size() == 0x80);

// The ASCII form of code point `c`, or nullopt if there's none.
std::optional<std::string_view> Fold(char32_t c) {
  if (c >= 0xC0 && c <= 0xFF) {
    return kLatin1[c - 0xC0];
  }
  if (c >= 0x100 && c <= 0x17F) {
    switch (c) {
      case 0x132:
        return "IJ";
      case 0x133:
        return "ij";
      case 0x152:
        return "OE";
      case 0x153:
        return "oe";
      default:
        return kLatinExtendedA.substr(c - 0x100, 1);
    }
  }
  switch (c) {
    case 0xA0:  // No-break space.
    case 0x2002:
    case 0x2003:
    case 0x2009:
    case 0x202F:
      return " ";
    case 0xB4:    // Acute accent.
    case 0x2018:  // Single quotes.
    case 0x2019:
    case 0x201A:
    case 0x2032:  // Prime.
      return "'";
    case 0xAB:  // Guillemets.
    case 0xBB:
    case 0x201C:  // Double quotes.
    case 0x201D:
    case 0x201E:
    case 0x2033:
      return "\"";
    case 0x2010:  // Hyphens and dashes.
    case 0x2011:
    case 0x2012:
    case 0x2013:
    case 0x2014:
    case 0x2015:
    case 0x2212:  // Minus.
      return "-";
    case 0xB7:  // Middle dot.
      return ".";
    case 0x2022:  // Bullet.
      return "*";
    case 0x2026:
      return "...";
    default:
      return std::nullopt;
  }
}

// Decodes the UTF-8 sequence at text[*i], advancing *i past it. Malformed
// bytes decode as nullopt, one at a time.
std::optional<char32_t> Decode(std::string_view text, size_t* i) {
  const auto lead = static_cast<uint8_t>(text[*i]);
  ++*i;
  size_t extra = 0;
  char32_t c = 0;
  if (lead < 0x80) {
    return lead;
  }
  if ((lead & 0xE0U) == 0xC0U) {
    extra = 1;
    c = lead & 0x1FU;
  } else if ((lead & 0xF0U) == 0xE0U) {
    extra = 2;
    c = lead & 0x0FU;
  } else if ((lead & 0xF8U) == 0xF0U) {
    extra = 3;
    c = lead & 0x07U;
  } else {
    return std::nullopt;
  }
  for (size_t n = 0; n < extra; ++n) {
    if (*i >= text.size() ||
        (static_cast<uint8_t>(text[*i]) & 0xC0U) != 0x80U) {
      return std::nullopt;
    }
    c = (c << 6U) | (static_cast<uint8_t>(text[*i]) & 0x3FU);
    ++*i;
  }
  return c;
}

}  // namespace

std::string FoldToAscii(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  size_t i = 0;
  while (i < text.size()) {
    const std::optional<char32_t> c = Decode(text, &i);
    if (c && *c >= 0x20 && *c < 0x7F) {
      out.push_back(static_cast<char>(*c));
    } else if (const std::optional<std::string_view> folded =
                   c ? Fold(*c) : std::nullopt) {
      out += *folded;
    } else if (c && (*c >= 0x300 && *c < 0x370)) {
      // A combining accent ("e" + U+0301): the letter before it stands.
    } else {
      out.push_back('?');
    }
  }
  return out;
}

}  // namespace lcdn::cfa635
