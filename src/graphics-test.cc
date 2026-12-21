#include "graphics-test.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"

namespace lcdn {

namespace {

#include "graphics-test-bits.inc"

}  // namespace

std::vector<cfa635::Image> GraphicsTestImages() {
  std::vector<cfa635::Image> images;
  // The bitmaps are made for these sizes, so both images are always made.
  constexpr int kWidth = cfa635::kColumns * cfa635::kCellWidth;
  if (std::optional<cfa635::Image> title =
          cfa635::ImageFromBits(cfa635::kTextLeft, cfa635::kTextTop, kWidth,
                                2 * cfa635::kCellHeight, kTitleBits)) {
    images.push_back(std::move(*title));
  }
  if (std::optional<cfa635::Image> subtitle = cfa635::ImageFromBits(
          cfa635::kTextLeft, cfa635::kTextTop + (2 * cfa635::kCellHeight),
          kWidth, cfa635::kCellHeight, kSubtitleBits)) {
    images.push_back(std::move(*subtitle));
  }
  return images;
}

std::array<std::string, cfa635::kRows> GraphicsTestRows(
    std::chrono::milliseconds elapsed) {
  if (elapsed < kGraphicsTestOverwriteAt) {
    return {"", "", "", "\u25B6 Spotify  1:23/3:45"};
  }
  return {"TEXT", "", "               ROW 2", "\u25B6 Spotify  1:23/3:45"};
}

std::array<std::string, cfa635::kRows> GraphicsTestUnsupportedRows() {
  return {"Graphics test", "needs a CFA835:", "this display has no",
          "graphics"};
}

}  // namespace lcdn
