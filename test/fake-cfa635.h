#ifndef LCDN_TEST_FAKE_CFA635_H_
#define LCDN_TEST_FAKE_CFA635_H_

// A pretend CFA635 for tests: it answers commands as the datasheet says,
// keeps the screen and the LEDs, and can be unplugged, made silent, or told
// to refuse a command. Thread-safe, so a DisplayWorker's thread can talk to
// it while the test looks.

#include <array>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "cfa635/packet.h"
#include "cfa635/transport.h"

namespace lcdn::testing {

class FakeCfa635 {
 public:
  FakeCfa635() { screen_.fill(std::string(cfa635::kColumns, '#')); }

  // A transport to this display; each one is a fresh connection.
  std::unique_ptr<cfa635::Transport> Connect();

  void set_version(std::string version) {
    const std::scoped_lock lock(mutex_);
    version_ = std::move(version);
  }
  void set_unplugged(bool unplugged) {
    {
      const std::scoped_lock lock(mutex_);
      unplugged_ = unplugged;
      if (unplugged) {
        output_.clear();
      }
    }
    cv_.notify_all();
  }
  void set_silent(bool silent) {
    const std::scoped_lock lock(mutex_);
    silent_ = silent;
  }
  // The display answers this command code with an error packet.
  void Refuse(uint8_t code) {
    const std::scoped_lock lock(mutex_);
    refused_.insert(code);
  }
  // Sends a key activity report (1-12, see cfa635::ParseKeyActivity).
  void SendKey(uint8_t code) {
    Queue(cfa635::Packet{.type = cfa635::kKeyActivityReport, .data = {code}});
  }
  // Puts any packet in the display's output, as if it sent it.
  void Queue(const cfa635::Packet& packet) {
    const std::vector<uint8_t> bytes = *cfa635::Encode(packet);
    {
      const std::scoped_lock lock(mutex_);
      output_.insert(output_.end(), bytes.begin(), bytes.end());
    }
    cv_.notify_all();
  }

  std::string row(int row) const {
    const std::scoped_lock lock(mutex_);
    return screen_[static_cast<size_t>(row)];
  }
  // A GPIO's last value, or -1 if it was never set.
  int gpio(int index) const {
    const std::scoped_lock lock(mutex_);
    const auto it = gpio_.find(index);
    return it == gpio_.end() ? -1 : it->second;
  }
  // How many commands with this code arrived (retries included).
  int count(uint8_t code) const {
    const std::scoped_lock lock(mutex_);
    const auto it = counts_.find(code);
    return it == counts_.end() ? 0 : it->second;
  }
  std::pair<uint8_t, uint8_t> key_masks() const {
    const std::scoped_lock lock(mutex_);
    return key_masks_;
  }

 private:
  class Connection;

  bool Write(std::span<const uint8_t> bytes);
  std::optional<size_t> Read(std::span<uint8_t> buffer,
                             std::chrono::milliseconds timeout);
  // With the lock held: what the display does with one command.
  void Handle(const cfa635::Packet& command);
  void Answer(uint8_t type, std::vector<uint8_t> data);

  mutable std::mutex mutex_;
  std::condition_variable cv_;
  cfa635::PacketParser input_;
  std::deque<uint8_t> output_;
  std::array<std::string, cfa635::kRows> screen_;
  std::map<int, int> gpio_;
  std::map<uint8_t, int> counts_;
  std::set<uint8_t> refused_;
  std::pair<uint8_t, uint8_t> key_masks_{0, 0};
  std::string version_ = "CFA635:h1.5,u2.6";
  bool unplugged_ = false;
  bool silent_ = false;
};

class FakeCfa635::Connection : public cfa635::Transport {
 public:
  explicit Connection(FakeCfa635& display) : display_(display) {}

  bool Write(std::span<const uint8_t> bytes) override {
    return display_.Write(bytes);
  }
  std::optional<size_t> Read(std::span<uint8_t> buffer,
                             std::chrono::milliseconds timeout) override {
    return display_.Read(buffer, timeout);
  }

 private:
  FakeCfa635& display_;
};

inline std::unique_ptr<cfa635::Transport> FakeCfa635::Connect() {
  return std::make_unique<Connection>(*this);
}

inline bool FakeCfa635::Write(std::span<const uint8_t> bytes) {
  {
    const std::scoped_lock lock(mutex_);
    if (unplugged_) {
      return false;
    }
    input_.Feed(bytes);
    while (std::optional<cfa635::Packet> command = input_.Next()) {
      Handle(*command);
    }
  }
  cv_.notify_all();
  return true;
}

inline std::optional<size_t> FakeCfa635::Read(
    std::span<uint8_t> buffer, std::chrono::milliseconds timeout) {
  std::unique_lock lock(mutex_);
  cv_.wait_for(lock, timeout,
               [this] { return unplugged_ || !output_.empty(); });
  if (unplugged_) {
    return std::nullopt;
  }
  size_t count = 0;
  while (count < buffer.size() && !output_.empty()) {
    buffer[count++] = output_.front();
    output_.pop_front();
  }
  return count;
}

inline void FakeCfa635::Answer(uint8_t type, std::vector<uint8_t> data) {
  const std::vector<uint8_t> bytes =
      *cfa635::Encode(cfa635::Packet{.type = type, .data = std::move(data)});
  output_.insert(output_.end(), bytes.begin(), bytes.end());
}

inline void FakeCfa635::Handle(const cfa635::Packet& command) {
  const uint8_t code = command.code();
  ++counts_[code];
  if (silent_) {
    return;
  }
  if (refused_.contains(code)) {
    Answer(static_cast<uint8_t>(0xC0U | code), {});
    return;
  }
  const std::vector<uint8_t>& data = command.data;
  std::vector<uint8_t> reply;
  switch (code) {
    case cfa635::kPing:
      reply = data;
      break;
    case cfa635::kGetVersion:
      reply.assign(version_.begin(), version_.end());
      break;
    case cfa635::kClearScreen:
      screen_.fill(std::string(cfa635::kColumns, ' '));
      break;
    case cfa635::kConfigureKeyReporting:
      assert(data.size() == 2);
      key_masks_ = {data[0], data[1]};
      break;
    case cfa635::kSendDataToLcd: {
      assert(data.size() >= 3 && data[1] < cfa635::kRows);
      std::string& row = screen_[data[1]];
      const size_t column = data[0];
      for (size_t i = 2; i < data.size() && column + i - 2 < row.size(); ++i) {
        row[column + i - 2] = static_cast<char>(data[i]);
      }
      break;
    }
    case cfa635::kSetGpio:
      assert(data.size() >= 2);
      gpio_[data[0]] = data[1];
      break;
    default:
      break;
  }
  Answer(cfa635::ResponseType(code), std::move(reply));
}

}  // namespace lcdn::testing

#endif  // LCDN_TEST_FAKE_CFA635_H_
