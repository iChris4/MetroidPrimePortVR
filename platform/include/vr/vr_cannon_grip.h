// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <array>
#include <algorithm>
namespace PortVr {
inline float CannonGripDistance(const std::array<float,3>& point,const std::array<float,3>& rear,
                                const std::array<float,3>& front) {
  float length=0.f,projection=0.f;
  for (int i=0;i<3;++i) { const float d=front[i]-rear[i]; length+=d*d; projection+=(point[i]-rear[i])*d; }
  const float t=length>1e-8f ? std::clamp(projection/length,0.f,1.f):0.f;
  float distance=0.f;
  for (int i=0;i<3;++i) { const float d=point[i]-rear[i]-t*(front[i]-rear[i]); distance+=d*d; }
  return std::sqrt(distance);
}
// Cosmetic grip only: no weapon aim, charge, recoil or gameplay state changes.
struct CannonGrip {
  bool attached=false, blocked=false;
  void Reset() { attached=blocked=false; }
  bool Update(bool usable,bool held,float distanceMetres) {
    if (!usable || !std::isfinite(distanceMetres)) { attached=false; blocked=held; return false; }
    if (!held) { attached=blocked=false; return false; }
    if (!blocked && distanceMetres<=.22f) attached=true;
    if (attached && distanceMetres>.45f) { attached=false; blocked=true; }
    return attached;
  }
};
}
