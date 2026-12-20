#include "cfa635/charset.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/ascii.h"
#include "cfa635/packet.h"

namespace lcdn::cfa635 {

namespace {

struct Glyph {
  char32_t code_point;
  uint8_t code;
};

// Read from the CGROM tables of the CFA635 (datasheet 2018-05-23, figure 10)
// and the CFA835 (2025-05-05, figure 12), which are the same. Only glyphs
// that are clearly the character are listed. Sorted by code point.
constexpr Glyph kGlyphs[] = {
    // ASCII the CGROM keeps at other codes.
    {U'$', 0xA2},
    {U'@', 0xA0},
    {U'[', 0xFA},
    {U'\\', 0xFB},
    {U']', 0xFC},
    {U'^', 0x1D},
    {U'_', 0xC4},
    {U'`', 0x27},  // None: an apostrophe.
    {U'{', 0xFD},
    {U'|', 0xFE},
    {U'}', 0xFF},
    {U'~', 0xCE},
    // Latin-1.
    {U'\u00A1', 0x40},  // ¡
    {U'\u00A2', 0xB1},  // ¢
    {U'\u00A3', 0xA1},  // £
    {U'\u00A4', 0x24},  // ¤
    {U'\u00A5', 0xA3},  // ¥
    {U'\u00A7', 0x5F},  // §
    {U'\u00AB', 0x98},  // « as “
    {U'\u00B1', 0x8C},  // ±
    {U'\u00B2', 0x82},  // ²
    {U'\u00B3', 0x83},  // ³
    {U'\u00B5', 0x8F},  // µ
    {U'\u00B7', 0xDD},  // ·
    {U'\u00B9', 0x81},  // ¹
    {U'\u00BB', 0x99},  // » as ”
    {U'\u00BC', 0x8B},  // ¼
    {U'\u00BD', 0x8A},  // ½
    {U'\u00BF', 0x60},  // ¿
    {U'\u00C1', 0xE2},  // Á
    {U'\u00C4', 0x5B},  // Ä
    {U'\u00C5', 0xAE},  // Å
    {U'\u00C6', 0xBC},  // Æ
    {U'\u00C7', 0xA9},  // Ç
    {U'\u00C8', 0xC5},  // È
    {U'\u00C9', 0xBF},  // É
    {U'\u00CA', 0xC6},  // Ê
    {U'\u00CD', 0xE3},  // Í
    {U'\u00D1', 0x5D},  // Ñ
    {U'\u00D3', 0xE4},  // Ó
    {U'\u00D6', 0x5C},  // Ö
    {U'\u00D8', 0xAB},  // Ø
    {U'\u00DA', 0xE5},  // Ú
    {U'\u00DC', 0x5E},  // Ü
    {U'\u00DD', 0xE6},  // Ý
    {U'\u00DF', 0xBE},  // ß
    {U'\u00E0', 0x7F},  // à
    {U'\u00E1', 0xE7},  // á
    {U'\u00E4', 0x7B},  // ä
    {U'\u00E5', 0xAF},  // å
    {U'\u00E6', 0xBD},  // æ
    {U'\u00E7', 0xC8},  // ç
    {U'\u00E8', 0xA4},  // è
    {U'\u00E9', 0xA5},  // é
    {U'\u00EA', 0xC7},  // ê
    {U'\u00EC', 0xA7},  // ì
    {U'\u00ED', 0xE8},  // í
    {U'\u00F1', 0x7D},  // ñ
    {U'\u00F2', 0xA8},  // ò
    {U'\u00F3', 0xE9},  // ó
    {U'\u00F4', 0xEC},  // ô
    {U'\u00F6', 0x7C},  // ö
    {U'\u00F8', 0xAC},  // ø
    {U'\u00F9', 0xA6},  // ù
    {U'\u00FA', 0xEA},  // ú
    {U'\u00FC', 0x7E},  // ü
    {U'\u00FD', 0xEB},  // ý
    // Latin Extended-A and B.
    {U'\u010C', 0xF0},  // Č
    {U'\u010D', 0xF5},  // č
    {U'\u011A', 0xF1},  // Ě
    {U'\u011B', 0xF6},  // ě
    {U'\u011F', 0xC9},  // ğ
    {U'\u0130', 0xCC},  // İ
    {U'\u0131', 0xCD},  // ı
    {U'\u0158', 0xF2},  // Ř
    {U'\u0159', 0xF7},  // ř
    {U'\u015E', 0xCA},  // Ş
    {U'\u015F', 0xCB},  // ş
    {U'\u0160', 0xF3},  // Š
    {U'\u0161', 0xF8},  // š
    {U'\u017D', 0xF4},  // Ž
    {U'\u017E', 0xF9},  // ž
    {U'\u0192', 0xD5},  // ƒ
    // Greek.
    {U'\u0393', 0xC0},  // Γ
    {U'\u0394', 0xB0},  // Δ
    {U'\u0398', 0xB9},  // Θ
    {U'\u039B', 0xC1},  // Λ
    {U'\u039E', 0xBA},  // Ξ
    {U'\u03A0', 0xC2},  // Π
    {U'\u03A3', 0xB8},  // Σ
    {U'\u03A5', 0xC3},  // Υ
    {U'\u03A6', 0xB2},  // Φ
    {U'\u03A8', 0xB7},  // Ψ
    {U'\u03A9', 0xB5},  // Ω
    {U'\u03B1', 0x9C},  // α
    {U'\u03B2', 0xBE},  // β, as ß
    {U'\u03B4', 0x9E},  // δ
    {U'\u03BB', 0xB4},  // λ
    {U'\u03BC', 0x8F},  // μ
    {U'\u03C0', 0xB6},  // π
    {U'\u03C4', 0xB3},  // τ
    // Punctuation and symbols.
    {U'\u201C', 0x98},  // “
    {U'\u201D', 0x99},  // ”
    {U'\u201E', 0x98},  // „ as “
    {U'\u2070', 0x80},  // ⁰
    {U'\u2074', 0x84},  // ⁴
    {U'\u2075', 0x85},  // ⁵
    {U'\u2076', 0x86},  // ⁶
    {U'\u2077', 0x87},  // ⁷
    {U'\u2078', 0x88},  // ⁸
    {U'\u2079', 0x89},  // ⁹
    {U'\u2190', 0xE1},  // ←
    {U'\u2191', 0xDE},  // ↑
    {U'\u2192', 0xDF},  // →
    {U'\u2193', 0xE0},  // ↓
    {U'\u221E', 0x9F},  // ∞
    {U'\u2264', 0x8E},  // ≤
    {U'\u2265', 0x8D},  // ≥
    {U'\u2588', 0xD6},  // █
    {U'\u25A1', 0xDC},  // □
    {U'\u25B2', 0x1A},  // ▲
    {U'\u25B6', 0x10},  // ▶
    {U'\u25BC', 0x1B},  // ▼
    {U'\u25C0', 0x11},  // ◀
    {U'\u25C6', 0x94},  // ◆
    {U'\u25CF', 0xBB},  // ●
    {U'\u2665', 0x93},  // ♥
    {U'\u266A', 0x90},  // ♪
    {U'\u266B', 0x91},  // ♫
};

constexpr bool IsSorted() {
  for (size_t i = 1; i < std::size(kGlyphs); ++i) {
    if (kGlyphs[i - 1].code_point >= kGlyphs[i].code_point) {
      return false;
    }
  }
  return true;
}
static_assert(IsSorted());

std::optional<uint8_t> Lookup(char32_t c) {
  const auto* glyph =
      std::ranges::lower_bound(kGlyphs, c, {}, &Glyph::code_point);
  if (glyph != std::end(kGlyphs) && glyph->code_point == c) {
    return glyph->code;
  }
  return std::nullopt;
}

// An ASCII character as the display shows it.
char FromAscii(char c) {
  const std::optional<uint8_t> code = Lookup(static_cast<unsigned char>(c));
  return code ? static_cast<char>(*code) : c;
}

}  // namespace

std::string ToCgrom(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  size_t i = 0;
  while (i < text.size()) {
    const size_t start = i;
    const std::optional<char32_t> c = DecodeUtf8(text, &i);
    if (const std::optional<uint8_t> code = c ? Lookup(*c) : std::nullopt) {
      out.push_back(static_cast<char>(*code));
      continue;
    }
    // Printable ASCII, or the character's ASCII form (or '?').
    for (const char ascii : FoldToAscii(text.substr(start, i - start))) {
      out.push_back(FromAscii(ascii));
    }
  }
  return out;
}

std::array<std::string, kRows> CharsetTestRows() {
  return {
      "$@[\\]^_{|}~ ok",
      "\u00C4\u00D6\u00DC\u00C5\u00C6\u00C7\u00C9\u00D1\u00D8\u00DF "
      "\u00E4\u00F6\u00FC\u00E5\u00E6\u00E7\u00E9\u00F1\u00F8",
      "\u00E0\u00E1\u00E8\u00EA\u00EC\u00ED\u00F2\u00F3\u00F4\u00F9\u00FA "
      "\u0160\u017D\u010C\u0159\u011F\u015F\u0131",
      "\u0394\u03A3\u03A9\u03B1\u03C0\u00BD\u00B1\u00B5\u00A3\u00A5 "
      "\u25B6\u266A\u2665\u2192\u201C\u201D\u2026",
  };
}

}  // namespace lcdn::cfa635
