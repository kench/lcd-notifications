#ifndef LCDN_SRC_OBS_BASE64_H_
#define LCDN_SRC_OBS_BASE64_H_

#include <cstdint>
#include <span>
#include <string>

namespace lcdn::obs {

// Standard Base64 (RFC 4648, section 4) with '=' padding.
std::string Base64Encode(std::span<const uint8_t> bytes);

}  // namespace lcdn::obs

#endif  // LCDN_SRC_OBS_BASE64_H_
