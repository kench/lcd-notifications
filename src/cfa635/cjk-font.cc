#include "cfa635/cjk-font.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cfa635/ascii.h"
#include "cfa635/frame.h"

namespace lcdn::cfa635 {

namespace {

// The file's layout: see tools/make-cjk-font.py.
constexpr std::string_view kMagic = "LCDNCJK1";
constexpr size_t kHeaderSize = 32;
constexpr size_t kEntrySize = 8;

size_t BitmapSize(int size) {
  return static_cast<size_t>(size) * static_cast<size_t>(size) / 8;
}

uint32_t ReadU32(std::span<const uint8_t> bytes, size_t at) {
  return static_cast<uint32_t>(bytes[at]) |
         (static_cast<uint32_t>(bytes[at + 1]) << 8U) |
         (static_cast<uint32_t>(bytes[at + 2]) << 16U) |
         (static_cast<uint32_t>(bytes[at + 3]) << 24U);
}

uint16_t ReadU16(std::span<const uint8_t> bytes, size_t at) {
  return static_cast<uint16_t>(static_cast<unsigned>(bytes[at]) |
                               (static_cast<unsigned>(bytes[at + 1]) << 8U));
}

// The glyph for `code_point` in `region`'s forms, or another region's if
// its set lacks it, or '?' if none has it.
std::optional<Glyph> FindOrReplace(const CjkFont& font, Region region,
                                   char32_t code_point, int size) {
  if (std::optional<Glyph> glyph = font.Find(region, code_point, size)) {
    return glyph;
  }
  for (const Region other :
       {Region::kHongKong, Region::kTaiwan, Region::kChina, Region::kJapan}) {
    if (std::optional<Glyph> glyph = font.Find(other, code_point, size)) {
      return glyph;
    }
  }
  return font.Find(region, U'?', size);
}

// Calls `draw` with each character's glyph in turn; returns the width.
template <typename Draw>
int Layout(std::string_view text, const CjkFont& font, Region region, int size,
           Draw draw) {
  int x = 0;
  size_t i = 0;
  while (i < text.size()) {
    const std::optional<char32_t> code_point = DecodeUtf8(text, &i);
    const std::optional<Glyph> glyph =
        FindOrReplace(font, region, code_point.value_or(U'?'), size);
    if (glyph) {
      draw(x, *glyph);
      x += glyph->width;
    }
  }
  return x;
}

}  // namespace

std::optional<CjkFont> CjkFont::Load(std::span<const uint8_t> file) {
  if (file.size() < kHeaderSize ||
      std::string_view(reinterpret_cast<const char*>(file.data()),
                       kMagic.size()) != kMagic) {
    return std::nullopt;
  }
  const size_t small_count = ReadU32(file, 8);
  const size_t large_count = ReadU32(file, 12);
  size_t at = kHeaderSize;
  const size_t small_bytes = small_count * BitmapSize(kSmallText);
  const size_t large_bytes = large_count * BitmapSize(kLargeText);
  if (file.size() - at <
      small_bytes + large_bytes + small_count + large_count) {
    return std::nullopt;
  }
  CjkFont font;
  font.small_ = file.subspan(at, small_bytes);
  at += small_bytes;
  font.large_ = file.subspan(at, large_bytes);
  at += large_bytes;
  font.small_widths_ = file.subspan(at, small_count);
  at += small_count;
  font.large_widths_ = file.subspan(at, large_count);
  at += large_count;
  const auto too_wide = [](std::span<const uint8_t> widths, int size) {
    return std::ranges::any_of(
        widths, [&](uint8_t w) { return std::cmp_greater(w, size); });
  };
  if (too_wide(font.small_widths_, kSmallText) ||
      too_wide(font.large_widths_, kLargeText)) {
    return std::nullopt;
  }
  for (size_t region = 0; region < kRegions; ++region) {
    const size_t bytes = ReadU32(file, 16 + (4 * region)) * kEntrySize;
    if (file.size() - at < bytes) {
      return std::nullopt;
    }
    font.entries_[region] = file.subspan(at, bytes);
    at += bytes;
    // Every entry's bitmaps must be in the pools, and the code points in
    // order, for Find()'s binary search.
    uint32_t previous = 0;
    for (size_t entry = 0; entry < bytes; entry += kEntrySize) {
      const std::span<const uint8_t> entries = font.entries_[region];
      const uint32_t code_point = ReadU32(entries, entry);
      if ((entry > 0 && code_point <= previous) ||
          ReadU16(entries, entry + 4) >= small_count ||
          ReadU16(entries, entry + 6) >= large_count) {
        return std::nullopt;
      }
      previous = code_point;
    }
  }
  if (at != file.size()) {
    return std::nullopt;
  }
  return font;
}

std::optional<Glyph> CjkFont::Find(Region region, char32_t code_point,
                                   int size) const {
  if (size != kSmallText && size != kLargeText) {
    return std::nullopt;
  }
  const std::span<const uint8_t> entries =
      entries_[static_cast<size_t>(region)];
  size_t low = 0;
  size_t high = entries.size() / kEntrySize;
  while (low < high) {
    const size_t middle = low + ((high - low) / 2);
    const uint32_t found = ReadU32(entries, middle * kEntrySize);
    if (found < code_point) {
      low = middle + 1;
    } else if (found > code_point) {
      high = middle;
    } else {
      const bool small = size == kSmallText;
      const size_t index =
          ReadU16(entries, (middle * kEntrySize) + (small ? 4 : 6));
      const size_t bytes = BitmapSize(size);
      return Glyph{
          .size = size,
          .width = (small ? small_widths_ : large_widths_)[index],
          .bits = (small ? small_ : large_).subspan(index * bytes, bytes)};
    }
  }
  return std::nullopt;
}

bool HasKana(std::string_view text) {
  size_t i = 0;
  while (i < text.size()) {
    const char32_t c = DecodeUtf8(text, &i).value_or(U'?');
    // Hiragana and katakana (not the marks they share with CJK, U+3099-309C
    // and U+30FC, which Chinese text doesn't use either), their small
    // phonetic extensions, and half-width katakana.
    if ((c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30FA) ||
        (c >= 0x31F0 && c <= 0x31FF) || (c >= 0xFF66 && c <= 0xFF9D)) {
      return true;
    }
  }
  return false;
}

int LineWidth(std::string_view text, const CjkFont& font, Region region,
              int size) {
  return Layout(text, font, region, size, [](int, const Glyph&) {});
}

namespace {

constexpr std::string_view kIdeographicSpace = "\u3000";

bool IsSpace(char32_t c) { return c == U' ' || c == U'\u3000'; }

// Marks that shouldn't end a piece: they open what follows.
bool IsOpening(char32_t c) {
  return std::u32string_view(
             U"([{\u2018\u201C\u3008\u300A\u300C\u300E"
             U"\u3010\u3014\u3016\u3018\uFF08\uFF3B"
             U"\uFF5B")
             .find(c) != std::u32string_view::npos;
}

// Marks that shouldn't start one: they close or follow what's before.
bool IsClosing(char32_t c) {
  return std::u32string_view(
             U")]},.!?:;\u2019\u201D\u2026\u3001\u3002"
             U"\u3009\u300B\u300D\u300F\u3011\u3015"
             U"\u3017\u3019\u30FB\uFF01\uFF09\uFF0C"
             U"\uFF0E\uFF1A\uFF1B\uFF1F\uFF3D\uFF5D")
             .find(c) != std::u32string_view::npos;
}

// The length of the space (ASCII or ideographic) at text[at], or 0.
size_t SpaceAt(std::string_view text, size_t at) {
  if (at < text.size() && text[at] == ' ') {
    return 1;
  }
  return text.substr(at).starts_with(kIdeographicSpace)
             ? kIdeographicSpace.size()
             : 0;
}

}  // namespace

std::vector<std::string> SplitLine(std::string_view text, const CjkFont& font,
                                   Region region, int size, int width) {
  // Text that fits is unchanged, spaces and all.
  if (LineWidth(text, font, region, size) <= width) {
    return {std::string(text)};
  }
  std::vector<std::string> pieces;
  const auto finish = [&](size_t begin, size_t end) {
    std::string_view piece = text.substr(begin, end - begin);
    while (true) {
      if (piece.ends_with(' ')) {
        piece.remove_suffix(1);
      } else if (piece.ends_with(kIdeographicSpace)) {
        piece.remove_suffix(kIdeographicSpace.size());
      } else {
        break;
      }
    }
    if (!piece.empty()) {
      pieces.emplace_back(piece);
    }
  };
  size_t start = 0;  // Where the current piece starts.
  int used = 0;      // Its width so far.
  size_t space = 0;  // After its last space, if > start.
  // The character before this one, and where it starts.
  char32_t previous = U' ';
  size_t previous_begin = 0;
  size_t i = 0;
  while (i < text.size()) {
    const size_t begin = i;
    const std::optional<char32_t> code_point = DecodeUtf8(text, &i);
    const char32_t c = code_point.value_or(U'?');
    if (begin == start && IsSpace(c)) {
      start = i;  // No piece starts with a space.
      continue;
    }
    const std::optional<Glyph> glyph = FindOrReplace(font, region, c, size);
    const int advance = glyph ? glyph->width : 0;
    if (used + advance > width && begin > start) {
      // Break after the last space, if there is one; else before this,
      // or before the one before if that keeps a closing mark off the start
      // of the next piece, or an opening one off the end of this.
      size_t end = begin;
      if (space > start) {
        end = space;
      } else if (previous_begin > start &&
                 (IsClosing(c) || IsOpening(previous))) {
        end = previous_begin;
      }
      finish(start, end);
      start = end;
      while (start < begin && SpaceAt(text, start) > 0) {
        start += SpaceAt(text, start);
      }
      used = LineWidth(text.substr(start, begin - start), font, region, size);
      space = 0;
      if (used + advance > width) {
        finish(start, begin);
        start = begin;
        used = 0;
      }
      if (begin == start && IsSpace(c)) {
        start = i;  // Nor with the space it broke at.
        continue;
      }
    }
    used += advance;
    if (IsSpace(c)) {
      space = i;
    }
    previous = c;
    previous_begin = begin;
  }
  finish(start, text.size());
  return pieces;
}

int DrawLine(Frame& frame, int x, int y, std::string_view text,
             const CjkFont& font, Region region, int size) {
  return Layout(text, font, region, size, [&](int left, const Glyph& glyph) {
    // Only the glyph's own columns, so it doesn't cover the next one.
    const auto size = static_cast<size_t>(glyph.size);
    const auto width = static_cast<size_t>(glyph.width);
    const size_t stride = (width + 7) / 8;
    std::vector<uint8_t> bits(stride * size, 0);
    for (size_t row = 0; row < size; ++row) {
      for (size_t column = 0; column < width; ++column) {
        const unsigned shift = 7U - static_cast<unsigned>(column % 8);
        const uint8_t byte = glyph.bits[(row * (size / 8)) + (column / 8)];
        bits[(row * stride) + (column / 8)] |=
            static_cast<uint8_t>(byte & (1U << shift));
      }
    }
    DrawBits(frame, x + left, y, glyph.width, glyph.size, bits);
  });
}

}  // namespace lcdn::cfa635
