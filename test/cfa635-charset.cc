#undef NDEBUG
#include <cassert>
#include <string>

#include "cfa635/charset.h"
#include "cfa635/screen.h"

using lcdn::cfa635::CharsetTestRows;
using lcdn::cfa635::FitRow;
using lcdn::cfa635::ToCgrom;

namespace {

void TestAscii() {
  assert(ToCgrom("") == "");
  assert(ToCgrom("Hello, World! 123 #%&*+-/:;<=>?") ==
         "Hello, World! 123 #%&*+-/:;<=>?");
  // What the CGROM keeps at other codes.
  assert(ToCgrom("$@") == "\xA2\xA0");
  assert(ToCgrom("[\\]^_") == "\xFA\xFB\xFC\x1D\xC4");
  assert(ToCgrom("`{|}~") == "'\xFD\xFE\xFF\xCE");
  assert(ToCgrom("A$AP [Live]") ==
         "A\xA2"
         "AP \xFALive\xFC");
}

void TestLatin() {
  assert(ToCgrom("Beyonc\xC3\xA9") == "Beyonc\xA5");
  assert(ToCgrom("\xC3\x84\xC3\x96\xC3\x9C\xC3\xA4\xC3\xB6\xC3\xBC") ==
         "\x5B\x5C\x5E\x7B\x7C\x7E");
  assert(ToCgrom("Espa\xC3\xB1"
                 "a \xC2\xBF\xC2\xA1") ==
         "Espa\x7D"
         "a \x60\x40");
  assert(ToCgrom("Stra\xC3\x9F"
                 "e") ==
         "Stra\xBE"
         "e");
  assert(ToCgrom("\xC3\x85\xC3\xA5\xC3\x86\xC3\xA6\xC3\x98\xC3\xB8") ==
         "\xAE\xAF\xBC\xBD\xAB\xAC");
  assert(ToCgrom("\xC5\xA0\xC5\xBD\xC4\x8C\xC5\x99\xC4\x9F\xC5\x9F\xC4\xB1") ==
         "\xF3\xF4\xF0\xF7\xC9\xCB\xCD");
  // Not in the CGROM: the accent goes (â, ã, Ł), or one becomes two (Œ).
  assert(ToCgrom("\xC3\xA2\xC3\xA3 \xC5\x81\xC3\xB3"
                 "d\xC5\xBA") ==
         "aa L\xE9"
         "dz");
  assert(ToCgrom("\xC5\x92uvre") == "OEuvre");
}

void TestSymbols() {
  assert(ToCgrom("\xCE\x94\xCE\xA3\xCE\xA9\xCE\xB1\xCF\x80") ==
         "\xB0\xB8\xB5\x9C\xB6");
  assert(ToCgrom("\xC2\xBD \xC2\xB1 \xC2\xB5 \xC2\xA3 \xC2\xA5 \xC2\xB2") ==
         "\x8A \x8C \x8F \xA1 \xA3 \x82");
  assert(ToCgrom("\xE2\x96\xB6\xE2\x97\x80\xE2\x99\xAA\xE2\x99\xA5") ==
         "\x10\x11\x90\x93");
  assert(ToCgrom("\xE2\x86\x90\xE2\x86\x91\xE2\x86\x92\xE2\x86\x93") ==
         "\xE1\xDE\xDF\xE0");
  // Curly double quotes are the CGROM's; single ones, dashes and the
  // ellipsis are ASCII.
  assert(ToCgrom("\xE2\x80\x9CHi\xE2\x80\x9D") == "\x98Hi\x99");
  assert(ToCgrom("Don\xE2\x80\x99t \xE2\x80\x93 wait\xE2\x80\xA6") ==
         "Don't - wait...");
}

void TestNoForm() {
  // No CGROM character and no ASCII form: '?'. Never a user-defined
  // character's code (0x00-0x0F).
  assert(ToCgrom("\xE6\x9D\xB1\xE4\xBA\xAC \xF0\x9F\x93\x9F") ==
         "?"
         "? ?");
  assert(ToCgrom("a\tb\x01") == "a?b?");
  assert(ToCgrom("\xFFok") == "?ok");
}

void TestRows() {
  // FitRow: mapped, then fitted.
  assert(FitRow("caf\xC3\xA9 [1]") ==
         "caf\xA5 \xFA"
         "1\xFC"
         "            ");
  // The test rows fill no more than the row, and every character in them
  // has a CGROM code of its own (no '?').
  for (const std::string& row : CharsetTestRows()) {
    const std::string shown = ToCgrom(row);
    assert(shown.size() <= 20);
    assert(shown.find('?') == std::string::npos);
  }
}

}  // namespace

int main() {
  TestAscii();
  TestLatin();
  TestSymbols();
  TestNoForm();
  TestRows();
  return 0;
}
