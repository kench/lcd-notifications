#ifndef LCDN_SRC_CFA635_SCREEN_H_
#define LCDN_SRC_CFA635_SCREEN_H_

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "cfa635/packet.h"

namespace lcdn::cfa635 {

// What the 20x4 screen shows: kRows strings of exactly kColumns bytes in the
// display's character set.
using Screen = std::array<std::string, kRows>;

// A screen of spaces: what the display shows after Clear Screen.
Screen BlankScreen();

// `text` (UTF-8) as one row of display bytes, through FoldToAscii() (accents
// dropped, '?' for what has no ASCII form), cut or padded with spaces to
// kColumns. Using the display's own accented characters (its CGROM) is left
// for later.
std::string FitRow(std::string_view text);

struct TextRun {
  int column = 0;
  int row = 0;
  std::string text;

  bool operator==(const TextRun&) const = default;
};

// The writes that turn `shown` into `wanted`: one run per stretch of changed
// characters in a row. Stretches with only a few unchanged characters between
// them are joined, since a packet costs more than a few bytes.
std::vector<TextRun> Diff(const Screen& shown, const Screen& wanted);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_SCREEN_H_
