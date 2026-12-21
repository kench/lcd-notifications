#include "graphics-test.h"

#include <array>
#include <cstdint>
#include <string>

#include "cfa635/charset.h"
#include "cfa635/frame.h"
#include "cfa635/packet.h"

namespace lcdn {

namespace {

#include "graphics-test-bits.inc"

}  // namespace

cfa635::Frame GraphicsTestFrame() {
  cfa635::Frame frame;
  cfa635::DrawBits(frame, 0, 0, cfa635::kFrameWidth, 2 * cfa635::kCellHeight,
                   kTitleBits);
  cfa635::DrawBits(frame, 0, 2 * cfa635::kCellHeight, cfa635::kFrameWidth,
                   cfa635::kCellHeight, kSubtitleBits);
  cfa635::DrawText(frame, 0, 3, cfa635::ToCgrom("\u25B6 Spotify  1:23/3:45"));
  return frame;
}

std::array<std::string, cfa635::kRows> GraphicsTestUnsupportedRows() {
  return {"Graphics test", "needs a CFA835:", "this display has no",
          "graphics"};
}

}  // namespace lcdn
