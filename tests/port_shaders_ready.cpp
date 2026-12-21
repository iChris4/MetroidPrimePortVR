// SPDX-License-Identifier: MIT
// PrimedGun: the game's "the startup compile is done" marker for the launchers
// (platform/include/port_shaders_ready.h): it fires once, when the startup queue drains after it
// was seen non-empty, never for a start without a startup compile, and never again for shaders
// met later in the game. Same file in both PrimedGun forks.

#include "port_shaders_ready.h"

#include <cstdio>
#include <cstdlib>

namespace {

using PortShadersReady::Tracker;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "shaders ready regression failed: %s\n", what);
    std::abort();
  }
}

void FiresOnceWhenTheQueueDrains() {
  Tracker tracker;
  Check(!tracker.Update(4837), "a full queue is not done");
  Check(!tracker.Update(1200), "a draining queue is not done");
  Check(tracker.Update(0), "the drained queue is done");
  Check(tracker.Done(), "done stays done");
  Check(!tracker.Update(0), "it fires only once");
}

void LaterShadersDoNotFireAgain() {
  Tracker tracker;
  tracker.Update(10);
  Check(tracker.Update(0), "the startup queue drained");
  // A shader met in game queues and drains again: the marker is already written.
  Check(!tracker.Update(1), "a later queue is ignored");
  Check(!tracker.Update(0), "and its drain too");
}

void NoStartupCompileNeverFires() {
  // MP_PIPELINE_LAZY: nothing is queued at the start, shaders build as they are met.
  Tracker tracker;
  for (int frame = 0; frame < 600; ++frame) {
    Check(!tracker.Update(0), "an empty queue from the start is not a finished compile");
  }
  Check(!tracker.Done(), "not done");
}

void QuitBeforeTheDrainNeverFires() {
  Tracker tracker;
  tracker.Update(4837);
  tracker.Update(2000);
  Check(!tracker.Done(), "a queue still building is not done");
}

} // namespace

int main() {
  FiresOnceWhenTheQueueDrains();
  LaterShadersDoNotFireAgain();
  NoStartupCompileNeverFires();
  QuitBeforeTheDrainNeverFires();
  std::puts("port_shaders_ready_tests: ok");
  return 0;
}
