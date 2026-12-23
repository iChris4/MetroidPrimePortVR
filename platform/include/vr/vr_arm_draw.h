// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Kyoto/Graphics/CColor.hpp"
#include "Kyoto/Graphics/CCubeModel.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "vr/vr_cannon_arm.h"
#include "vr/vr_model_mirror.h"
#include <dolphin/gx.h>

// Draws one of Samus's arms in the headset, the forearm behind the cannon or the free arm: opaque,
// dissolving toward the elbow, and black inside, so that nobody looks through it. The same code in
// both PrimedGun forks.
namespace PortVr {
struct ArmInside {
  CColor dark;     // the inside's colour, with the alpha of the whole arm
  bool blended;    // `dark` is blended in: the arm is fading as a whole, or a visor needs it
  bool hidesPast;  // the inside still hides what is behind it where it has dissolved
};

// `plane` is a clip plane for GXSetClipPlane whose distance is 1 where the arm starts to dissolve
// and 0 at its end. `inside(flags)` draws the plain model; `outside(dissolving)` draws it as the
// visor shows it.
template <class Inside, class Outside>
void DrawArm(const f32 (&plane)[4], const ArmInside& how, Inside inside, Outside outside) {
  struct ResetClip {
    ~ResetClip() { GXSetClipPlane(GX_FALSE, nullptr); }
  } reset;
  // `from` moves the plane's zero ahead, `band` is the distance over which it rises to 1.
  const auto clip = [&](float from, float band, bool dissolve) {
    const f32 moved[4] = {plane[0] / band, plane[1] / band, plane[2] / band,
                          (plane[3] - from) / band};
    dissolve ? GXSetClipPlaneFade(moved) : GXSetClipPlane(GX_TRUE, moved);
  };
  {
    const ModelInsideScope scope;
    clip(1.f, 1.f, false);
    if (how.blended) {
      inside(CModelFlags::AlphaBlended(how.dark).DepthCompareUpdate(true, true));
    } else {
      CCubeModel::SetRenderModelBlack(true);
      inside(CModelFlags::Normal());
      CCubeModel::SetRenderModelBlack(false);
    }
    clip(1.f - kArmInsideFading, kArmInsideFading, true);
    inside(CModelFlags::AlphaBlended(how.dark).DepthCompareUpdate(true, false));
    // Past the black, depth alone: the edges of the plates, all of them outsides, stay hidden behind
    // the inner wall. So all of the inside comes before any of the outside.
    if (how.hidesPast) {
      clip(-kArmInsidePast, 1.f, false);
      inside(CModelFlags::AlphaBlended(CColor(0.f, 0.f, 0.f, 0.f)).DepthCompareUpdate(true, true));
    }
  }
  clip(1.f, 1.f, false);
  outside(false);
  clip(0.f, 1.f, true);
  outside(true);
}
} // namespace PortVr
