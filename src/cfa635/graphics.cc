#include "cfa635/graphics.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "cfa635/packet.h"

namespace lcdn::cfa635 {

namespace {

inline constexpr uint8_t kSendImageFromHost = 2;

bool OnScreen(int x, int y, int width, int height) {
  return x >= 0 && y >= 0 && width > 0 && height > 0 &&
         x + width <= kScreenWidth && y + height <= kScreenHeight;
}

}  // namespace

std::optional<Image> ImageFromBits(int x, int y, int width, int height,
                                   std::span<const uint8_t> bits) {
  if (!OnScreen(x, y, width, height)) {
    return std::nullopt;
  }
  const size_t stride = (static_cast<size_t>(width) + 7) / 8;
  if (bits.size() != stride * static_cast<size_t>(height)) {
    return std::nullopt;
  }
  Image image{.x = x, .y = y, .width = width, .height = height, .pixels = {}};
  image.pixels.reserve(static_cast<size_t>(width) *
                       static_cast<size_t>(height));
  for (int row = 0; row < height; ++row) {
    for (int column = 0; column < width; ++column) {
      const size_t index = (static_cast<size_t>(row) * stride) +
                           (static_cast<size_t>(column) / 8);
      const unsigned shift = 7U - (static_cast<unsigned>(column) % 8U);
      const bool ink = ((unsigned{bits[index]} >> shift) & 1U) != 0U;
      image.pixels.push_back(ink ? kInk : kPaper);
    }
  }
  return image;
}

bool IsValid(const Image& image) {
  return OnScreen(image.x, image.y, image.width, image.height) &&
         image.pixels.size() == static_cast<size_t>(image.width) *
                                    static_cast<size_t>(image.height) &&
         IsStreamSafe(image.pixels);
}

bool HasGraphics(std::string_view version) {
  return version.starts_with("CFA835:");
}

std::optional<Packet> SendImage(const Image& image) {
  if (!IsValid(image)) {
    return std::nullopt;
  }
  return Packet{
      .type = kDisplayGraphics,
      .data = {kSendImageFromHost, 0, static_cast<uint8_t>(image.x),
               static_cast<uint8_t>(image.y), static_cast<uint8_t>(image.width),
               static_cast<uint8_t>(image.height)}};
}

bool IsStreamSafe(std::span<const uint8_t> bytes) {
  return std::ranges::all_of(
      bytes, [](uint8_t byte) { return byte == kPaper || byte == kInk; });
}

}  // namespace lcdn::cfa635
