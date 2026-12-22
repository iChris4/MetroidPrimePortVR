// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the lock-on dodge's flick on the VR controllers (platform/include/vr/vr_dodge_flick.h):
// any direction, the swing back, the motions that are no flick, and the re-arm.
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_dodge_flick.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace PortVr::DodgeFlick;

constexpr float kPi = 3.14159265f;
constexpr double kStep = 1.0 / 72.0;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr dodge flick regression failed: %s\n", what);
    std::abort();
  }
}

bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

// A quaternion turning by `radians` about the unit axis (x, y, z).
std::array<float, 4> About(float x, float y, float z, float radians) {
  const float s = std::sin(radians / 2.0f);
  return {x * s, y * s, z * s, std::cos(radians / 2.0f)};
}

Sample Turning(float x, float y, float z, double now = 1.0) {
  Sample sample;
  sample.armed = sample.valid = true;
  sample.now = now;
  sample.angular_velocity = {x, y, z};
  return sample;
}

Sample Still(double now = 1.0) { return Turning(0.0f, 0.0f, 0.0f, now); }

Detector Ready() {
  Detector detector;
  Check(!detector.Update(Still()) && detector.Ready(), "a still hand is ready");
  return detector;
}

void Directions() {
  Check(Ready().Update(Turning(0.0f, 5.5f, 0.0f, 1.1)), "nose to the left");
  Check(Ready().Update(Turning(0.0f, -5.5f, 0.0f, 1.1)), "to the right");
  Check(Ready().Update(Turning(5.5f, 0.0f, 0.0f, 1.1)), "up");
  Check(Ready().Update(Turning(-5.5f, 0.0f, 0.0f, 1.1)), "down");
  Check(Ready().Update(Turning(3.8f, 3.8f, 0.0f, 1.1)), "and up to the left, by its whole speed");
  Check(!Ready().Update(Turning(0.0f, 4.5f, 0.0f, 1.1)), "a slower turn is no flick");
  Check(!Ready().Update(Turning(0.0f, 0.0f, 12.0f, 1.1)), "nor is a roll of the wrist");
}

void Facing() {
  // The same flick whichever way the player faces and the hand points.
  for (const auto& aim : {About(0, 1, 0, kPi), About(0, 1, 0, 1.0f), About(0, 1, 0, -0.9f)}) {
    Sample sample = Turning(0.0f, 7.0f, 0.0f);
    sample.aim = aim;
    Check(Near(TurnRate(sample), 7.0f), "a level turn");
  }
  // Pointing at the floor, the nose swings about the room's level axes, and the vertical is the roll.
  Sample sample = Turning(0.0f, 0.0f, 7.0f);
  sample.aim = About(1, 0, 0, -kPi / 2.0f);
  Check(Near(TurnRate(sample), 7.0f), "a hand pointing down swung to a side");
  sample.angular_velocity = {0.0f, 7.0f, 0.0f};
  Check(Near(TurnRate(sample), 0.0f), "and rolled");
}

// A whole flick: out in 0.12 s at up to `out`, a pause, and back in 0.25 s at up to `back`.
int Dodges(Detector& detector, double& now, float out, float back) {
  int count = 0;
  const auto swing = [&](double seconds, float peak) {
    for (double t = 0.0; t < seconds; t += kStep, now += kStep) {
      count += detector.Update(Turning(peak * std::sin(kPi * float(t / seconds)), 0.0f, 0.0f, now)) ? 1 : 0;
    }
  };
  swing(0.12, out);
  swing(0.08, 0.0f);
  swing(0.25, back);
  swing(0.3, 0.0f);
  return count;
}

void SwingBack() {
  Detector detector = Ready();
  double now = 1.1;
  Check(Dodges(detector, now, 9.0f, -7.5f) == 1, "a flick and its return are one dodge");
  Check(detector.Ready(), "ready again once the hand rests");
  Check(Dodges(detector, now, 9.0f, -7.5f) == 1, "then the next one");
  Check(Dodges(detector, now, -9.0f, 4.0f) == 1, "and one the other way");
}

void Rearm() {
  Detector detector = Ready();
  Check(detector.Update(Turning(0.0f, 8.0f, 0.0f, 1.1)), "a flick");
  Check(!detector.Update(Still(1.2)) && !detector.Ready(), "nothing counts while the hand swings back");
  Check(!detector.Update(Turning(0.0f, -4.0f, 0.0f, 1.7)) && !detector.Ready(), "nor until it settles");
  Check(!detector.Update(Still(1.8)) && detector.Ready(), "then it is ready");
  // Under way when the lock starts, or when tracking comes back.
  Sample sample = Turning(0.0f, 8.0f, 0.0f, 2.0);
  sample.armed = false;
  Check(!detector.Update(sample) && !detector.Ready(), "not locked on");
  Check(!detector.Update(Turning(0.0f, 8.0f, 0.0f, 2.01)), "a motion already under way does not count");
  detector = Ready();
  sample.armed = true;
  sample.valid = false;
  Check(!detector.Update(sample) && !detector.Ready(), "not tracked");
}

void Misses() {
  Detector detector = Ready();
  Check(!detector.Update(Turning(4.5f, 0.0f, 0.0f, 1.1)) && detector.Miss() == 0.0f, "a slow swing under way");
  Check(!detector.Update(Turning(3.0f, 0.0f, 0.0f, 1.12)) && detector.Miss() == 0.0f, "slowing");
  Check(!detector.Update(Still(1.14)) && Near(detector.Miss(), 4.5f), "reported once it ends");
  Check(!detector.Update(Still(1.16)) && detector.Miss() == 0.0f, "and only once");
  detector.Update(Turning(3.0f, 0.0f, 0.0f, 1.2));
  Check(!detector.Update(Still(1.22)) && detector.Miss() == 0.0f, "ordinary movement is not reported");
}

} // namespace

int main() {
  Directions();
  Facing();
  SwingBack();
  Rearm();
  Misses();
  std::puts("vr dodge flick tests passed");
  return 0;
}
