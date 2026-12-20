#include "options.h"

#include <cstdint>
#include <limits>

namespace lcdn {

std::uint32_t ParseQuitAfterMs(const char* value) {
  if (value == nullptr || *value == '\0') {
    return 0;
  }
  constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
  std::uint32_t result = 0;
  for (const char* c = value; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') {
      return 0;
    }
    const auto digit = static_cast<std::uint32_t>(*c - '0');
    if (result > (kMax - digit) / 10) {
      return 0;  // Overflow.
    }
    result = result * 10 + digit;
  }
  return result;
}

}  // namespace lcdn
