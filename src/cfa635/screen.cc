#include "cfa635/screen.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "cfa635/packet.h"

namespace lcdn::cfa635 {

namespace {

// Changed stretches this close together are sent as one run.
constexpr size_t kMaxGap = 4;

constexpr auto kColumnCount = static_cast<size_t>(kColumns);

}  // namespace

Screen BlankScreen() {
  Screen screen;
  screen.fill(std::string(kColumnCount, ' '));
  return screen;
}

std::string FitRow(std::string_view text) {
  std::string row;
  row.reserve(kColumnCount);
  for (size_t i = 0; i < text.size() && row.size() < kColumnCount; ++i) {
    const auto byte = static_cast<unsigned char>(text[i]);
    if (byte >= 0x20 && byte < 0x7F) {
      row.push_back(static_cast<char>(byte));
    } else if (byte < 0x80 || (byte & 0xC0U) == 0xC0U) {
      // A control character, or the first byte of a UTF-8 sequence; the
      // sequence's other bytes (10xxxxxx) are skipped.
      row.push_back('?');
    }
  }
  row.resize(kColumnCount, ' ');
  return row;
}

std::vector<TextRun> Diff(const Screen& shown, const Screen& wanted) {
  std::vector<TextRun> runs;
  for (size_t row = 0; row < wanted.size(); ++row) {
    const std::string& from = shown[row];
    const std::string& to = wanted[row];
    size_t column = 0;
    while (column < to.size()) {
      if (column < from.size() && from[column] == to[column]) {
        ++column;
        continue;
      }
      // A changed stretch: extend it over gaps of up to kMaxGap unchanged
      // characters.
      const size_t start = column;
      size_t end = column + 1;
      size_t gap = 0;
      for (size_t i = end; i < to.size(); ++i) {
        if (i < from.size() && from[i] == to[i]) {
          if (++gap > kMaxGap) {
            break;
          }
        } else {
          gap = 0;
          end = i + 1;
        }
      }
      runs.push_back({.column = static_cast<int>(start),
                      .row = static_cast<int>(row),
                      .text = to.substr(start, end - start)});
      column = end;
    }
  }
  return runs;
}

}  // namespace lcdn::cfa635
