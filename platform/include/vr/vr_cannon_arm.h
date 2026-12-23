// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

// How much of the suit's forearm shows behind the tracked arm cannon. No game types here:
// tests/port_vr_cannon_arm.cpp checks it. The same code in both PrimedGun forks.
namespace PortVr {
inline constexpr float kCannonArmLength = 0.20f;   // metres behind the elbow point, at most
inline constexpr float kCannonArmShortest = 0.02f; // metres; keeps the fade a band
inline constexpr float kCannonArmFading = 0.45f;   // the part that dissolves, as on the other arm
// Of the dissolving part of either arm, from the hand's side: how far the black inside goes on, only a
// soft edge, because more reads as smoke round the arm; and how far past its end the forearm's inside
// still hides what is behind it, because the grooves between its plates are closed only there.
inline constexpr float kArmInsideFading = 0.15f;
inline constexpr float kArmInsidePast = 0.15f;

// World units behind the elbow point: opaque up to `solid`, gone at `end`.
struct CannonArmFade {
  float solid;
  float end;
};

// `modelled` is how far the forearm's own model reaches behind the elbow point, in world units: it
// has dissolved by its end, so that its open rear edge never shows. The longest length follows the
// cannon's size.
inline CannonArmFade CannonForearmFade(float modelled, float worldScale, float cannonScale) {
  const float longest = kCannonArmLength * worldScale * cannonScale;
  const float shortest = kCannonArmShortest * worldScale * cannonScale;
  const float end = std::isfinite(modelled) ? std::clamp(modelled, shortest, longest) : shortest;
  return {end * (1.f - kCannonArmFading), end};
}
} // namespace PortVr
