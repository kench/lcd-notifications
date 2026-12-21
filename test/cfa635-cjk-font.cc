#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
#include "cfa635/graphics.h"
#include "font-file.h"

namespace {

using lcdn::cfa635::CjkFont;
using lcdn::cfa635::Glyph;
using lcdn::cfa635::kLargeText;
using lcdn::cfa635::kSmallText;
using lcdn::cfa635::Region;

std::vector<uint8_t> Bits(const CjkFont& font, Region region, char32_t c,
                          int size) {
  const std::optional<Glyph> glyph = font.Find(region, c, size);
  assert(glyph);
  return {glyph->bits.begin(), glyph->bits.end()};
}

void TestFind(const CjkFont& font) {
  for (const Region region :
       {Region::kHongKong, Region::kTaiwan, Region::kChina, Region::kJapan}) {
    for (const int size : {kSmallText, kLargeText}) {
      // CJK square; Latin from Noto Sans Mono, 0.6 em; every glyph has ink.
      const std::optional<Glyph> cjk = font.Find(region, U'\u4E2D', size);
      assert(cjk && cjk->size == size && cjk->width == size &&
             cjk->bits.size() == static_cast<size_t>(size * size / 8));
      const std::optional<Glyph> latin = font.Find(region, U'A', size);
      const int latin_width = size == kSmallText ? 10 : 19;
      assert(latin && latin->width == latin_width);
      assert(std::ranges::any_of(latin->bits, [](uint8_t b) { return b; }));
      // Every letter as wide: é, Æ, Ł, Greek Ω, Cyrillic Ж.
      for (const char32_t c :
           {U'\u00E9', U'\u00C6', U'\u0141', U'\u03A9', U'\u0416'}) {
        assert(font.Find(region, c, size)->width == latin_width);
      }
    }
    assert(!font.Find(region, U'\U0001F3B5', kSmallText));  // 🎵
    assert(!font.Find(region, U'\u4E2D', 24));
  }
  // Each region's own forms: 骨 in Hong Kong isn't 骨 in Taiwan (or China).
  assert(Bits(font, Region::kHongKong, U'\u9AA8', kSmallText) !=
         Bits(font, Region::kTaiwan, U'\u9AA8', kSmallText));
  assert(Bits(font, Region::kTaiwan, U'\u9AA8', kSmallText) !=
         Bits(font, Region::kChina, U'\u9AA8', kSmallText));
  // Cantonese 嘅 is in Hong Kong's set (HKSCS), not Taiwan's (Big5); kana in
  // Japan's.
  assert(font.Find(Region::kHongKong, U'\u5605', kSmallText));
  assert(!font.Find(Region::kTaiwan, U'\u5605', kSmallText));
  assert(font.Find(Region::kJapan, U'\u304B', kLargeText));  // か
}

void TestDrawLine(const CjkFont& font) {
  // 中 is 16 wide, "A" 10: 26 px, and drawn there.
  lcdn::cfa635::Frame frame;
  assert(lcdn::cfa635::LineWidth("\u4E2DA", font, Region::kTaiwan,
                                 kSmallText) == 26);
  assert(lcdn::cfa635::DrawLine(frame, 4, 2, "\u4E2DA", font, Region::kTaiwan,
                                kSmallText) == 26);
  const auto ink = [&](int left, int right) {
    int count = 0;
    for (int y = 0; y < lcdn::cfa635::kFrameHeight; ++y) {
      for (int x = left; x < right; ++x) {
        count +=
            frame.pixels[(static_cast<size_t>(y) * lcdn::cfa635::kFrameWidth) +
                         static_cast<size_t>(x)] == lcdn::cfa635::kInk
                ? 1
                : 0;
      }
    }
    return count;
  };
  assert(ink(4, 20) > 20 && ink(20, 30) > 10);
  assert(ink(0, 4) == 0 && ink(30, lcdn::cfa635::kFrameWidth) == 0);

  // What the font lacks, and malformed UTF-8, are '?'.
  const int question =
      lcdn::cfa635::LineWidth("?", font, Region::kJapan, kLargeText);
  assert(question == 19);
  assert(lcdn::cfa635::LineWidth("\U0001F3B5\xFF", font, Region::kJapan,
                                 kLargeText) == 2 * question);
  lcdn::cfa635::Frame replaced;
  lcdn::cfa635::Frame expected;
  lcdn::cfa635::DrawLine(replaced, 0, 0, "\U0001F3B5", font, Region::kJapan,
                         kLargeText);
  lcdn::cfa635::DrawLine(expected, 0, 0, "?", font, Region::kJapan, kLargeText);
  assert(replaced == expected && !(replaced == lcdn::cfa635::Frame{}));

  // The middle dot is in Big5, so Taiwan's is its CJK font's, full width;
  // Japan's set has its own (U+30FB), so there it's Noto Sans Mono's.
  assert(lcdn::cfa635::LineWidth("\u00B7", font, Region::kTaiwan, kSmallText) ==
         16);
  assert(lcdn::cfa635::LineWidth("\u00B7", font, Region::kJapan, kSmallText) ==
         10);
  // Cut off at the frame's edge.
  lcdn::cfa635::Frame edge;
  assert(lcdn::cfa635::DrawLine(edge, 230, 50, "\u4E2D\u4E2D", font,
                                Region::kChina, kLargeText) == 64);
}

void TestSplitLine(const CjkFont& font) {
  using lcdn::cfa635::SplitLine;
  using Pieces = std::vector<std::string>;
  // Text that fits is one piece, as it is; so is empty text.
  assert(SplitLine("Halo ", font, Region::kJapan, kSmallText, 240) ==
         Pieces{"Halo "});
  assert(SplitLine("", font, Region::kJapan, kSmallText, 240) == Pieces{""});
  // Latin breaks after a space (10 px each: 24 fit), dropping it.
  assert(SplitLine("Beyonc\xC3\xA9 \u00B7 I Am... Sasha Fierce", font,
                   Region::kJapan, kSmallText, 240) ==
         (Pieces{"Beyonc\xC3\xA9 \u00B7 I Am... Sasha", "Fierce"}));
  // Spaces where it breaks are dropped, at the end and the start.
  assert(SplitLine("aaaaaaaaaaaaaaaaaaaa    bbbbbbbbbbbbbbbbbbbbb", font,
                   Region::kJapan, kSmallText, 240) ==
         (Pieces{"aaaaaaaaaaaaaaaaaaaa", "bbbbbbbbbbbbbbbbbbbbb"}));
  // Without spaces, between characters: 7 of 32 px in 240.
  const std::string ten =
      "\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D";
  assert(SplitLine(ten, font, Region::kJapan, kLargeText, 240) ==
         (Pieces{ten.substr(0, size_t{7} * 3), ten.substr(size_t{7} * 3)}));
  // The ideographic space is a space too: a break, dropped there.
  const std::string four = "\u4E2D\u4E2D\u4E2D\u4E2D";  // 128 px at 32
  assert(SplitLine(four + "\u3000" + four, font, Region::kTaiwan, kLargeText,
                   240) == (Pieces{four, four}));
  assert(SplitLine(four + "\u3000\u3000 " + four, font, Region::kTaiwan,
                   kLargeText, 240) == (Pieces{four, four}));
  // A piece full where a space comes: the next doesn't start with it.
  const std::string full = "\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D";
  assert(SplitLine(full + " with", font, Region::kTaiwan, kLargeText, 240) ==
         (Pieces{full, "with"}));
  // Opening marks don't end a piece, closing ones don't start one.
  const std::string six =
      "\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D\u4E2D";  // 192 px at 32
  assert(SplitLine(six + "\u300A\u4E2D\u4E2D", font, Region::kTaiwan,
                   kLargeText,
                   240) == (Pieces{six, "\u300A\u4E2D\u4E2D"}));  // 《中中
  assert(SplitLine(six + "\u4E2D\u300B", font, Region::kTaiwan, kLargeText,
                   240) == (Pieces{six, "\u4E2D\u300B"}));  // 中》
  assert(SplitLine(six + "\u4E2D\uFF0C\u4E2D", font, Region::kTaiwan,
                   kLargeText,
                   240) == (Pieces{six, "\u4E2D\uFF0C\u4E2D"}));  // 中，中
  // A long title: every piece fits, none ends with an opening mark or
  // starts with a closing one.
  const std::string title =
      "[ENG SUB]\u3010\u7EAF\u4EAB\u3011\u8C2D\u548F\u9E9F\u9886\u8854"
      "\u6F14\u5531\u300A\u670B\u53CB\u300B\uFF0C\u76F8\u805A\u65F6"
      "\u5149\u77ED\u6682\uFF0C\u7F8E\u597D\u7684\u97F3\u4E50\u6C38"
      "\u8FDC\u7559\u5B58\uFF01|\u300A\u6211\u4EEC\u7684\u6B4CII\u300B"
      "Singing with legends S2 EP12\u3010\u4E1C\u65B9\u536B\u89C6\u5B98"
      "\u65B9\u9891\u9053\u3011";
  const Pieces pieces =
      SplitLine(title, font, Region::kHongKong, kLargeText, 240);
  assert(pieces.size() > 1);
  for (const std::string& piece : pieces) {
    assert(lcdn::cfa635::LineWidth(piece, font, Region::kHongKong,
                                   kLargeText) <= 240);
    assert(!piece.starts_with(' '));
    for (const std::string_view opening : {"\u3010", "\u300A", "\uFF08", "["}) {
      assert(!piece.ends_with(opening));
    }
    for (const std::string_view closing :
         {"\u3011", "\u300B", "\uFF0C", "\uFF01", "]"}) {
      assert(!piece.starts_with(closing));
    }
  }
  // A word too long for a piece is broken too.
  const std::string word(30, 'x');
  assert(SplitLine("a " + word, font, Region::kJapan, kSmallText, 240) ==
         (Pieces{"a", word.substr(0, 24), word.substr(24)}));
  // Every piece fits.
  for (const std::string& piece :
       SplitLine("\u3072\u3068\u308A\u307C\u3063\u3061\u6771\u4EAC "
                 "(Live ver.)",
                 font, Region::kJapan, kLargeText, 240)) {
    assert(lcdn::cfa635::LineWidth(piece, font, Region::kJapan, kLargeText) <=
           240);
  }
}

void TestIdeographicSpace(const CjkFont& font) {
  // In every region, full width and blank (not '?').
  for (const Region region :
       {Region::kHongKong, Region::kTaiwan, Region::kChina, Region::kJapan}) {
    for (const int size : {kSmallText, kLargeText}) {
      const std::optional<Glyph> space = font.Find(region, U'\u3000', size);
      assert(space && space->width == size);
      assert(
          std::ranges::all_of(space->bits, [](uint8_t b) { return b == 0; }));
    }
  }
  assert(lcdn::cfa635::LineWidth("\u4E2D\u3000\u4E2D", font, Region::kJapan,
                                 kSmallText) == 48);
}

void TestHasKana() {
  using lcdn::cfa635::HasKana;
  assert(HasKana("\u3072\u3068\u308A\u307C\u3063\u3061"));  // ひとりぼっち
  assert(HasKana("\u7D50\u675F\u30D0\u30F3\u30C9"));        // 結束バンド
  assert(HasKana("\uFF76\uFF9E"));                          // ｶﾞ, half width
  assert(!HasKana("\u6771\u4EAC"));        // 東京: could be Chinese
  assert(!HasKana("\u8AAA\u597D\u7684"));  // 說好的
  // The long-vowel mark and the middle dot alone don't count.
  assert(!HasKana("\u30FC\u30FB"));
  assert(!HasKana("Halo"));
  assert(!HasKana(""));
}

void TestFallsBackToOtherRegions(const CjkFont& font) {
  // 说 (simplified) isn't in Hong Kong's set: it comes from China's, not '?'.
  const std::string shuo = "\u8BF4";
  assert(!font.Find(Region::kHongKong, U'\u8BF4', kSmallText));
  lcdn::cfa635::Frame drawn;
  lcdn::cfa635::DrawLine(drawn, 0, 0, shuo, font, Region::kHongKong,
                         kSmallText);
  lcdn::cfa635::Frame china;
  lcdn::cfa635::DrawLine(china, 0, 0, shuo, font, Region::kChina, kSmallText);
  assert(drawn == china);
  // 嘅 (Cantonese) isn't in Taiwan's: Hong Kong's.
  lcdn::cfa635::Frame ge;
  lcdn::cfa635::DrawLine(ge, 0, 0, "\u5605", font, Region::kTaiwan, kSmallText);
  lcdn::cfa635::Frame hong_kong;
  lcdn::cfa635::DrawLine(hong_kong, 0, 0, "\u5605", font, Region::kHongKong,
                         kSmallText);
  assert(ge == hong_kong);
}

void TestLoadRefusesDamage(const std::vector<uint8_t>& file) {
  const auto load = [](std::vector<uint8_t> bytes) {
    return CjkFont::Load(bytes).has_value();
  };
  assert(load(file));
  assert(!load({}));
  std::vector<uint8_t> bytes = file;
  bytes[0] = 'X';  // the magic
  assert(!load(bytes));
  // Cut short in the pools, in the entries, or one byte too long.
  assert(!load({file.begin(), file.begin() + 100}));
  assert(!load({file.begin(), file.end() - 8}));
  bytes = file;
  bytes.push_back(0);
  assert(!load(bytes));
  // More bitmaps than there are: the pools run past the end.
  bytes = file;
  bytes[11] = 0x7F;
  assert(!load(bytes));
  // A width wider than the bitmap: the first small one, after the pools.
  const size_t small_count =
      static_cast<size_t>(file[8]) | (static_cast<size_t>(file[9]) << 8U);
  const size_t large_count =
      static_cast<size_t>(file[12]) | (static_cast<size_t>(file[13]) << 8U);
  const size_t widths = 32 + (small_count * 32) + (large_count * 128);
  bytes = file;
  bytes[widths] = 17;
  assert(!load(bytes));
  bytes = file;
  bytes[widths + small_count] = 33;
  assert(!load(bytes));
  // Japan's (the last region's) code points out of order, or a bitmap out
  // of range.
  const size_t japan =
      static_cast<size_t>(file[28]) | (static_cast<size_t>(file[29]) << 8U);
  const size_t entries = file.size() - (8 * japan);
  bytes = file;
  bytes[entries + 8] = 0;
  bytes[entries + 9] = 0;
  bytes[entries + 10] = 0;
  assert(!load(bytes));
  bytes = file;
  bytes[entries + 5] = 0xFF;
  assert(!load(bytes));
  bytes = file;
  bytes[entries + 7] = 0xFF;
  assert(!load(bytes));
}

}  // namespace

int main() {
  const std::vector<uint8_t> file = ReadFontFile();
  const std::optional<CjkFont> font = CjkFont::Load(file);
  assert(font);
  TestFind(*font);
  TestDrawLine(*font);
  TestSplitLine(*font);
  TestHasKana();
  TestIdeographicSpace(*font);
  TestFallsBackToOtherRegions(*font);
  TestLoadRefusesDamage(file);
  return 0;
}
