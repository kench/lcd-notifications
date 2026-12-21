#include "graphics-test.h"

#include <array>
#include <string>

#include "cfa635/charset.h"
#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
#include "cfa635/packet.h"

namespace lcdn {

cfa635::Frame GraphicsTestFrame(const cfa635::CjkFont& font) {
  cfa635::Frame frame;
  cfa635::DrawLine(frame, 0, 0, "\u8AAA\u597D\u7684\u5E78\u798F\u5462", font,
                   cfa635::Region::kTaiwan,
                   cfa635::kLargeText);  // 說好的幸福呢
  cfa635::DrawLine(frame, 0, 2 * cfa635::kCellHeight,
                   "\u5468\u6770\u502B \u00B7 \u9B54\u6770\u5EA7", font,
                   cfa635::Region::kTaiwan,
                   cfa635::kSmallText);  // 周杰倫 · 魔杰座
  cfa635::DrawText(frame, 0, 3, cfa635::ToCgrom("\u25B6 Spotify  1:23/3:45"));
  return frame;
}

std::array<std::string, cfa635::kRows> GraphicsTestUnsupportedRows() {
  return {"Graphics test", "needs a CFA835:", "this display has no",
          "graphics"};
}

}  // namespace lcdn
