#include "cfa635/frame.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/screen.h"

namespace lcdn::cfa635 {

namespace {

#include "cfa635/cgrom-font.inc"

// The CGROM's dots per character, and the pixels per dot in text mode.
constexpr int kDotColumns = 5;
constexpr int kDotRows = 8;
constexpr int kDotSize = 2;

size_t Index(int x, int y) {
  return (static_cast<size_t>(y) * kFrameWidth) + static_cast<size_t>(x);
}

void Set(Frame& frame, int x, int y, uint8_t shade) {
  if (x >= 0 && y >= 0 && x < kFrameWidth && y < kFrameHeight) {
    frame.pixels[Index(x, y)] = shade;
  }
}

// The pixels of the frame from (x, y), `width` by `height`, as an image on
// the screen.
Image Cut(const Frame& frame, int x, int y, int width, int height) {
  Image image{.x = kTextLeft + x,
              .y = kTextTop + y,
              .width = width,
              .height = height,
              .pixels = {}};
  image.pixels.reserve(static_cast<size_t>(width) *
                       static_cast<size_t>(height));
  for (int row = y; row < y + height; ++row) {
    const auto start =
        frame.pixels.begin() + static_cast<std::ptrdiff_t>(Index(x, row));
    image.pixels.insert(image.pixels.end(), start, start + width);
  }
  return image;
}

}  // namespace

void DrawText(Frame& frame, int column, int row, std::string_view bytes) {
  if (row < 0 || row >= kRows || column < 0 || column >= kColumns) {
    return;
  }
  DrawTextAt(frame, column * kCellWidth, row * kCellHeight,
             bytes.substr(0, static_cast<size_t>(kColumns - column)));
}

void DrawTextAt(Frame& frame, int x, int y, std::string_view bytes) {
  for (size_t i = 0; i < bytes.size(); ++i) {
    const int left = x + (static_cast<int>(i) * kCellWidth);
    if (left >= kFrameWidth) {
      break;
    }
    const auto code = static_cast<uint8_t>(bytes[i]);
    const std::array<uint8_t, kDotRows>& glyph = kCgromGlyphs[code];
    for (int dot_row = 0; dot_row < kDotRows; ++dot_row) {
      for (int dot = 0; dot < kDotColumns; ++dot) {
        const auto shift = static_cast<unsigned>(kDotColumns - 1 - dot);
        const bool lit =
            ((unsigned{glyph[static_cast<size_t>(dot_row)]} >> shift) & 1U) !=
            0U;
        for (int dy = 0; dy < kDotSize; ++dy) {
          for (int dx = 0; dx < kDotSize; ++dx) {
            Set(frame, left + (dot * kDotSize) + dx,
                y + (dot_row * kDotSize) + dy, lit ? kInk : kPaper);
          }
        }
      }
    }
  }
}

void DrawBits(Frame& frame, int x, int y, int width, int height,
              std::span<const uint8_t> bits) {
  if (width <= 0 || height <= 0) {
    return;
  }
  const size_t stride = (static_cast<size_t>(width) + 7) / 8;
  if (bits.size() != stride * static_cast<size_t>(height)) {
    return;
  }
  for (int row = 0; row < height; ++row) {
    for (int column = 0; column < width; ++column) {
      const size_t index = (static_cast<size_t>(row) * stride) +
                           (static_cast<size_t>(column) / 8);
      const unsigned shift = 7U - (static_cast<unsigned>(column) % 8U);
      const bool ink = ((unsigned{bits[index]} >> shift) & 1U) != 0U;
      Set(frame, x + column, y + row, ink ? kInk : kPaper);
    }
  }
}

Frame FrameFromScreen(const Screen& screen) {
  Frame frame;
  for (int row = 0; row < kRows; ++row) {
    DrawText(frame, 0, row, screen[static_cast<size_t>(row)]);
  }
  return frame;
}

Image WholeFrame(const Frame& frame) {
  return Cut(frame, 0, 0, kFrameWidth, kFrameHeight);
}

std::vector<Image> FrameChanges(const Frame& shown, const Frame& wanted) {
  // Each band's first and last changed columns (last < first: none).
  std::array<int, kRows> first{};
  std::array<int, kRows> last{};
  for (int band = 0; band < kRows; ++band) {
    const auto b = static_cast<size_t>(band);
    first[b] = kFrameWidth;
    last[b] = -1;
    for (int y = band * kCellHeight; y < (band + 1) * kCellHeight; ++y) {
      for (int x = 0; x < kFrameWidth; ++x) {
        if (shown.pixels[Index(x, y)] != wanted.pixels[Index(x, y)]) {
          first[b] = x < first[b] ? x : first[b];
          last[b] = x > last[b] ? x : last[b];
        }
      }
    }
  }
  // One image for each run of changed bands, so a 32 px line moves at once.
  std::vector<Image> images;
  for (int band = 0; band < kRows;) {
    if (last[static_cast<size_t>(band)] < first[static_cast<size_t>(band)]) {
      ++band;
      continue;
    }
    int left = kFrameWidth;
    int right = -1;
    const int top = band;
    for (; band < kRows &&
           last[static_cast<size_t>(band)] >= first[static_cast<size_t>(band)];
         ++band) {
      const auto b = static_cast<size_t>(band);
      left = first[b] < left ? first[b] : left;
      right = last[b] > right ? last[b] : right;
    }
    images.push_back(Cut(wanted, left, top * kCellHeight, right - left + 1,
                         (band - top) * kCellHeight));
  }
  return images;
}

}  // namespace lcdn::cfa635
