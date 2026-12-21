#ifndef LCDN_SRC_GRAPHICS_TEST_H_
#define LCDN_SRC_GRAPHICS_TEST_H_

#include <array>
#include <chrono>
#include <string>

#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
#include "cfa635/packet.h"

namespace lcdn {

// The tray menu's Graphics test (CFA835): a Now Playing screen in the mixed
// layout drawn as one frame, the way the app will draw Chinese and Japanese
// titles. The README says what it should look like.

// How long the test stays on the display.
inline constexpr std::chrono::seconds kGraphicsTestTime{30};

// A 32 px title over text rows 0 and 1, a 16 px line over row 2, both in
// `font` (Taiwan's forms), and the status row in the display's own font.
cfa635::Frame GraphicsTestFrame(const cfa635::CjkFont& font);

// What the test shows instead on a display without graphics (the CFA635).
std::array<std::string, cfa635::kRows> GraphicsTestUnsupportedRows();

}  // namespace lcdn

#endif  // LCDN_SRC_GRAPHICS_TEST_H_
