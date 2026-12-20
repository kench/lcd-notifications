#undef NDEBUG
#include <cassert>

#include "cfa635/ascii.h"

using lcdn::cfa635::FoldToAscii;

namespace {

void TestAsciiUnchanged() {
  assert(FoldToAscii("") == "");
  assert(FoldToAscii("Hello, World! ~ 123") == "Hello, World! ~ 123");
}

void TestAccentsDropped() {
  assert(FoldToAscii("Beyonc\xC3\xA9") == "Beyonce");
  assert(FoldToAscii("Sigur R\xC3\xB3s") == "Sigur Ros");
  assert(FoldToAscii("Mot\xC3\xB6rhead") == "Motorhead");
  assert(FoldToAscii("\xC3\x80\xC3\x85\xC3\xA7\xC3\xB1\xC3\xBF") == "AAcny");
  // Two letters for one.
  assert(FoldToAscii("Stra\xC3\x9F"
                     "e") == "Strasse");
  assert(FoldToAscii("\xC3\x86ther \xC3\xBE") == "AEther th");
  // Latin Extended-A: Polish, Czech, Turkish, and the two-letter ones.
  assert(FoldToAscii("\xC5\x81\xC3\xB3"
                     "d\xC5\xBA") == "Lodz");
  assert(FoldToAscii("Dvo\xC5\x99\xC3\xA1k") == "Dvorak");
  assert(FoldToAscii("\xC4\xB0stanbul \xC4\x9F") == "Istanbul g");
  assert(FoldToAscii("\xC4\xB2\xC4\xB3 \xC5\x92\xC5\x93 \xC5\xBF") ==
         "IJij OEoe s");
  // A letter and a combining accent: the letter stands.
  assert(FoldToAscii("Beyonce\xCC\x81") == "Beyonce");
}

void TestPunctuation() {
  assert(FoldToAscii("Don\xE2\x80\x99t") == "Don't");
  assert(FoldToAscii("\xE2\x80\x9CHi\xE2\x80\x9D \xC2\xABok\xC2\xBB") ==
         "\"Hi\" \"ok\"");
  assert(FoldToAscii("A \xE2\x80\x93 B \xE2\x80\x94 C") == "A - B - C");
  assert(FoldToAscii("Wait\xE2\x80\xA6") == "Wait...");
  assert(FoldToAscii("a\xC2\xA0"
                     "b \xC2\xB7 \xE2\x80\xA2 2\xC3\x97"
                     "3") == "a b . * 2x3");
}

void TestNoAsciiForm() {
  // Control characters and DEL.
  assert(FoldToAscii("a\tb\x7F") == "a?b?");
  // Another script (3 bytes each), an emoji (4 bytes), an arrow.
  assert(FoldToAscii("\xE6\x9D\xB1\xE4\xBA\xAC!") ==
         "?"
         "?!");
  assert(FoldToAscii("\xF0\x9F\x93\x9F x") == "? x");
  assert(FoldToAscii("\xE2\x86\x92") == "?");
  // Malformed UTF-8: a stray continuation byte, a cut-off sequence, an
  // impossible lead byte. One '?' for each, and the text resumes.
  assert(FoldToAscii("a\x80"
                     "b") == "a?b");
  assert(FoldToAscii("a\xC3") == "a?");
  assert(FoldToAscii("\xE2\x80z") == "?z");
  assert(FoldToAscii("\xFFok") == "?ok");
}

}  // namespace

int main() {
  TestAsciiUnchanged();
  TestAccentsDropped();
  TestPunctuation();
  TestNoAsciiForm();
  return 0;
}
