#ifndef LCDN_TEST_FONT_FILE_H_
#define LCDN_TEST_FONT_FILE_H_

#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

// resources/fonts/noto-cjk.bin, which the app embeds as a resource; empty if
// it can't be read. LCDN_SOURCE_DIR is set by CMakeLists.txt.
inline std::vector<uint8_t> ReadFontFile() {
  std::ifstream in(LCDN_SOURCE_DIR "/resources/fonts/noto-cjk.bin",
                   std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

#endif  // LCDN_TEST_FONT_FILE_H_
