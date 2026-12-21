#ifndef LCDN_SRC_CFA635_FRAME_H_
#define LCDN_SRC_CFA635_FRAME_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/screen.h"

// A page drawn as pixels, for the CFA835: the text grid's area (240x64 from
// (kTextLeft, kTextTop)), sent as images (cfa635/graphics.h) instead of
// text. Text written with command 31 erases images on the grid, so a page is
// either text or a frame, never both.

namespace lcdn::cfa635 {

inline constexpr int kFrameWidth = kColumns * kCellWidth;
inline constexpr int kFrameHeight = kRows * kCellHeight;

// kFrameWidth x kFrameHeight pixels, left to right, top to bottom, each
// kInk or kPaper.
struct Frame {
  std::vector<uint8_t> pixels = std::vector<uint8_t>(
      static_cast<size_t>(kFrameWidth) * static_cast<size_t>(kFrameHeight),
      kPaper);

  bool operator==(const Frame&) const = default;
};

// Draws display bytes (from ToCgrom()) from cell (column, row) on as text
// mode shows them: the CGROM's 5x8 dots, each 2x2 pixels, in 12x16 cells.
// Stops at the end of the row; codes 0x00-0x0F (the user-defined
// characters) are left blank. Does nothing off the grid.
void DrawText(Frame& frame, int column, int row, std::string_view bytes);

// DrawText() from pixel (x, y) of the frame, for text that isn't on the
// grid: the first character's cell has its top left there, and what falls
// outside the frame is cut off.
void DrawTextAt(Frame& frame, int x, int y, std::string_view bytes);

// Pastes a 1-bit bitmap (rows of (width + 7) / 8 bytes, most significant bit
// first, 1 for ink, as ImageFromBits()) with its top left at (x, y) of the
// frame; what falls outside the frame is cut off. Does nothing if `bits` is
// the wrong size.
void DrawBits(Frame& frame, int x, int y, int width, int height,
              std::span<const uint8_t> bits);

// A text screen (each row kColumns display bytes) drawn as a frame.
Frame FrameFromScreen(const Screen& screen);

// The whole frame as one image, placed on the screen.
Image WholeFrame(const Frame& frame);

// The images that turn `shown` into `wanted`: for each run of 16-pixel bands
// (a text row's height) with changes, one image from the first to the last
// changed column in them, so text taller than a band moves all at once.
// Empty if they're the same.
std::vector<Image> FrameChanges(const Frame& shown, const Frame& wanted);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_FRAME_H_
