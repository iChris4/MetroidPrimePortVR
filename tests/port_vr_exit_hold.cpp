// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the title menu's Exit Game on the Back button (platform/include/vr/vr_exit_hold.h).
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_exit_hold.h"

#include <cstdio>
#include <cstdlib>

namespace {

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr exit hold regression failed: %s\n", what);
    std::abort();
  }
}

} // namespace

int main() {
  using namespace PortVr::ExitHold;
  Tracker tracker;
  auto out = tracker.Update(false, true, 0.0);
  Check(!out.exit && out.back, "without the legend the button is Back");
  out = tracker.Update(true, true, 0.1);
  Check(!out.exit && out.back, "held from before the legend, it stays Back");
  out = tracker.Update(true, false, 0.2);
  Check(!out.exit && !out.back, "let go: nothing");

  out = tracker.Update(true, true, 1.0);
  Check(out.exit && !out.back, "a press fills the letters at once, and Back waits");
  out = tracker.Update(true, true, 2.4);
  Check(out.exit && !out.back, "and goes on for as long as it is held");
  out = tracker.Update(true, false, 2.5);
  Check(!out.exit && !out.back, "a hold that stops short does nothing");

  tracker.Update(true, true, 3.0);
  out = tracker.Update(true, false, 3.2);
  Check(!out.exit && out.back, "a tap is Back");
  out = tracker.Update(true, false, 3.2 + kPulseSeconds * 0.5);
  Check(out.back, "for long enough to be read");
  out = tracker.Update(true, false, 3.2 + kPulseSeconds * 1.5);
  Check(!out.exit && !out.back, "and no longer");

  tracker.Update(true, true, 4.0);
  out = tracker.Update(false, true, 4.1);
  Check(!out.exit && !out.back, "the legend gone under the press, it does nothing more");
  out = tracker.Update(false, false, 4.2);
  Check(!out.exit && !out.back, "nor when let go");
  out = tracker.Update(false, true, 4.3);
  Check(!out.exit && out.back, "and the next press is Back again");
  return 0;
}
