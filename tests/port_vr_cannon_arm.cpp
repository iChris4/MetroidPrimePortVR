// SPDX-License-Identifier: GPL-3.0-or-later
#include "vr/vr_cannon_arm.h"

#include <cstdio>
#include <cstdlib>
#include <limits>

static void Check(bool value, const char* what) {
  if (!value) {
    std::fprintf(stderr, "cannon forearm: %s\n", what);
    std::abort();
  }
}
static bool Near(float a, float b) { return std::abs(a - b) < 1.e-5f; }

int main() {
  using namespace PortVr;
  const auto longArm = CannonForearmFade(0.42f, 1.5f, 1.f);
  Check(Near(longArm.end, 0.30f), "a long forearm is shown for 20 cm");
  Check(Near(longArm.solid, 0.165f), "opaque for 55% of what is shown");
  const auto shortArm = CannonForearmFade(0.2448f, 1.5f, 1.f);
  Check(Near(shortArm.end, 0.2448f), "a short forearm has dissolved at its own end");
  Check(shortArm.solid > 0.f && shortArm.solid < shortArm.end, "the fade is a band");
  const auto small = CannonForearmFade(0.42f, 1.5f, 0.5f);
  Check(Near(small.end, longArm.end * 0.5f), "the length follows the cannon's size");
  const auto world = CannonForearmFade(0.84f, 3.f, 1.f);
  Check(Near(world.end, longArm.end * 2.f), "the length follows the world scale");
  for (const float odd : {0.f, -1.f, std::numeric_limits< float >::quiet_NaN(),
                          std::numeric_limits< float >::infinity()}) {
    const auto fade = CannonForearmFade(odd, 1.5f, 1.f);
    Check(fade.end > fade.solid && fade.solid > 0.f && fade.end <= 0.30001f,
          "a model without a forearm behind the elbow still gives a band");
  }
}
