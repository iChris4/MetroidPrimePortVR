// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cmath>
namespace PortVr {
// Pacing-thread state. Menu transitions may recenter X/Z, but must not silently
// replace a height explicitly chosen by the player. New reference spaces reset it.
struct HeightCalibration {
  bool valid=false, pending=false, sampled=false;
  float height=0.f, requested=0.f;
  void Reset() { valid=pending=sampled=false; }
  void Request() { pending=true; sampled=false; }
  void Request(float metres) { Request(); sampled=std::isfinite(metres); requested=metres; }
  bool Apply(std::array<float,3>& base) {
    if (!std::isfinite(base[1])) return false;
    const bool calibrated=pending;
    if (pending) { height=sampled?requested:base[1]; valid=true; pending=false; }
    if (valid) base[1]=height;
    return calibrated;
  }
};
}
