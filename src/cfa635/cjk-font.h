#ifndef LCDN_SRC_CFA635_CJK_FONT_H_
#define LCDN_SRC_CFA635_CJK_FONT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cfa635/frame.h"

// Chinese and Japanese text for the CFA835, whose character set has none:
// Noto Sans CJK drawn as 1-bit bitmaps by tools/make-cjk-font.py
// (resources/fonts/noto-cjk.bin, SIL Open Font License 1.1), 16 and 32 px
// high, with Latin letters and punctuation from the same fonts.

namespace lcdn::cfa635 {

// Whose forms of the characters: the same character is drawn differently in
// Hong Kong, Taiwan, mainland China and Japan.
enum class Region : uint8_t { kHongKong, kTaiwan, kChina, kJapan };

inline constexpr int kSmallText = 16;
inline constexpr int kLargeText = 32;

// One character's bitmap: `size` rows of size / 8 bytes, most significant
// bit first, 1 for ink. Only the first `width` columns (its advance in the
// font, 0 to size) are the character's: size for CJK, half for ASCII.
struct Glyph {
  int size = 0;
  int width = 0;
  std::span<const uint8_t> bits;
};

class CjkFont {
 public:
  // The font in `file` (noto-cjk.bin), which must outlive it; nullopt if the
  // file isn't one.
  static std::optional<CjkFont> Load(std::span<const uint8_t> file);

  // `code_point` in `region`'s forms, at `size` (kSmallText or kLargeText);
  // nullopt if the font doesn't have it.
  std::optional<Glyph> Find(Region region, char32_t code_point, int size) const;

 private:
  static constexpr size_t kRegions = 4;

  std::span<const uint8_t> small_;
  std::span<const uint8_t> large_;
  std::span<const uint8_t> small_widths_;
  std::span<const uint8_t> large_widths_;
  std::array<std::span<const uint8_t>, kRegions> entries_;
};

// Whether `text` (UTF-8) has hiragana or katakana: it's Japanese, so its
// characters should take Japan's forms.
bool HasKana(std::string_view text);

// The width in pixels of `text` (UTF-8) drawn by DrawLine().
int LineWidth(std::string_view text, const CjkFont& font, Region region,
              int size);

// `text` (UTF-8) in pieces that DrawLine() draws at most `width` px wide, to
// show one after another: each ends after a space (ASCII or ideographic)
// where one fits (spaces where it breaks are dropped), or else between
// characters, keeping opening marks such as 《 and （ off the end of a piece
// and closing ones such as 》 ， and 。 off the start of the next. Text that
// fits is one piece, and so is empty text.
std::vector<std::string> SplitLine(std::string_view text, const CjkFont& font,
                                   Region region, int size, int width);

// Draws `text` (UTF-8) with its top left at (x, y) of the frame, `size` px
// high, one character after another, and returns its width, in `region`'s
// forms. A character outside `region`'s set comes from another region's
// (Hong Kong's, Taiwan's, mainland China's, Japan's: the first that has it),
// so simplified characters still show with Taiwan's forms; one none has (or
// malformed UTF-8) is drawn as '?'. What falls outside the frame is cut off.
int DrawLine(Frame& frame, int x, int y, std::string_view text,
             const CjkFont& font, Region region, int size);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_CJK_FONT_H_
