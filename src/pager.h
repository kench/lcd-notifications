#ifndef LCDN_SRC_PAGER_H_
#define LCDN_SRC_PAGER_H_

#include <cstdint>

#include "cfa635/packet.h"

namespace lcdn {

enum class Page : uint8_t { kMedia, kObs };

// Which page the display shows: Now Playing or OBS. Left and Right switch
// between them; the OBS page comes up by itself when a stream or recording
// starts, and Now Playing comes back when both have ended.
class Pager {
 public:
  // True if the key switched pages (it's then the pager's alone).
  bool OnKey(const cfa635::KeyEvent& key);

  // OBS's state: whether a stream or recording is on.
  void FollowObs(bool busy);

  Page page() const { return page_; }

 private:
  Page page_ = Page::kMedia;
  bool obs_busy_ = false;
};

}  // namespace lcdn

#endif  // LCDN_SRC_PAGER_H_
