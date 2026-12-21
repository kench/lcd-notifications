#ifndef LCDN_SRC_GRAPHICS_TEST_H_
#define LCDN_SRC_GRAPHICS_TEST_H_

#include <array>
#include <chrono>
#include <string>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"

namespace lcdn {

// The tray menu's Graphics test: a Now Playing screen in the mixed layout,
// to check on a real CFA835 how images and text share the screen before the
// app draws Chinese and Japanese titles this way. The README says what to
// look for.

// How long the test stays on the display.
inline constexpr std::chrono::seconds kGraphicsTestTime{30};
// When it writes text over the images, to see which wins.
inline constexpr std::chrono::seconds kGraphicsTestOverwriteAt{5};

// A 32 px title over text rows 0 and 1 and a 16 px line over text row 2,
// each as wide as the text grid (cfa635::kTextLeft...), drawn from Noto Sans
// CJK (tools/render-graphics-test.py).
std::vector<cfa635::Image> GraphicsTestImages();

// The text rows (UTF-8) `elapsed` into the test: the status row on row 3,
// and from kGraphicsTestOverwriteAt on, "TEXT" over the start of the title
// (row 0) and "ROW 2" at the end of row 2.
std::array<std::string, cfa635::kRows> GraphicsTestRows(
    std::chrono::milliseconds elapsed);

// What the test shows instead on a display without graphics (the CFA635).
std::array<std::string, cfa635::kRows> GraphicsTestUnsupportedRows();

}  // namespace lcdn

#endif  // LCDN_SRC_GRAPHICS_TEST_H_
