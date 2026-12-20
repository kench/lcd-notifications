#undef NDEBUG
#include "options.h"

#include <cassert>

int main() {
  using lcdn::ParseQuitAfterMs;
  assert(ParseQuitAfterMs(nullptr) == 0);
  assert(ParseQuitAfterMs("") == 0);
  assert(ParseQuitAfterMs("0") == 0);
  assert(ParseQuitAfterMs("2000") == 2000);
  assert(ParseQuitAfterMs("4294967295") == 4294967295U);
  assert(ParseQuitAfterMs("4294967296") == 0);  // Overflow.
  assert(ParseQuitAfterMs("-1") == 0);
  assert(ParseQuitAfterMs("12ms") == 0);
  assert(ParseQuitAfterMs(" 5") == 0);
  return 0;
}
