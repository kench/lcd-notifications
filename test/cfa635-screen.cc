#undef NDEBUG
#include <cassert>
#include <string>
#include <vector>

#include "cfa635/screen.h"

namespace {

using lcdn::cfa635::BlankScreen;
using lcdn::cfa635::Diff;
using lcdn::cfa635::FitRow;
using lcdn::cfa635::Screen;
using lcdn::cfa635::TextRun;

void TestFitRow() {
  assert(FitRow("Hi") == "Hi                  ");
  assert(FitRow("") == std::string(20, ' '));
  assert(FitRow("0123456789ABCDEFGHIJKLMNOP") == "0123456789ABCDEFGHIJ");
  // In the display's character set (ToCgrom()'s tests cover it): é (2
  // bytes) and → (3 bytes) are the CGROM's, ~ is elsewhere in it; a control
  // character and 📟 (4 bytes) have no form there.
  assert(FitRow("a\tb") == "a?b                 ");
  assert(FitRow("caf\xC3\xA9") == "caf\xA5                ");
  assert(FitRow("\xE2\x86\x92 OBS") == "\xDF OBS               ");
  assert(FitRow("\xF0\x9F\x93\x9F!") == "?!                  ");
  assert(FitRow("~ok") == "\xCEok                 ");
}

void TestDiffOfEqualScreensIsEmpty() {
  assert(Diff(BlankScreen(), BlankScreen()).empty());
}

void TestDiffFindsChangedStretches() {
  const Screen shown = BlankScreen();
  Screen wanted = BlankScreen();
  wanted[0] = FitRow("Hello");
  wanted[3] = FitRow("               live!");
  const std::vector<TextRun> runs = Diff(shown, wanted);
  assert(runs.size() == 2);
  assert((runs[0] == TextRun{.column = 0, .row = 0, .text = "Hello"}));
  assert((runs[1] == TextRun{.column = 15, .row = 3, .text = "live!"}));
}

void TestDiffJoinsNearbyChanges() {
  Screen shown = BlankScreen();
  shown[1] = FitRow("ab   cd          xy");
  Screen wanted = shown;
  // Changes at columns 0 and 5 (4 unchanged between): one run. Column 17,
  // 11 columns further on: its own run.
  wanted[1][0] = 'A';
  wanted[1][5] = 'C';
  wanted[1][17] = 'X';
  const std::vector<TextRun> runs = Diff(shown, wanted);
  assert(runs.size() == 2);
  assert((runs[0] == TextRun{.column = 0, .row = 1, .text = "Ab   C"}));
  assert((runs[1] == TextRun{.column = 17, .row = 1, .text = "X"}));
}

void TestDiffFromAShorterRow() {
  // A row that was never sent counts as entirely changed.
  Screen shown = BlankScreen();
  shown[2].clear();
  Screen wanted = BlankScreen();
  const std::vector<TextRun> runs = Diff(shown, wanted);
  assert(runs.size() == 1);
  assert((runs[0] == TextRun{.column = 0, .row = 2, .text = wanted[2]}));
}

}  // namespace

int main() {
  TestFitRow();
  TestDiffOfEqualScreensIsEmpty();
  TestDiffFindsChangedStretches();
  TestDiffJoinsNearbyChanges();
  TestDiffFromAShorterRow();
  return 0;
}
