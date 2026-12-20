#ifndef LCDN_SRC_WINDOWS_DISPLAY_FINDER_H_
#define LCDN_SRC_WINDOWS_DISPLAY_FINDER_H_

#include <string>
#include <vector>

#include "display-worker.h"

namespace lcdn::windows {

// The COM ports ("COM5") of present USB serial devices whose hardware IDs can
// be a supported display (cfa635::IsCfa635HardwareId). Other serial ports are
// left alone: opening one can reset the device behind it.
std::vector<std::wstring> FindCandidatePorts();

// Opens the first candidate port that answers as a CFA635 or CFA835: for
// DisplayWorker.
OpenedDisplay OpenDisplay();

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_DISPLAY_FINDER_H_
