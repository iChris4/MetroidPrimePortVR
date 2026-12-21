// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the Morph Ball jump on the VR controllers (platform/include/vr/vr_ball_jump.h): the
// menu's modes, the settings value, and the flick detector's pitch, rise, re-arm and reset.
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_ball_jump.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace PortVr::BallJump;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr ball jump regression failed: %s\n", what);
    std::abort();
  }
}

bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

// A quaternion turning by `radians` about the unit axis (x, y, z).
std::array<float, 4> About(float x, float y, float z, float radians) {
  const float s = std::sin(radians / 2.0f);
  return {x * s, y * s, z * s, std::cos(radians / 2.0f)};
}

Sample Still() {
  Sample sample;
  sample.armed = true;
  sample.valid = true;
  return sample;
}

void Modes() {
  Check(UsesFlick(Mode::Flick) && UsesFlick(Mode::Both) && !UsesFlick(Mode::Button) && !UsesFlick(Mode::None),
        "flick modes");
  Check(UsesButton(Mode::Button) && UsesButton(Mode::Both) && !UsesButton(Mode::Flick) && !UsesButton(Mode::None),
        "button modes");
  Check(Next(Mode::None) == Mode::Flick && Next(Mode::Flick) == Mode::Button && Next(Mode::Button) == Mode::Both &&
            Next(Mode::Both) == Mode::None,
        "the menu cycles in the listed order");
  Check(std::string(MenuText(Mode::Button)) == "JUMP BUTTON" && std::string(MenuText(Mode::Flick)) == "FLICK",
        "menu text");
  for (Mode mode : {Mode::None, Mode::Flick, Mode::Button, Mode::Both}) {
    Mode parsed = Next(mode);
    Check(Parse(SettingName(mode), parsed) && parsed == mode, "settings value round trip");
  }
  Mode parsed = Mode::Both;
  Check(Parse(" Flick ", parsed) && parsed == Mode::Flick, "case and spaces");
  Check(!Parse("sideways", parsed) && parsed == Mode::Flick, "an unknown value leaves it");
}

void Pitch() {
  // Level, pointing down -Z: a turn about +X lifts the nose.
  Check(Near(PitchUpRate({0, 0, 0, 1}, {5, 0, 0}), 5.0f), "level controller, nose up");
  Check(Near(PitchUpRate({0, 0, 0, 1}, {0, 5, 0}), 0.0f), "a yaw is not a flick");
  Check(Near(PitchUpRate({0, 0, 0, 1}, {-5, 0, 0}), -5.0f), "nose down is negative");
  // Turned 90 degrees to the left about +Y, it points down -X and its right axis is -Z: the nose
  // rises about -Z.
  const auto left = About(0, 1, 0, 1.5707963f);
  Check(Near(PitchUpRate(left, {0, 0, -4}), 4.0f), "a controller facing left pitches about its own axis");
  Check(Near(PitchUpRate(left, {4, 0, 0}), 0.0f), "the world's X is its roll then");
}

void Flicks() {
  FlickDetector detector;
  Sample sample = Still();
  Check(!detector.Update(sample) && detector.Ready(), "a still hand arms it");
  sample.angular_velocity = {kPitchRate - 0.5f, 0, 0};
  Check(!detector.Update(sample), "a slow pitch does nothing");
  sample.angular_velocity = {kPitchRate + 1.0f, 0, 0};
  Check(detector.Update(sample) && !detector.Ready(), "a fast pitch flicks");
  Check(!detector.Update(sample), "the same flick fires once");
  sample.angular_velocity = {kRearmPitchRate + 0.5f, 0, 0};
  detector.Update(sample);
  sample.angular_velocity = {kPitchRate + 1.0f, 0, 0};
  Check(!detector.Update(sample), "not re-armed above the re-arm rate");
  sample.angular_velocity = {0, 0, 0};
  detector.Update(sample);
  sample.angular_velocity = {kPitchRate + 1.0f, 0, 0};
  Check(detector.Update(sample), "re-armed once the hand settles");

  // A jerk straight up counts as well; down does not.
  FlickDetector rise;
  sample = Still();
  rise.Update(sample);
  sample.linear_velocity = {0, -kRiseSpeed - 1.0f, 0};
  Check(!rise.Update(sample), "down is not a flick");
  sample.linear_velocity = {0, 0, 0};
  rise.Update(sample);
  sample.linear_velocity = {0.5f, kRiseSpeed + 0.2f, 0};
  Check(rise.Update(sample), "a jerk up flicks");

  // Morphing with the hand already moving: it has to settle before a flick counts.
  FlickDetector morph;
  sample = Still();
  sample.armed = false;
  morph.Update(sample);
  sample.armed = true;
  sample.angular_velocity = {kPitchRate + 2.0f, 0, 0};
  Check(!morph.Update(sample) && !morph.Ready(), "a motion under way when the ball forms does not count");
  sample.angular_velocity = {0, 0, 0};
  morph.Update(sample);
  Check(morph.Ready(), "armed once settled");
  // Leaving the ball or losing tracking disarms it.
  sample.angular_velocity = {kPitchRate + 2.0f, 0, 0};
  Check(morph.Update(sample), "flick");
  sample = Still();
  morph.Update(sample);
  Check(morph.Ready(), "re-armed");
  sample.armed = false;
  morph.Update(sample);
  Check(!morph.Ready(), "unmorphing disarms it");
  sample = Still();
  sample.valid = false;
  morph.Update(sample);
  Check(!morph.Ready(), "untracked: not armed");
  morph.Reset();
  Check(!morph.Ready(), "reset");
}

} // namespace

int main() {
  Modes();
  Pitch();
  Flicks();
  std::printf("vr ball jump tests passed\n");
  return 0;
}
