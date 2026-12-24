// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the app's own recenter (platform/include/vr/vr_recenter.h): the new origin under the
// head, and one origin given within another.
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_recenter.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {

using namespace PortVr::Recenter;

constexpr float kPi = 3.14159265f;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr recenter regression failed: %s\n", what);
    std::abort();
  }
}

bool Near(const Vec3& a, const Vec3& b) {
  return std::fabs(a[0] - b[0]) < 1e-4f && std::fabs(a[1] - b[1]) < 1e-4f && std::fabs(a[2] - b[2]) < 1e-4f;
}

Quat About(float x, float y, float z, float degrees) {
  const float half = degrees * kPi / 360.0f;
  return {x * std::sin(half), y * std::sin(half), z * std::sin(half), std::cos(half)};
}

Pose Turned(const Quat& a, const Quat& b, Vec3 position = {}) {
  Pose pose = Compose({{}, a}, {{}, b});
  pose.position = position;
  return pose;
}

// The head's pose in the space whose origin is `origin`.
Pose Within(const Pose& origin, const Pose& head) {
  const Quat back = PortVr::screen_math::Conjugate(origin.orientation);
  const Vec3 from{head.position[0] - origin.position[0], head.position[1] - origin.position[1],
                  head.position[2] - origin.position[2]};
  Pose pose = Compose({{}, back}, {{}, head.orientation});
  pose.position = PortVr::screen_math::Rotate(back, from);
  return pose;
}

Vec3 Facing(const Pose& pose) { return PortVr::screen_math::Rotate(pose.orientation, {0.0f, 0.0f, -1.0f}); }

void TestOrigin() {
  // Turned 90 degrees left, looking 30 degrees down with the head leaning over.
  Pose head = Turned(About(0, 1, 0, 90.0f), Turned(About(1, 0, 0, -30.0f), About(0, 0, 1, 15.0f)).orientation,
                     {0.5f, 1.6f, -0.2f});
  Pose origin;
  Check(OriginUnderHead(head, origin), "a tracked head has an origin");
  Check(Near(origin.position, {0.5f, 0.0f, -0.2f}), "under the head, at the space's own height");
  Check(Near(Facing(origin), {-1.0f, 0.0f, 0.0f}), "level, where the head faces");
  const Pose seen = Within(origin, head);
  Check(Near(seen.position, {0.0f, 1.6f, 0.0f}), "the head is over the new origin");
  const Vec3 facing = Facing(seen);
  Check(std::fabs(facing[0]) < 1e-4f && facing[2] < 0.0f, "and faces its forward");
  Check(std::fabs(facing[1] + 0.5f) < 1e-4f, "still looking 30 degrees down");

  // Straight down and straight up: the top of the head points ahead, or back.
  head = Turned(About(0, 1, 0, 90.0f), About(1, 0, 0, -90.0f));
  Check(OriginUnderHead(head, origin) && Near(Facing(origin), {-1.0f, 0.0f, 0.0f}), "looking at the feet");
  head = Turned(About(0, 1, 0, 90.0f), About(1, 0, 0, 90.0f));
  Check(OriginUnderHead(head, origin) && Near(Facing(origin), {-1.0f, 0.0f, 0.0f}), "looking at the ceiling");

  Pose bad;
  bad.position[0] = std::numeric_limits<float>::quiet_NaN();
  Check(!OriginUnderHead(bad, origin), "no origin from an unusable pose");
}

void TestCompose() {
  // Recentered twice: the second origin is given in the first one's space.
  const Pose first{{1.0f, 0.0f, 0.0f}, About(0, 1, 0, 90.0f)};
  const Pose second{{0.0f, 0.0f, -2.0f}, About(0, 1, 0, 45.0f)};
  const Pose both = Compose(first, second);
  Check(Near(both.position, {-1.0f, 0.0f, 0.0f}), "two metres ahead of the first");
  const float s = std::sin(135.0f * kPi / 180.0f);
  Check(Near(Facing(both), {-s, 0.0f, s}), "turned by both");

  // The same head, seen from the composed origin and from one inside the other.
  const Pose head{{0.3f, 1.5f, 0.7f}, About(0, 1, 0, 20.0f)};
  Check(Near(Within(both, head).position, Within(second, Within(first, head)).position), "one space or the two");
}

void TestDelay() {
  Check(SecondsLeft(13.0, 10.0) == 3 && SecondsLeft(13.0, 10.1) == 3, "three to begin with");
  Check(SecondsLeft(13.0, 11.0) == 2 && SecondsLeft(13.0, 12.9) == 1, "then down");
  Check(SecondsLeft(13.0, 13.0) == 0 && SecondsLeft(13.0, 20.0) == 0, "to none");
}

} // namespace

int main() {
  TestOrigin();
  TestCompose();
  TestDelay();
  return 0;
}
