#include "cfa635/identify.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>

#include "cfa635/packet.h"
#include "cfa635/session.h"

namespace lcdn::cfa635 {

namespace {

constexpr std::string_view kVersionPrefix = "CFA635:";

std::string Upper(std::string_view text) {
  std::string upper(text);
  std::ranges::transform(upper, upper.begin(), [](unsigned char c) {
    return static_cast<char>(std::toupper(c));
  });
  return upper;
}

}  // namespace

bool IsCfa635HardwareId(std::string_view hardware_id) {
  const std::string id = Upper(hardware_id);
  return id.find("VID_223B&") != std::string::npos ||
         id.find("VID_0403&PID_FC0D") != std::string::npos;
}

std::optional<std::string> Identify(Session& session) {
  const CommandResult result = session.Send(GetVersion());
  if (result.status != CommandStatus::kOk) {
    return std::nullopt;
  }
  std::string version(result.response.data.begin(), result.response.data.end());
  if (!version.starts_with(kVersionPrefix)) {
    return std::nullopt;
  }
  return version;
}

}  // namespace lcdn::cfa635
