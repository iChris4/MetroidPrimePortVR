// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
namespace PortVr::ArmIK {
struct Vec {
  double x = 0, y = 0, z = 0;
  Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
  Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
  Vec operator*(double f) const { return {x * f, y * f, z * f}; }
};
inline double Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double Length(Vec v) { return std::sqrt(Dot(v, v)); }
inline Vec Unit(Vec v, Vec fallback = {0, 1, 0}) {
  double l = Length(v);
  return l > 1e-9 ? v * (1 / l) : fallback;
}
inline Vec Cross(Vec a, Vec b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
// The legacy game arc skips angles below about 1.8 degrees. Tracked wrists
// need the full rotation, including small angles and an exact opposite vector.
struct RotationArc {
  double w = 1;
  Vec v;
  Vec Apply(Vec p) const { return p + Cross(v, p) * (2 * w) + Cross(v, Cross(v, p)) * 2; }
};
inline RotationArc ShortestArc(Vec from, Vec to) {
  if (Length(from) < 1e-9 || Length(to) < 1e-9)
    return {};
  from = Unit(from);
  to = Unit(to);
  const double w = 1 + std::clamp(Dot(from, to), -1., 1.);
  const Vec v = Cross(from, to);
  if (w < 1e-10 && Length(v) < 1e-8) {
    const Vec other = std::abs(from.x) < .8 ? Vec{1, 0, 0} : Vec{0, 1, 0};
    return {0, Unit(Cross(from, other))};
  }
  const double length = std::sqrt(w * w + Dot(v, v));
  return {w / length, v * (1 / length)};
}
// Native cutscene Samus supplies anatomy; only its layout is loaded, not a body
// mesh. Placement and collar following adapt PrimoidVR's VrPlaceBody and
// VrCollarFollow by Nishirasu (RCPrevidi), preserving the first-person arm mesh.
struct BodyReference {
  Vec eye, shoulder, collar;
  bool valid = false, hasCollar = false;
  Vec hips, elbow, wrist;
  bool hasHips = false, hasArm = false;
};
struct ShoulderPlacement {
  Vec shoulder, collar;
};
// Primoid VrPlaceBody: floor-anchored body placement and crouch, using its
// default 1.75 m character/player height and 0.15 model-metre body-back offset.
inline ShoulderPlacement PlaceShoulder(Vec head, Vec forward, const BodyReference& reference,
                                       double units, bool mirrored, double upTrim, double floorZ) {
  forward = Unit({forward.x, forward.y, 0});
  const Vec right{forward.y, -forward.x, 0};
  const double upm = units * (.935 * 1.75 / reference.eye.z);
  const double eyeHeight = (head.z - floorZ) / upm;
  const double drop = std::clamp(reference.eye.z - eyeHeight, 0., .6 * reference.eye.z);
  const double deep = std::clamp((drop / (.6 * reference.eye.z) - .05) / .95, 0., 1.);
  const double pitch =
      reference.hasHips ? 85 * 3.14159265358979323846 / 180. * std::pow(deep, 1.3) : 0;
  const double sn = std::sin(pitch), cs = std::cos(pitch);
  const auto crouch = [&](Vec v) { return Vec{v.x, v.y * cs + v.z * sn, -v.y * sn + v.z * cs}; };
  const Vec turnedEye = crouch(reference.eye - reference.hips);
  const double hipsBack = .7 * (reference.eye.z - reference.hips.z) * sn;
  const double hipsDrop =
      reference.hasHips
          ? std::clamp(reference.hips.z - (std::min(eyeHeight, reference.eye.z) - turnedEye.z), 0.,
                       .7 * reference.hips.z)
          : 0;
  const Vec pelvis = reference.hips + Vec{0, -hipsBack, -hipsDrop};
  const auto turn = [&](Vec v) {
    if (mirrored)
      v.x = -v.x;
    return right * v.x + forward * v.y + Vec{0, 0, v.z};
  };
  Vec origin = head - forward * (.15 * upm) - turn((pelvis + turnedEye) * upm);
  origin.z = floorZ;
  const auto place = [&](Vec bone) {
    return origin + turn((pelvis + crouch(bone - reference.hips)) * upm) +
           Vec{0, 0, upTrim * units};
  };
  return {place(reference.shoulder), place(reference.collar)};
}
inline Vec FollowCollar(Vec collar, Vec shoulder, Vec target) {
  const Vec from = shoulder - collar;
  const Vec to = from + (target - shoulder) * .25;
  if (Length(from) < 1e-6 || Length(to) < 1e-6)
    return shoulder;
  const Vec a = Unit(from), b = Unit(to);
  const double angle = std::acos(std::clamp(Dot(a, b), -1., 1.));
  Vec axis = Cross(a, b);
  if (angle < 1e-6 || Length(axis) < 1e-6)
    return shoulder;
  axis = Unit(axis);
  const double turn = std::min(angle, 20 * 3.14159265358979323846 / 180.);
  return collar + from * std::cos(turn) + Cross(axis, from) * std::sin(turn) +
         axis * (Dot(axis, from) * (1 - std::cos(turn)));
}
// Primoid's VrArmIk also aligns the elbow bend plane, not just joint vectors.
// This twist leaves the shoulder/elbow positions unchanged but orients the
// skinned upper arm correctly. Straight/degenerate bind arms have no twist cue.
inline double BendPlaneTwist(Vec upper, Vec turnedFore, Vec wantedFore) {
  if (Length(upper) < 1e-6 || Length(turnedFore) < 1e-6)
    return 0;
  const Vec axis = Unit(upper);
  const Vec from = turnedFore - axis * Dot(turnedFore, axis);
  const Vec to = wantedFore - axis * Dot(wantedFore, axis);
  if (Length(from) <= .05 * Length(turnedFore) || Length(to) < 1e-6)
    return 0;
  return std::atan2(Dot(axis, Cross(Unit(from), Unit(to))), Dot(Unit(from), Unit(to)));
}
// Shoulder offsets belong to the headset's horizontal facing, not the game
// camera's base heading (which omits physical head yaw).
inline Vec ShoulderAnchor(Vec head, Vec forward, double side, double units,
                          double shoulderUp = .035) {
  forward.z = 0;
  forward = Unit(forward);
  const Vec right{forward.y, -forward.x, 0};
  return head + (right * (side * .23) - forward * .06 + Vec{0, 0, shoulderUp}) * units;
}
// A head turn alone is a neck movement. Observe controller yaw and its orbit
// about the player in the game-camera tracking frame (metres, no head rotation).
// Consume only motion used to turn the torso, leaving a 15-degree hand dead zone.
struct HandTurnCue {
  double positionReference = 0, directionReference = 0;
  bool positionValid = false, directionValid = false;
  static double Wrap(double a) { return std::remainder(a, 2 * 3.14159265358979323846); }
  double Observe(Vec position, Vec direction, double headError) {
    // Wrist motions made while looking straight ahead are not permission for
    // a later head-only turn. Rebase when head and torso are aligned.
    if (std::abs(headError) < 5 * 3.14159265358979323846 / 180.)
      Reset();
    double best = 0;
    const auto cue = [&](double angle, double& reference, bool& valid) {
      if (!valid) {
        reference = angle;
        valid = true;
        return;
      }
      const double delta = Wrap(angle - reference);
      if (delta * headError > 0 && std::abs(delta) > std::abs(best))
        best = delta;
    };
    if (position.x * position.x + position.y * position.y > .15 * .15)
      cue(std::atan2(position.x, position.y), positionReference, positionValid);
    else
      positionValid = false;
    if (direction.x * direction.x + direction.y * direction.y > .1)
      cue(std::atan2(direction.x, direction.y), directionReference, directionValid);
    else
      directionValid = false;
    return best;
  }
  void Consume(double turn) {
    if (positionValid)
      positionReference = Wrap(positionReference + turn);
    if (directionValid)
      directionReference = Wrap(directionReference + turn);
  }
  void Reset() { positionValid = directionValid = false; }
};
// Primoid CPlayerGun::PortVrUpdateBody, vrikFollowHead path. Head direction
// is pitch-compensated with the head-up vector; torso turning has its original
// 20-degree trigger zone, 180 deg/s speed and two-degree completion tolerance.
// A menu can open and close without a single arm simulation update. Remember
// its transition generation as well as explicitly hidden Morph Ball frames.
struct ShoulderContinuity {
  bool pending = true;
  unsigned menuGeneration = 0;
  void NoteMenu(unsigned generation) {
    if (generation != menuGeneration) pending = true;
    menuGeneration = generation;
  }
  void Suspend() { pending = true; }
  bool Resume() { const bool result = pending; pending = false; return result; }
};
struct Heading {
  Vec forward{0, 1, 0};
  double offset = 0;
  bool turning = false, handGatedInitialized = false;
  Vec Update(Vec headForward, Vec headUp, Vec playerForward = {0, 1, 0}, bool tracked = true,
             double dt = 1. / 60., double handMotion = INFINITY) {
    constexpr double pi = 3.14159265358979323846;
    const auto wrap = [](double v) { return std::remainder(v, 2 * 3.14159265358979323846); };
    playerForward = Unit({playerForward.x, playerForward.y, 0});
    const double playerYaw = std::atan2(playerForward.x, playerForward.y);
    if (tracked) {
      const double sinPitch = std::clamp(headForward.z, -1., 1.);
      const double cosPitch = std::sqrt(std::max(0., 1 - sinPitch * sinPitch));
      const Vec yawDir{headForward.x * cosPitch - headUp.x * sinPitch,
                       headForward.y * cosPitch - headUp.y * sinPitch, 0};
      if (std::isfinite(yawDir.x) && std::isfinite(yawDir.y) && Length(yawDir) > 1e-6) {
        const double headRel = wrap(std::atan2(yawDir.x, yawDir.y) - playerYaw);
        // Establish the initial body facing once. Subsequent head-only turns
        // hold it; tracking loss must not reseed the torso from a new head look.
        if (std::isfinite(handMotion) && !handGatedInitialized) {
          offset = headRel;
          handGatedInitialized = true;
          turning = false;
        }
        const double rel = wrap(headRel - offset);
        double permitted = rel;
        if (std::isfinite(handMotion)) {
          const double budget = std::max(0., std::abs(handMotion) - 15 * pi / 180.);
          permitted =
              handMotion * rel > 0 ? std::copysign(std::min(std::abs(rel), budget), rel) : 0;
          if (std::abs(permitted) < 1e-8)
            turning = false;
        }
        if (std::abs(permitted) > 1e-8 && std::abs(rel) > 20 * pi / 180.)
          turning = true;
        if (turning) {
          const double step = pi * (std::isfinite(dt) ? std::max(dt, 0.) : 0.);
          offset = wrap(offset + std::clamp(permitted, -step, step));
          if (std::abs(rel) <= std::max(step, 2 * pi / 180.))
            turning = false;
        }
      }
    }
    const double yaw = playerYaw + offset;
    forward = {std::sin(yaw), std::cos(yaw), 0};
    return forward;
  }
};
// Primoid's fixed left-arm pole, mirrored for left-handed weapon play.
inline Vec ElbowPole(Vec forward, double side) {
  forward = Unit({forward.x, forward.y, 0});
  return Vec{forward.y, -forward.x, 0} * (side * .25) - forward * .35 + Vec{0, 0, -.25};
}
// With the upper arm hidden, the visible forearm points straight back to the
// shoulder instead of toward the invisible two-bone elbow. Preserve its length
// and the wrist position; the hand's rotation remains independently tracked.
inline Vec VisibleForearmElbow(Vec shoulder, Vec wrist, Vec previousDirection, double length) {
  return wrist - Unit(wrist - shoulder, Unit(previousDirection)) * length;
}
// Fit both segments to the tracked reach, retaining a small natural elbow bend.
// Ease shortening, but permit immediate extension when needed to keep the wrist
// on the controller. Limits prevent a folded pose from collapsing the arm.
inline double FlexibleScale(Vec shoulder, Vec wrist, double upper, double forearm,
                            double previous, double dt) {
  const double total = std::max(upper + forearm, 1e-5);
  const double reach = Length(wrist - shoulder) / total;
  const double wanted = std::clamp(reach / .95, .85, 1.15);
  const double blend = 1. - std::exp(-std::clamp(dt, 0., .1) / .12);
  const double eased = std::clamp(previous, .85, 1.15) +
                       (wanted - std::clamp(previous, .85, 1.15)) * blend;
  return std::clamp(std::max(eased, reach / .999), .85, 1.15);
}
struct Pose {
  Vec shoulder, elbow, wrist;
  double upperLength, forearmLength;
};
// Primoid VrArmIk: fixed anatomical lengths and clamped reach. Retarget the
// resulting pose to the first-person mesh; do not stretch the arm to the hand.
inline Pose Solve(Vec shoulder, Vec wrist, Vec pole, double upper, double forearm) {
  upper = std::max(upper, 1e-5);
  forearm = std::max(forearm, 1e-5);
  const Vec line = wrist - shoulder;
  const Vec dir = Unit(line);
  const double reach = std::clamp(Length(line), std::abs(upper - forearm) + .02 * (upper + forearm),
                                  .999 * (upper + forearm));
  const double along = (upper * upper - forearm * forearm + reach * reach) / (2 * reach);
  const double out = std::sqrt(std::max(upper * upper - along * along, 0.));
  Vec bend = pole - dir * Dot(pole, dir);
  if (Length(bend) < 1e-6) {
    const Vec down{0, 0, -1};
    bend = down - dir * Dot(down, dir);
    if (Length(bend) < 1e-6)
      bend = {0, -1, 0};
  }
  return {shoulder, shoulder + dir * along + Unit(bend) * out, shoulder + dir * reach, upper,
          forearm};
}
} // namespace PortVr::ArmIK
