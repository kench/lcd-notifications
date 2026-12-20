#ifndef LCDN_SRC_OBS_SHA256_H_
#define LCDN_SRC_OBS_SHA256_H_

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace lcdn::obs {

using Sha256Digest = std::array<uint8_t, 32>;

// SHA-256 (FIPS 180-4), for obs-websocket's authentication string. Not for
// anything secret beyond that: it isn't written to resist timing attacks.
Sha256Digest Sha256(std::span<const uint8_t> bytes);
Sha256Digest Sha256(std::string_view text);

}  // namespace lcdn::obs

#endif  // LCDN_SRC_OBS_SHA256_H_
