// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the button that turns a scan's text (platform/include/vr/vr_scan_text.h).
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_scan_text.h"

#include <cstdio>
#include <cstdlib>

namespace {

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr scan text regression failed: %s\n", what);
    std::abort();
  }
}

} // namespace

int main() {
  PortVr::ScanText::Tracker tracker;
  auto out = tracker.Update(false, true);
  Check(!out.confirm && !out.held_back, "without a text the button is its own");
  out = tracker.Update(true, true);
  Check(!out.confirm && !out.held_back, "held from before the text, it turns nothing");
  tracker.Update(true, false);
  out = tracker.Update(true, true);
  Check(out.confirm && out.held_back, "a press turns the page");
  out = tracker.Update(true, true);
  Check(out.confirm && out.held_back, "and stays pressed");
  out = tracker.Update(false, true);
  Check(!out.confirm && out.held_back, "the text gone, the held button does nothing");
  out = tracker.Update(false, false);
  Check(!out.confirm && !out.held_back, "let go");
  out = tracker.Update(false, true);
  Check(!out.confirm && !out.held_back, "and it is its own again");

  tracker.Update(true, false);
  tracker.Update(true, true);
  tracker.Reset();
  out = tracker.Update(false, true);
  Check(!out.held_back, "a reset forgets it");
  return 0;
}
