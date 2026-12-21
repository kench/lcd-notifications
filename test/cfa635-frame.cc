#undef NDEBUG
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "cfa635/frame.h"
#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/screen.h"

namespace {

using lcdn::cfa635::Frame;
using lcdn::cfa635::Image;
using lcdn::cfa635::kInk;
using lcdn::cfa635::kPaper;

uint8_t At(const Frame& frame, int x, int y) {
  return frame.pixels[(static_cast<size_t>(y) * lcdn::cfa635::kFrameWidth) +
                      static_cast<size_t>(x)];
}

// The 5x8 dots of the cell at (column, row), as text: '#' lit.
std::vector<std::string> Dots(const Frame& frame, int column, int row) {
  std::vector<std::string> dots;
  for (int dot_row = 0; dot_row < 8; ++dot_row) {
    std::string line;
    for (int dot = 0; dot < 6; ++dot) {
      const int x = (column * 12) + (dot * 2);
      const int y = (row * 16) + (dot_row * 2);
      // Each dot is 2x2 pixels, all the same.
      const uint8_t shade = At(frame, x, y);
      assert(At(frame, x + 1, y) == shade && At(frame, x, y + 1) == shade &&
             At(frame, x + 1, y + 1) == shade);
      line += shade == kInk ? '#' : '.';
    }
    dots.push_back(line);
  }
  return dots;
}

void TestDrawText() {
  Frame frame;
  lcdn::cfa635::DrawText(frame, 1, 2, "Hp");
  // The CGROM's H and p (CFA835 datasheet, figure 12), with the cell's
  // sixth column blank.
  assert((Dots(frame, 1, 2) ==
          std::vector<std::string>{"#...#.", "#...#.", "#...#.", "#####.",
                                   "#...#.", "#...#.", "#...#.", "......"}));
  assert((Dots(frame, 2, 2) ==
          std::vector<std::string>{"......", "......", "####..", "#...#.",
                                   "####..", "#.....", "#.....", "......"}));
  // Nothing else is drawn.
  assert(Dots(frame, 0, 2)[3] == "......");
  assert(Dots(frame, 1, 1)[3] == "......");

  // The user-defined characters (0x00-0x0F) are blank; a space clears.
  Frame other;
  lcdn::cfa635::DrawText(other, 0, 0, std::string("\x01\x0F", 2));
  assert(other == Frame{});
  lcdn::cfa635::DrawText(frame, 1, 2, " ");
  assert(Dots(frame, 1, 2)[3] == "......");

  // Cut at the end of the row; off the grid, nothing.
  Frame row_end;
  lcdn::cfa635::DrawText(row_end, 19, 0, "HB");
  assert(Dots(row_end, 19, 0)[3] == "#####.");
  Frame off;
  lcdn::cfa635::DrawText(off, 0, 4, "A");
  lcdn::cfa635::DrawText(off, 0, -1, "A");
  lcdn::cfa635::DrawText(off, -1, 0, "A");
  lcdn::cfa635::DrawText(off, 20, 0, "A");
  assert(off == Frame{});
}

void TestDrawTextAt() {
  // Off the grid: the same dots, moved, and cut off at the frame's edges.
  Frame on_grid;
  lcdn::cfa635::DrawText(on_grid, 0, 3, "HB");
  Frame moved;
  lcdn::cfa635::DrawTextAt(moved, 3, 50, "HB");
  for (int y = 48; y < 62; ++y) {
    for (int x = 0; x < 24; ++x) {
      assert(At(moved, x + 3, y + 2) == At(on_grid, x, y));
    }
  }
  for (int x = 0; x < 3; ++x) {
    assert(At(moved, x, 55) == kPaper);
  }
  Frame clipped;
  lcdn::cfa635::DrawTextAt(clipped, -8, 60, "HHHHHHHHHHHHHHHHHHHHHHHH");
  lcdn::cfa635::DrawTextAt(clipped, 300, 0, "H");
  // The first H's right stroke, then the gap after it.
  assert(At(clipped, 0, 63) == kInk && At(clipped, 2, 63) == kPaper);
}

void TestDrawBits() {
  Frame frame;
  // 9 wide: two bytes a row.
  const std::array<uint8_t, 4> bits = {0b10000000, 0b10000000, 0b01000000,
                                       0b00000000};
  lcdn::cfa635::DrawBits(frame, 10, 20, 9, 2, bits);
  assert(At(frame, 10, 20) == kInk);
  assert(At(frame, 18, 20) == kInk);
  assert(At(frame, 11, 21) == kInk);
  assert(At(frame, 11, 20) == kPaper);
  // Cut off at the frame's edge.
  lcdn::cfa635::DrawBits(frame, 236, 63, 9, 2, bits);
  assert(At(frame, 236, 63) == kInk);
  // The wrong size, or nothing to draw: unchanged.
  const Frame before = frame;
  lcdn::cfa635::DrawBits(frame, 0, 0, 9, 3, bits);
  lcdn::cfa635::DrawBits(frame, 0, 0, 0, 2, {});
  assert(frame == before);
}

void TestWholeFrameAndChanges() {
  lcdn::cfa635::Screen screen = lcdn::cfa635::BlankScreen();
  screen[0] = lcdn::cfa635::FitDisplayRow("Halo");
  screen[3] = lcdn::cfa635::FitDisplayRow("\x10 Spotify  1:23/3:45");
  const Frame shown = lcdn::cfa635::FrameFromScreen(screen);
  assert(Dots(shown, 0, 0)[3] == "#####.");

  const Image whole = lcdn::cfa635::WholeFrame(shown);
  assert(whole.x == 2 && whole.y == 2 && whole.width == 240 &&
         whole.height == 64);
  assert(whole.pixels == shown.pixels);
  assert(lcdn::cfa635::IsValid(whole));

  assert(lcdn::cfa635::FrameChanges(shown, shown).empty());

  // The time ticks: one strip, the changed digit's cell, on row 3.
  screen[3] = lcdn::cfa635::FitDisplayRow("\x10 Spotify  1:24/3:45");
  const Frame wanted = lcdn::cfa635::FrameFromScreen(screen);
  const std::vector<Image> changes = lcdn::cfa635::FrameChanges(shown, wanted);
  assert(changes.size() == 1);
  const Image& strip = changes[0];
  assert(strip.y == 2 + 48 && strip.height == 16);
  assert(strip.x >= 2 + (14 * 12) && strip.x + strip.width <= 2 + (15 * 12));
  assert(lcdn::cfa635::IsValid(strip));

  // Two rows apart change: one strip each.
  screen[0] = lcdn::cfa635::FitDisplayRow("Hello");
  assert(
      lcdn::cfa635::FrameChanges(shown, lcdn::cfa635::FrameFromScreen(screen))
          .size() == 2);

  // Rows next to each other: one image over both, as wide as both changes.
  lcdn::cfa635::Screen two = lcdn::cfa635::BlankScreen();
  two[1] = lcdn::cfa635::FitDisplayRow("A");
  two[2] = lcdn::cfa635::FitDisplayRow("   B");
  const std::vector<Image> merged = lcdn::cfa635::FrameChanges(
      lcdn::cfa635::FrameFromScreen(lcdn::cfa635::BlankScreen()),
      lcdn::cfa635::FrameFromScreen(two));
  assert(merged.size() == 1);
  assert(merged[0].y == 2 + 16 && merged[0].height == 32);
  assert(merged[0].x == 2 && merged[0].x + merged[0].width <= 2 + (4 * 12));
  assert(merged[0].x + merged[0].width > 2 + (3 * 12));
  assert(lcdn::cfa635::IsValid(merged[0]));
}

}  // namespace

int main() {
  TestDrawText();
  TestDrawTextAt();
  TestDrawBits();
  TestWholeFrameAndChanges();
  return 0;
}
