#include "pager.h"

#include "cfa635/packet.h"

namespace lcdn {

bool Pager::OnKey(const cfa635::KeyEvent& key) {
  if (key.key != cfa635::Key::kLeft && key.key != cfa635::Key::kRight) {
    return false;
  }
  if (key.pressed) {
    page_ = page_ == Page::kMedia ? Page::kObs : Page::kMedia;
  }
  return true;
}

void Pager::FollowObs(bool busy) {
  if (busy != obs_busy_) {
    page_ = busy ? Page::kObs : Page::kMedia;
    obs_busy_ = busy;
  }
}

}  // namespace lcdn
