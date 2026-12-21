#ifndef LCDN_SRC_CFA635_GRAPHICS_H_
#define LCDN_SRC_CFA635_GRAPHICS_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "cfa635/packet.h"

// The CFA835's graphics (datasheet, command 40: Display Graphic Options):
// its 244x68 screen can take raw pixels from the host. The CFA635 has no such
// command; never send it one (HasGraphics()).

namespace lcdn::cfa635 {

inline constexpr int kScreenWidth = 244;
inline constexpr int kScreenHeight = 68;

// Text mode's grid in pixels: kColumns x kRows cells of 12 x 16, starting at
// (2, 2), so text covers x 2-241 and y 2-65 (seen with the Graphics test on a
// CFA835: text written later erased images in exactly that area).
inline constexpr int kTextLeft = 2;
inline constexpr int kTextTop = 2;
inline constexpr int kCellWidth = 12;
inline constexpr int kCellHeight = 16;

// The two shades the app draws with: one byte per pixel, the display uses the
// top four bits. 0x00 lights a pixel as text does (light on the blue CFA835),
// 0xFF leaves it as the background. Only these two values are ever streamed:
// no run of them can be read as a valid packet (IsStreamSafe()), so even if
// the display missed the command and took the pixels for packets, nothing
// would happen.
inline constexpr uint8_t kInk = 0x00;
inline constexpr uint8_t kPaper = 0xFF;

// A rectangle of pixels for the screen at (x, y): width * height bytes, left
// to right, top to bottom, each kPaper or kInk.
struct Image {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
  std::vector<uint8_t> pixels;

  bool operator==(const Image&) const = default;
};

// An image from a 1-bit bitmap: each row is (width + 7) / 8 bytes, most
// significant bit first, 1 for ink. Nullopt if `bits` is the wrong size or
// the rectangle isn't on the screen.
std::optional<Image> ImageFromBits(int x, int y, int width, int height,
                                   std::span<const uint8_t> bits);

// Whether `image` fits on the screen, has the right number of pixels, and
// every pixel is kPaper or kInk.
bool IsValid(const Image& image);

// Whether the version (from Identify()) is a display with command 40: the
// CFA835.
bool HasGraphics(std::string_view version);

// The command that starts streaming `image` (subcommand 2, no transparency,
// no RLE): its pixels follow it raw, with Session::SendWithStream().
// Nullopt if the image isn't IsValid().
std::optional<Packet> SendImage(const Image& image);

// Whether no packet can be read out of `bytes`, wherever a parser starts in
// them: true if every byte is 0x00 or 0xFF (kInk or kPaper). (A packet needs
// a length of at most 124, so its second byte is 0x00; its CRC would then
// have to be 47 0F or 87 F0, which aren't those values.)
bool IsStreamSafe(std::span<const uint8_t> bytes);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_GRAPHICS_H_
