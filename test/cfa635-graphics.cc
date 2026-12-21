#undef NDEBUG
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "cfa635/graphics.h"
#include "cfa635/packet.h"
#include "cfa635/session.h"
#include "cfa635/transport.h"
#include "fake-cfa635.h"
#include "graphics-test.h"

namespace {

using lcdn::cfa635::CommandResult;
using lcdn::cfa635::CommandStatus;
using lcdn::cfa635::Image;
using lcdn::cfa635::kInk;
using lcdn::cfa635::kPaper;
using lcdn::cfa635::Session;
using lcdn::testing::FakeCfa635;

constexpr lcdn::cfa635::SessionOptions kFast{
    .timeout = std::chrono::milliseconds(20), .attempts = 3};

Image Solid(int x, int y, int width, int height, uint8_t shade) {
  return {.x = x,
          .y = y,
          .width = width,
          .height = height,
          .pixels = std::vector<uint8_t>(
              static_cast<size_t>(width) * static_cast<size_t>(height), shade)};
}

void TestImageFromBits() {
  // 9 wide, so each row is two bytes; the last 7 bits of each are unused.
  const std::array<uint8_t, 4> bits = {0b10000000, 0b10000000, 0b01000000,
                                       0b00000000};
  const std::optional<Image> image =
      lcdn::cfa635::ImageFromBits(1, 2, 9, 2, bits);
  assert(image);
  assert(image->x == 1 && image->y == 2);
  assert(image->width == 9 && image->height == 2);
  const std::vector<uint8_t> expected = {
      kInk,   kPaper, kPaper, kPaper, kPaper, kPaper, kPaper, kPaper, kInk,
      kPaper, kInk,   kPaper, kPaper, kPaper, kPaper, kPaper, kPaper, kPaper};
  assert(image->pixels == expected);
  assert(lcdn::cfa635::IsValid(*image));

  // The wrong number of bytes, or off the screen.
  assert(!lcdn::cfa635::ImageFromBits(0, 0, 9, 3, bits));
  assert(!lcdn::cfa635::ImageFromBits(240, 0, 9, 2, bits));
  assert(!lcdn::cfa635::ImageFromBits(0, 67, 9, 2, bits));
  assert(!lcdn::cfa635::ImageFromBits(-1, 0, 9, 2, bits));
  assert(!lcdn::cfa635::ImageFromBits(0, 0, 0, 2, {}));
}

void TestIsValid() {
  assert(lcdn::cfa635::IsValid(Solid(0, 0, 244, 68, kInk)));
  assert(lcdn::cfa635::IsValid(Solid(243, 67, 1, 1, kPaper)));
  assert(!lcdn::cfa635::IsValid(Solid(0, 0, 245, 1, kInk)));
  assert(!lcdn::cfa635::IsValid(Solid(0, 60, 4, 9, kInk)));
  // Grey isn't drawn: it could make a packet.
  assert(!lcdn::cfa635::IsValid(Solid(0, 0, 4, 4, 0x80)));
  Image short_one = Solid(0, 0, 4, 4, kInk);
  short_one.pixels.pop_back();
  assert(!lcdn::cfa635::IsValid(short_one));
}

void TestHasGraphics() {
  assert(lcdn::cfa635::HasGraphics("CFA835:h2.0,f1.7"));
  assert(!lcdn::cfa635::HasGraphics("CFA635:h1.5,u2.6"));
  assert(!lcdn::cfa635::HasGraphics(""));
}

void TestSendImagePacket() {
  const std::optional<lcdn::cfa635::Packet> packet =
      lcdn::cfa635::SendImage(Solid(4, 8, 240, 60, kInk));
  assert(packet);
  assert(packet->type == lcdn::cfa635::kDisplayGraphics);
  assert((packet->data == std::vector<uint8_t>{2, 0, 4, 8, 240, 60}));
  assert(!lcdn::cfa635::SendImage(Solid(4, 8, 241, 60, kInk)));
}

// Every run of kPaper and kInk bytes, wherever a parser starts reading it,
// gives no packet: so pixels can never be taken for a command.
void TestStreamsNeverParseAsPackets() {
  constexpr unsigned kLength = 12;
  for (unsigned pattern = 0; pattern < (1U << kLength); ++pattern) {
    std::vector<uint8_t> bytes;
    bytes.reserve(kLength);
    for (unsigned i = 0; i < kLength; ++i) {
      bytes.push_back(((pattern >> i) & 1U) != 0U ? kInk : kPaper);
    }
    assert(lcdn::cfa635::IsStreamSafe(bytes));
    lcdn::cfa635::PacketParser parser;
    parser.Feed(bytes);
    assert(!parser.Next());
  }
  // A long, irregular run (a multiplicative hash's bits), as a frame is.
  std::vector<uint8_t> long_run;
  long_run.reserve(20000);
  for (unsigned i = 0; i < 20000; ++i) {
    long_run.push_back((((i * 2654435761U) >> 13U) & 1U) != 0U ? kInk : kPaper);
  }
  lcdn::cfa635::PacketParser parser;
  parser.Feed(long_run);
  assert(!parser.Next());

  assert(!lcdn::cfa635::IsStreamSafe(std::vector<uint8_t>{kInk, 0x01}));
}

void TestSendWithStreamToACfa835() {
  FakeCfa635 display;
  display.set_version("CFA835:h2.0,f1.7");
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  Image image = Solid(10, 20, 30, 4, kPaper);
  image.pixels[5] = kInk;
  const CommandResult result =
      session.SendWithStream(*lcdn::cfa635::SendImage(image), image.pixels);
  assert(result.status == CommandStatus::kOk);
  assert(display.images().size() == 1);
  assert(display.images()[0] == image);

  // The session still works afterwards.
  assert(session.Send(*lcdn::cfa635::Ping({})).status == CommandStatus::kOk);

  // A stream that isn't safe isn't sent at all.
  const std::vector<uint8_t> grey(120, 0x80);
  assert(session.SendWithStream(*lcdn::cfa635::SendImage(image), grey).status ==
         CommandStatus::kRejected);
  assert(display.count(lcdn::cfa635::kDisplayGraphics) == 1);
}

void TestSendWithStreamToACfa635() {
  // It refuses command 40, then reads the pixels as packets: there are none.
  FakeCfa635 display;
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  const Image image = Solid(0, 0, 244, 32, kInk);
  assert(session.SendWithStream(*lcdn::cfa635::SendImage(image), image.pixels)
             .status == CommandStatus::kRejected);
  assert(display.images().empty());
  assert(display.count(lcdn::cfa635::kStoreBootState) == 0);
  assert(display.count(lcdn::cfa635::kPing) == 0);
}

void TestSendWithStreamIsNotRetried() {
  FakeCfa635 display;
  display.set_version("CFA835:h2.0,f1.7");
  display.set_silent(true);
  const std::unique_ptr<lcdn::cfa635::Transport> transport = display.Connect();
  Session session(*transport, nullptr, kFast);
  const Image image = Solid(0, 0, 8, 8, kInk);
  assert(session.SendWithStream(*lcdn::cfa635::SendImage(image), image.pixels)
             .status == CommandStatus::kNoResponse);
  assert(display.count(lcdn::cfa635::kDisplayGraphics) == 1);

  display.set_unplugged(true);
  assert(session.SendWithStream(*lcdn::cfa635::SendImage(image), image.pixels)
             .status == CommandStatus::kDisconnected);
}

void TestGraphicsTestScreen() {
  const std::vector<Image> images = lcdn::GraphicsTestImages();
  assert(images.size() == 2);
  // On the text grid: rows 0-1, then row 2.
  assert(images[0].x == 2 && images[0].y == 2 && images[0].height == 32);
  assert(images[1].x == 2 && images[1].y == 34 && images[1].height == 16);
  for (const Image& image : images) {
    assert(lcdn::cfa635::IsValid(image));
    assert(image.width == 240);
    // Something is drawn.
    assert(std::ranges::count(image.pixels, kInk) > 100);
  }
  const auto before = lcdn::GraphicsTestRows(std::chrono::milliseconds(0));
  assert(before[0].empty() && before[2].empty());
  assert(before[3] == "\u25B6 Spotify  1:23/3:45");
  const auto after = lcdn::GraphicsTestRows(lcdn::kGraphicsTestOverwriteAt);
  assert(after[0] == "TEXT");
  assert(after[2] == "               ROW 2");
  assert(lcdn::GraphicsTestUnsupportedRows()[1] == "needs a CFA835:");
}

}  // namespace

int main() {
  TestImageFromBits();
  TestIsValid();
  TestHasGraphics();
  TestSendImagePacket();
  TestStreamsNeverParseAsPackets();
  TestSendWithStreamToACfa835();
  TestSendWithStreamToACfa635();
  TestSendWithStreamIsNotRetried();
  TestGraphicsTestScreen();
  return 0;
}
