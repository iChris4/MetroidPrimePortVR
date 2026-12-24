// SPDX-License-Identifier: GPL-3.0-or-later
//
// The app's own recenter (the VR menu's RECENTER button): the same as the headset's, for a runtime
// that has none within reach. The application's reference space is made again with its origin under
// the head and its forward where the head faces, so the game's forward, its place and its screens
// all move together, and nothing after the space has to know.
//
// The horizon is not the player's to move: the new space is turned about the vertical only. Its
// height stays too; the eyes' height is the tracking origin's (OpenXRIntegration::base_position_),
// which is latched again after a recenter.
//
// No OpenXR types here: tests/port_vr_recenter.cpp checks it.

#pragma once

#include "vr/openxr_screen_math.h"

#include <algorithm>
#include <cmath>

namespace PortVr::Recenter {

using screen_math::Pose;
using screen_math::Quat;
using screen_math::Vec3;

// The new origin for `head`, in the space `head` is given in: under it at that space's height 0,
// facing where the head faces along the ground. A head looking straight up or down faces where its
// top or its chin points. False when the pose is unusable.
inline bool OriginUnderHead(Pose head, Pose& origin) noexcept {
    if (!screen_math::NormalizePose(head)) {
        return false;
    }
    Vec3 facing = screen_math::Rotate(head.orientation, {0.0f, 0.0f, -1.0f});
    constexpr float kLevelEnough = 0.17f; // cos 80 degrees
    if (std::hypot(facing[0], facing[2]) < kLevelEnough) {
        const Vec3 top = screen_math::Rotate(head.orientation, {0.0f, 1.0f, 0.0f});
        const float side = facing[1] > 0.0f ? -1.0f : 1.0f; // looking up, the top points back
        facing = {top[0] * side, 0.0f, top[2] * side};
    }
    const float half_yaw = 0.5f * std::atan2(-facing[0], -facing[2]);
    origin.position = {head.position[0], 0.0f, head.position[2]};
    origin.orientation = {0.0f, std::sin(half_yaw), 0.0f, std::cos(half_yaw)};
    return true;
}

// `child`, given in the space whose pose is `parent`, in the space `parent` is given in.
inline Pose Compose(const Pose& parent, const Pose& child) noexcept {
    const Quat& a = parent.orientation;
    const Quat& b = child.orientation;
    Pose out;
    out.orientation = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
                       a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                       a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
                       a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    const Vec3 moved = screen_math::Rotate(a, child.position);
    for (size_t i = 0; i < 3; ++i) {
        out.position[i] = parent.position[i] + moved[i];
    }
    screen_math::NormalizePose(out); // recenter after recenter stays a unit quaternion
    return out;
}

// The seconds between the click and the recenter, for the player to look ahead in: the button is
// not there. The number the button shows, 0 once the time is up.
inline constexpr double kDelaySeconds = 3.0;
inline int SecondsLeft(double at, double now) noexcept {
    return static_cast<int>(std::ceil(std::clamp(at - now, 0.0, kDelaySeconds)));
}

} // namespace PortVr::Recenter
