#undef NDEBUG
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "obs/base64.h"
#include "obs/sha256.h"

namespace {

std::string Hex(const lcdn::obs::Sha256Digest& digest) {
  std::string hex;
  for (const uint8_t byte : digest) {
    std::array<char, 3> pair{};
    std::snprintf(pair.data(), pair.size(), "%02x", unsigned{byte});
    hex += pair.data();
  }
  return hex;
}

std::string Base64(std::string_view text) {
  const std::vector<uint8_t> bytes(text.begin(), text.end());
  return lcdn::obs::Base64Encode(bytes);
}

void TestSha256() {
  // FIPS 180-4 examples, and lengths either side of a padding block.
  assert(Hex(lcdn::obs::Sha256("")) ==
         "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  assert(Hex(lcdn::obs::Sha256("abc")) ==
         "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  assert(Hex(lcdn::obs::Sha256(
             "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
         "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  assert(Hex(lcdn::obs::Sha256(std::string(55, 'a'))) ==
         "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
  assert(Hex(lcdn::obs::Sha256(std::string(56, 'a'))) ==
         "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
  assert(Hex(lcdn::obs::Sha256(std::string(64, 'a'))) ==
         "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
  assert(Hex(lcdn::obs::Sha256(std::string(1'000'000, 'a'))) ==
         "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

void TestBase64() {
  // RFC 4648, section 10.
  assert(Base64("").empty());
  assert(Base64("f") == "Zg==");
  assert(Base64("fo") == "Zm8=");
  assert(Base64("foo") == "Zm9v");
  assert(Base64("foob") == "Zm9vYg==");
  assert(Base64("fooba") == "Zm9vYmE=");
  assert(Base64("foobar") == "Zm9vYmFy");
  const std::vector<uint8_t> high = {0xFB, 0xFF, 0xBF};
  assert(lcdn::obs::Base64Encode(high) == "+/+/");
}

}  // namespace

int main() {
  TestSha256();
  TestBase64();
  return 0;
}
