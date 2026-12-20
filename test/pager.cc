#undef NDEBUG
#include "pager.h"

#include <cassert>

#include "cfa635/packet.h"

using lcdn::Page;
using lcdn::Pager;
using lcdn::cfa635::Key;
using lcdn::cfa635::KeyEvent;

namespace {

KeyEvent Press(Key key) { return KeyEvent{.key = key, .pressed = true}; }
KeyEvent Release(Key key) { return KeyEvent{.key = key, .pressed = false}; }

void TestKeys() {
  Pager pager;
  assert(pager.page() == Page::kMedia);
  // Left and Right switch on a press; their releases are the pager's too.
  assert(pager.OnKey(Press(Key::kRight)));
  assert(pager.page() == Page::kObs);
  assert(pager.OnKey(Release(Key::kRight)));
  assert(pager.page() == Page::kObs);
  assert(pager.OnKey(Press(Key::kLeft)));
  assert(pager.page() == Page::kMedia);
  // Other keys are the page's.
  assert(!pager.OnKey(Press(Key::kEnter)));
  assert(!pager.OnKey(Press(Key::kUp)));
  assert(!pager.OnKey(Press(Key::kDown)));
  assert(!pager.OnKey(Press(Key::kExit)));
  assert(pager.page() == Page::kMedia);
}

void TestFollowsObs() {
  Pager pager;
  pager.FollowObs(false);
  assert(pager.page() == Page::kMedia);
  // A stream or recording starts: OBS.
  pager.FollowObs(true);
  assert(pager.page() == Page::kObs);
  // The user may still look at Now Playing meanwhile...
  pager.OnKey(Press(Key::kLeft));
  pager.FollowObs(true);
  assert(pager.page() == Page::kMedia);
  // ...and when it ends, Now Playing it is.
  pager.OnKey(Press(Key::kRight));
  pager.FollowObs(false);
  assert(pager.page() == Page::kMedia);
  // With nothing on, OBS stays shown if chosen.
  pager.OnKey(Press(Key::kRight));
  pager.FollowObs(false);
  assert(pager.page() == Page::kObs);
}

}  // namespace

int main() {
  TestKeys();
  TestFollowsObs();
  return 0;
}
