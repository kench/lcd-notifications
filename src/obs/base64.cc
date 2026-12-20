#include "obs/base64.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace lcdn::obs {

std::string Base64Encode(std::span<const uint8_t> bytes) {
  constexpr std::string_view kAlphabet =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((bytes.size() + 2) / 3 * 4);
  for (size_t i = 0; i < bytes.size(); i += 3) {
    const size_t left = bytes.size() - i;
    const uint32_t group = (uint32_t{bytes[i]} << 16U) |
                           (left > 1 ? uint32_t{bytes[i + 1]} << 8U : 0U) |
                           (left > 2 ? uint32_t{bytes[i + 2]} : 0U);
    out.push_back(kAlphabet[(group >> 18U) & 0x3FU]);
    out.push_back(kAlphabet[(group >> 12U) & 0x3FU]);
    out.push_back(left > 1 ? kAlphabet[(group >> 6U) & 0x3FU] : '=');
    out.push_back(left > 2 ? kAlphabet[group & 0x3FU] : '=');
  }
  return out;
}

}  // namespace lcdn::obs
