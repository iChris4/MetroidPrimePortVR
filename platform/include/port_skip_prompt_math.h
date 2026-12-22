#pragma once

// The cinematic skip prompt's rules (port_skip_prompt.cpp), with no game types so they can be tested
// on their own (tests/port_skip_prompt.cpp): when a press asks and when it skips, and how the scan
// box's bracket takes the size of its text. The resize is the Echoes port's (its
// port_game_ui_math.h), for this one box.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace PortSkipPromptMath {

// The question: a first press puts it up, a second one while it shows skips. Times are real
// (nanoseconds), so it goes away on its own whatever the game does.
struct Question {
  static constexpr uint64_t kShownNs = 3000000000ull;
  static constexpr uint64_t kFadeInNs = 150000000ull;
  static constexpr uint64_t kFadeOutNs = 500000000ull;

  uint64_t askedAt = 0;
  bool asked = false;

  bool Shown(uint64_t now) const { return asked && now - askedAt < kShownNs; }
  // True when this press skips; false when it asked.
  bool Press(uint64_t now) {
    if (Shown(now)) {
      asked = false;
      return true;
    }
    asked = true;
    askedAt = now;
    return false;
  }
  void Dismiss() { asked = false; }
  float Alpha(uint64_t now) const {
    if (!Shown(now)) {
      return 0.f;
    }
    const uint64_t age = now - askedAt;
    const float in = static_cast< float >(age) / static_cast< float >(kFadeInNs);
    const float out = static_cast< float >(kShownNs - age) / static_cast< float >(kFadeOutNs);
    return std::clamp(std::min(in, out), 0.f, 1.f);
  }
};

struct Point {
  float x = 0.f, z = 0.f;
};

// A cluster of vertices ends at the first gap of more than this between their distinct values.
// Inside the bracket's corners the points are about 0.5 apart at most, the next detail 0.52 or more.
constexpr float kClusterGap = 0.515f;

// How far a cluster reaches from values.front(), walking the sorted list.
inline float ClusterEnd(const std::vector< float >& values) {
  float end = values.front();
  for (const float v : values) {
    if (std::fabs(v - end) > kClusterGap) {
      break;
    }
    end = v;
  }
  return end;
}

// The bracket's parts, in its own coordinates (symmetric about x = 0): the corners and the top and
// bottom bands move whole, the notch round the button stays, the rest stretches between them.
struct Zones {
  float outer = 0.f;      // the largest |x|
  float cornerFrom = 0.f; // |x| from here out is a corner
  float notch = 0.f;      // |x| up to here is the button's notch
  float top = 0.f, topFrom = 0.f;
  float bottom = 0.f, bottomTo = 0.f;
  bool valid = false;
};

inline Zones ZonesOf(const std::vector< Point >& points, float notch) {
  Zones zn;
  if (points.empty()) {
    return zn;
  }
  std::vector< float > xs, zs;
  for (const Point& p : points) {
    xs.push_back(std::fabs(p.x));
    zs.push_back(p.z);
  }
  std::sort(xs.rbegin(), xs.rend());
  std::sort(zs.rbegin(), zs.rend());
  zn.outer = xs.front();
  zn.cornerFrom = ClusterEnd(xs);
  zn.notch = notch;
  zn.top = zs.front();
  zn.topFrom = ClusterEnd(zs);
  std::reverse(zs.begin(), zs.end());
  zn.bottom = zs.front();
  zn.bottomTo = ClusterEnd(zs);
  zn.valid = zn.cornerFrom > zn.notch && zn.topFrom > zn.bottomTo;
  return zn;
}

// The bracket's half width and height for a wanted size: no narrower or lower than its corners fit.
constexpr float kMargin = 0.2f;
inline float HalfWidth(const Zones& zn, float wanted) {
  return std::max(wanted, zn.outer - zn.cornerFrom + zn.notch + kMargin);
}
inline float Height(const Zones& zn, float wanted) {
  return std::max(wanted, (zn.top - zn.topFrom) + (zn.bottomTo - zn.bottom) + kMargin);
}

// Where a point goes when the bracket takes that half width and height; its bottom stays.
inline Point Reshape(const Point& p, const Zones& zn, float halfWidth, float height) {
  const float growX = halfWidth - zn.outer;
  const float growZ = height - (zn.top - zn.bottom);
  Point out = p;
  const float ax = std::fabs(p.x);
  if (ax >= zn.cornerFrom) {
    out.x = std::copysign(ax + growX, p.x);
  } else if (ax > zn.notch) {
    const float from = zn.cornerFrom - zn.notch;
    out.x = std::copysign(zn.notch + (ax - zn.notch) * ((from + growX) / from), p.x);
  }
  if (p.z >= zn.topFrom) {
    out.z = p.z + growZ;
  } else if (p.z > zn.bottomTo) {
    const float from = zn.topFrom - zn.bottomTo;
    out.z = zn.bottomTo + (p.z - zn.bottomTo) * ((from + growZ) / from);
  }
  return out;
}

} // namespace PortSkipPromptMath
