#pragma once
#include <cmath>
namespace PortBeamRecovery {
// Only observes the fully loaded, outward-wipe-finished setup phase.
struct Watch {
  float stalled = 0.f;
  float previous = 0.f;
  int animation = -1;
  bool Observe(bool eligible, int id, bool looping, float remaining, float dt) {
    if (!eligible || !std::isfinite(remaining) || !std::isfinite(dt) || dt <= 0.f) {
      if (!eligible) { stalled = 0.f; animation = -1; }
      return false;
    }
    if (id != animation || (!looping && remaining < previous - 0.0001f)) stalled = 0.f;
    else stalled += dt;
    animation = id; previous = remaining;
    if (stalled < 5.f) return false;
    stalled = 0.f;
    return true;
  }
};
}
