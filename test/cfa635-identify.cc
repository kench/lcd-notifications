#undef NDEBUG
#include <cassert>
#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "cfa635/identify.h"
#include "cfa635/session.h"
#include "cfa635/transport.h"
#include "fake-cfa635.h"

namespace {

using lcdn::cfa635::IsCfa635HardwareId;
using lcdn::testing::FakeCfa635;

constexpr lcdn::cfa635::SessionOptions kFast{
    .timeout = std::chrono::milliseconds(20), .attempts = 2};

void TestHardwareIds() {
  // The owner's CFA835, as Device Manager shows it.
  assert(IsCfa635HardwareId("USB\\VID_223B&PID_0005"));
  assert(IsCfa635HardwareId("USB\\VID_223B&PID_000B&REV_0100"));
  assert(IsCfa635HardwareId("usb\\vid_223b&pid_0002"));
  // Older hardware: FTDI's driver names the COM port's device like this.
  assert(IsCfa635HardwareId("FTDIBUS\\COMPORT&VID_0403&PID_FC0D"));
  assert(IsCfa635HardwareId("USB\\VID_0403&PID_FC0D&REV_0600"));
  // Another FTDI device, an Arduino, a Bluetooth serial port.
  assert(!IsCfa635HardwareId("USB\\VID_0403&PID_6001&REV_0600"));
  assert(!IsCfa635HardwareId("USB\\VID_2341&PID_0043"));
  assert(
      !IsCfa635HardwareId("BTHENUM\\{00001101-0000-1000-8000-00805F9B34FB}"));
  assert(!IsCfa635HardwareId(""));
}

void TestIdentify() {
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  lcdn::cfa635::Session session(*transport, nullptr, kFast);
  const std::optional<std::string> version = lcdn::cfa635::Identify(session);
  assert(version.has_value());
  assert(*version == "CFA635:h1.5,u2.6");
}

void TestCfa835IsIdentified() {
  FakeCfa635 display;
  display.set_version("CFA835:h2.0,f1.7");
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  lcdn::cfa635::Session session(*transport, nullptr, kFast);
  const std::optional<std::string> version = lcdn::cfa635::Identify(session);
  assert(version.has_value());
  assert(*version == "CFA835:h2.0,f1.7");
}

void TestOtherModelIsNotIdentified() {
  FakeCfa635 display;
  display.set_version("CFA633:h1.4,k1.8");
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  lcdn::cfa635::Session session(*transport, nullptr, kFast);
  assert(!lcdn::cfa635::Identify(session).has_value());
}

void TestSilentPortIsNotIdentified() {
  FakeCfa635 display;
  display.set_silent(true);
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  lcdn::cfa635::Session session(*transport, nullptr, kFast);
  assert(!lcdn::cfa635::Identify(session).has_value());
}

}  // namespace

int main() {
  TestHardwareIds();
  TestIdentify();
  TestCfa835IsIdentified();
  TestOtherModelIsNotIdentified();
  TestSilentPortIsNotIdentified();
  return 0;
}
