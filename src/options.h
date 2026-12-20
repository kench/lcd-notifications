#ifndef LCDN_SRC_OPTIONS_H_
#define LCDN_SRC_OPTIONS_H_

#include <cstdint>

namespace lcdn {

// Name of the environment variable that makes the app quit after this many
// milliseconds. Used by tests and CI so the app exits on its own.
inline constexpr char kQuitAfterMsEnv[] = "LCDN_QUIT_AFTER_MS";

// Parses a time limit in milliseconds. Returns 0 (no limit) unless `value` is
// a non-empty string of decimal digits that fits in 32 bits.
std::uint32_t ParseQuitAfterMs(const char* value);

}  // namespace lcdn

#endif  // LCDN_SRC_OPTIONS_H_
