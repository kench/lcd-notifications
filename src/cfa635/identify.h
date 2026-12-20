#ifndef LCDN_SRC_CFA635_IDENTIFY_H_
#define LCDN_SRC_CFA635_IDENTIFY_H_

#include <optional>
#include <string>
#include <string_view>

#include "cfa635/session.h"

namespace lcdn::cfa635 {

// Whether a USB serial port's hardware ID (as Windows reports it, for example
// "USB\VID_223B&PID_0005&REV_0200", a CFA835) can be a supported display:
// Crystalfontz's own vendor ID (CFA835s and newer CFA635s, with an STM32), or
// the FTDI ID older CFA635s (an FT232R) used. Case-insensitive. The port must
// still answer Identify() before it's used; other serial devices are never
// opened.
bool IsCfa635HardwareId(std::string_view hardware_id);

// Asks the display for its version: "CFA635:h1.5,u2.6" or "CFA835:h2.0,f1.7".
// The CFA835 speaks the CFA635's protocol for everything this app uses (see
// AGENTS.md). Nullopt if it doesn't answer or is another model.
std::optional<std::string> Identify(Session& session);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_IDENTIFY_H_
