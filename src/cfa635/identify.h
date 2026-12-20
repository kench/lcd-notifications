#ifndef LCDN_SRC_CFA635_IDENTIFY_H_
#define LCDN_SRC_CFA635_IDENTIFY_H_

#include <optional>
#include <string>
#include <string_view>

#include "cfa635/session.h"

namespace lcdn::cfa635 {

// Whether a USB serial port's hardware ID (as Windows reports it, for example
// "USB\VID_223B&PID_000B&REV_0100") can be a CFA635: Crystalfontz's own
// vendor ID (newer hardware, with an STM32), or the FTDI ID older hardware
// (an FT232R) used. Case-insensitive. The port must still answer
// Identify() before it's used, so nothing is sent to other serial devices.
bool IsCfa635HardwareId(std::string_view hardware_id);

// Asks the display for its version ("CFA635:h1.5,u2.6"). Nullopt if it
// doesn't answer or isn't a CFA635.
std::optional<std::string> Identify(Session& session);

}  // namespace lcdn::cfa635

#endif  // LCDN_SRC_CFA635_IDENTIFY_H_
