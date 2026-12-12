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
  Vec neck;
  bool hasNeck = false;
};
struct ShoulderPlacement {
  Vec shoulder, collar;
};
// Native anatomy and Primoid-style crouch, fitted to a head-anchored torso.
// Use a 4 cm body-back offset and narrower shoulders for tracked human arms.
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
    v.x *= .8; // first-person Samus shoulder breadth is wider than a human torso
    return right * v.x + forward * v.y + Vec{0, 0, v.z};
  };
  Vec origin = head - forward * (.04 * upm) - turn((pelvis + turnedEye) * upm);
  // Anchor the inferred skeleton to the tracked eye in all three axes. The
  // floor estimates crouch only; pinning the root's Z to it lets a tall or
  // recalibrated headset pull away from its own shoulders.
  const auto place = [&](Vec bone) {
    return origin + turn((pelvis + crouch(bone - reference.hips)) * upm) +
           Vec{0, 0, upTrim * units};
  };
  return {place(reference.shoulder), place(reference.collar)};
}
inline Vec HeadBoundShoulder(Vec head, Vec rest, Vec wanted, double units) {
  units=std::max(units,1e-5);
  // Scapula/neck articulation is local, never permission to move the whole
  // shoulder away from the HMD. Arm reach is handled by the arm bones instead.
  Vec movement=wanted-rest;
  if (Length(movement)>.02*units) movement=Unit(movement)*(.02*units);
  Vec offset=rest+movement-head;
  if (Length(offset)>.38*units) offset=Unit(offset)*(.38*units);
  return head+offset;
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
// Solve the head/neck -> collar -> shoulder chain before the two arm bones.
// Filter only chest-local joint offsets: walking/virtual turns must not drag
// the shoulder behind the player. Head roll never enters this calculation.
struct ShoulderChain {
  Vec neckShift;
  double yaw = 0, pitch = 0;
  bool valid = false;
  void Reset() { valid = false; }
  ShoulderPlacement Update(ShoulderPlacement base, const BodyReference& reference,
      Vec forward, Vec headForward, double headYaw, Vec wrist, double side,
      double units, double dt) {
    constexpr double rad = 3.14159265358979323846 / 180.;
    forward=Unit({forward.x,forward.y,0});
    const Vec right{forward.y,-forward.x,0};
    const auto local=[&](Vec v) { return Vec{Dot(v,right),Dot(v,forward),v.z}; };
    const auto world=[&](Vec v) { return right*v.x+forward*v.y+Vec{0,0,v.z}; };
    Vec wantedShift;
    if (reference.hasNeck && reference.eye.z>.5) {
      Vec offset=(reference.eye-reference.neck)*(units*.935*1.75/reference.eye.z);
      // The anatomical eye-to-neck lever moves the collar under a turned or
      // pitched head. Limit neck articulation independently of torso heading.
      const double p=std::clamp(std::asin(std::clamp(Unit(headForward).z,-1.,1.)),
                                 -30*rad,30*rad);
      const double y=std::clamp(headYaw,-50*rad,50*rad);
      Vec tilted{offset.x,offset.y*std::cos(p)-offset.z*std::sin(p),
                          offset.y*std::sin(p)+offset.z*std::cos(p)};
      const Vec rotated{tilted.x*std::cos(y)+tilted.y*std::sin(y),
                         tilted.y*std::cos(y)-tilted.x*std::sin(y),tilted.z};
      wantedShift=offset-rotated;
      if (Length(wantedShift)>.08*units) wantedShift=Unit(wantedShift)*(.08*units);
    }
    const double seconds=std::isfinite(dt) ? std::clamp(dt,0.,.1) : 0.;
    const double blend=valid ? 1-std::exp(-seconds/.04) : 1.;
    neckShift=neckShift+(wantedShift-neckShift)*blend;
    base.shoulder=base.shoulder+world(neckShift);
    base.collar=base.collar+world(neckShift);
    if (reference.hasCollar) {
      const Vec reach=local(wrist-base.shoulder);
      const double wantedYaw=std::clamp(std::atan2(reach.y,
          std::abs(reach.x)+.2*units)*.3,-20*rad,25*rad);
      const double wantedPitch=std::clamp(std::atan2(reach.z,
          std::hypot(reach.x,reach.y))*.3,-5*rad,30*rad);
      yaw+=(wantedYaw-yaw)*blend; pitch+=(wantedPitch-pitch)*blend;
      const Vec rest=local(base.shoulder-base.collar);
      const double angle=side*yaw, length=Length(rest);
      Vec turned{rest.x*std::cos(angle)-rest.y*std::sin(angle),
                   rest.x*std::sin(angle)+rest.y*std::cos(angle),0};
      const double elevation=std::atan2(rest.z,std::hypot(rest.x,rest.y))+pitch;
      const Vec horizontal=Unit(turned,{side,0,0});
      base.shoulder=base.collar+world(horizontal*(length*std::cos(elevation))+
                                      Vec{0,0,length*std::sin(elevation)});
    }
    valid=true;
    return base;
  }
};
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
  double offset = 0, previousHeadRel = 0;
  bool headHistoryValid = false;
  bool turning = false, handGatedInitialized = false, headOnlyTurning = false;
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
        const double seconds=std::isfinite(dt) ? std::max(dt,0.) : 0.;
        const double headSpeed=headHistoryValid && seconds>1e-5 ?
            std::abs(wrap(headRel-previousHeadRel))/seconds : 0.;
        previousHeadRel=headRel; headHistoryValid=true;
        const double rel = wrap(headRel - offset);
        double permitted = rel;
        if (std::isfinite(handMotion)) {
          // Neck-only looks hold the torso, but do not leave the shoulder
          // behind the head during a large physical turn. Hysteresis prevents
          // chattering when the controller stays still near the trigger angle.
          if (std::abs(rel)>65*pi/180.) headOnlyTurning=true;
          if (std::abs(rel)<=35*pi/180.) headOnlyTurning=false;
          const double budget = std::max(0., std::abs(handMotion) - 15 * pi / 180.);
          permitted = headOnlyTurning ? rel-std::copysign(35*pi/180.,rel) :
              (handMotion * rel > 0 ? std::copysign(std::min(std::abs(rel), budget), rel) : 0);
          if (std::abs(permitted) < 1e-8)
            turning = false;
        }
        if (std::abs(permitted) > 1e-8 && std::abs(rel) > 20 * pi / 180.)
          turning = true;
        if (turning) {
          // Match fast physical spins instead of dragging the body at a fixed
          // 180 deg/s. Ordinary neck movements retain the existing dead zone.
          const double speed=std::clamp(headSpeed*1.5+pi,pi,6*pi);
          double step=speed*seconds;
          if (std::isfinite(handMotion))
            step=std::max(step,std::max(0.,std::abs(rel)-65*pi/180.));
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
// Chest-relative anatomical bend, with modest palm/thumb guidance. Unlike a
// fixed world pole, it follows the calibrated hand without letting wrist roll
// rotate the torso. Written for Prime's Z-up, mirrored native arm skeleton.
struct AnatomicalBend {
  Vec bend, reach;
  bool valid = false;
  void Reset() { valid = false; }
  Vec Update(Vec forward, double side, Vec direction, Vec palm, Vec thumb, double dt) {
    forward = Unit({forward.x, forward.y, 0});
    const Vec right{forward.y, -forward.x, 0};
    const auto local = [&](Vec v) { return Vec{Dot(v,right),Dot(v,forward),v.z}; };
    const auto world = [&](Vec v) { return right*v.x+forward*v.y+Vec{0,0,v.z}; };
    const Vec dir = Unit(local(direction), valid ? reach : Vec{0,1,0});
    const auto project = [&](Vec v) { return v-dir*Dot(v,dir); };
    Vec transported = valid ? project(ShortestArc(reach,dir).Apply(bend)) : Vec{};
    // Chest-relative down/back bending, transported with reach. Forward
    // hands put the elbow underneath; hanging hands bend behind the arm,
    // rather than switching to a fixed sideways "elbows out" pole.
    const Vec down{0,0,-1}, back{0,-1,0};
    const Vec reachFrame=Unit(dir+Vec{0,1,0},down);
    Vec anatomy=project(ShortestArc(down,reachFrame).Apply(back));
    if (Length(anatomy)<.12) anatomy=project(back);
    if (Length(anatomy)<1e-6) anatomy=transported;
    if (Length(anatomy)<1e-6) anatomy=project(down);
    if (Length(anatomy)<1e-6) anatomy=project({side,0,0});
    // Palm/thumb refine the bend, without overpowering the under-arm rest.
    // Both oppose their anatomical hand axes; the thumb axis is independent
    // of the wrist-to-knuckle direction, not another forward-pointing vector.
    Vec wanted=Unit(anatomy)+project(Unit(local(palm),{0,1,0}))*-.20+
                            project(Unit(local(thumb),{side,0,0}))*-.10;
    // Rolling the thumb away from its upright rest lets the elbow open a
    // little. The maximum sideways cue is small (~7 degrees), not a new
    // outward resting pole. Mirror the displacement for the other arm.
    const Vec upright=project({0,0,1});
    const Vec handThumb=project(Unit(local(thumb),{0,0,1}));
    if (Length(upright)>.15 && Length(handThumb)>.15) {
      const double roll=std::clamp(1-Dot(Unit(upright),Unit(handThumb)),0.,1.);
      wanted=wanted+project({side,0,0})*(.12*roll);
    }
    wanted=Unit(wanted);
    if (valid && Length(transported)>1e-6) {
      transported=Unit(transported);
      double angle=std::atan2(Dot(dir,Cross(transported,wanted)),
                              std::clamp(Dot(transported,wanted),-1.,1.));
      const double seconds=std::isfinite(dt) ? std::clamp(dt,0.,.1) : 0.;
      const double step=std::clamp(angle*(1-std::exp(-seconds/.035)),
                                   -12.5663706143592*seconds,12.5663706143592*seconds);
      wanted=transported*std::cos(step)+Cross(dir,transported)*std::sin(step);
    }
    bend=Unit(wanted); reach=dir; valid=true;
    return world(bend);
  }
};
// Preserve the solved elbow direction in the rendered skin. Only adjust length
// for an out-of-reach tracked wrist; never replace the IK with a shoulder ray.
inline Vec VisibleForearmElbow(Vec solvedElbow, Vec wrist, Vec previousDirection, double length) {
  return wrist - Unit(wrist - solvedElbow, Unit(previousDirection)) * length;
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
