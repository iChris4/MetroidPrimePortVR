#pragma once

// Decision rules for presented (between-tick) transforms, kept free of game
// types so tests can pin them (docs/FRAME_INTERPOLATION.md, issue #70).

// A tick snapshot is only valid in the tick that wrote it. A tick that skips
// the writer (the camera manager's Update in a soft pause, or any pause) must
// not replay the previous pair: it would sweep prev -> cur again on every tick
// while the sim value sits still, which shows as flicker.
inline bool PortSnapshotFresh(unsigned snapshotGeneration, unsigned tickGeneration) {
  return tickGeneration != 0 && snapshotGeneration == tickGeneration;
}

// The pose the camera blends from is the one the last tick ended on, which is what the screen last
// showed, not the camera's transform when its update starts: the rest of the tick has run by then.
// A script that keeps a camera on an animated bone (Meta Ridley's arrival) sets it down unaimed,
// and a blend from there swung the view back and forth every tick. Only the tick just before counts.
inline bool PortSnapshotFromLastTick(unsigned snapshotGeneration, unsigned tickGeneration) {
  return snapshotGeneration != 0 && snapshotGeneration + 1 == tickGeneration;
}

// An animated pose is built when it is drawn, not every tick, so a frame that covers several ticks
// (under 60 FPS) has the pose of a few ticks ago to blend from. How many ticks lie between the two:
// 1 to kPortPoseMaxTicks, or 0 when the kept pose is too old (off screen, paused).
constexpr unsigned kPortPoseMaxTicks = 4;
inline unsigned PortPoseSpan(unsigned prevGeneration, unsigned generation) {
  const unsigned span = generation - prevGeneration;
  return prevGeneration != 0 && span <= kPortPoseMaxTicks ? span : 0;
}
// Where the presentation factor (0 to 1 across the last tick) falls between the two poses. Drawing
// the newest pose instead put a fast animation (Meta Ridley's flight) up to a tick ahead of the
// blended camera on those frames only, so it jumped back and forth.
inline float PortPoseBlend(float t, unsigned span) {
  return (static_cast<float>(span - 1) + t) / static_cast<float>(span);
}

// A teleport is a step over 4 units that is also over three times the step
// of the tick before (`lastStep2`, squared; 0 when unknown). Without the
// second test anything moving faster than 4 units a tick (Meta Ridley's
// fly-in and the camera chasing him, issue #99) flips between blended and
// snapped as its speed crosses the limit, and the view jitters by a tick.
inline bool PortIsTeleport(float dist2, float lastStep2) {
  return dist2 > 16.f && dist2 > 9.f * lastStep2;
}

// A bone that turned more than 45 degrees (90 over several ticks) or teleported is a new animation,
// and the whole pose is drawn as it is. rotDot = |dot| of the unit quaternions, lastStep2 = the
// bone's squared step a tick in the pose before. With a bare 4 unit limit the tips of Meta Ridley's
// wings passed it on every beat, and his whole body jumped by up to a tick.
inline bool PortPoseBoneCut(float rotDot, float dist2, unsigned span, float lastStep2) {
  return rotDot < (span == 1 ? 0.9238795f : 0.7071068f) ||
         PortIsTeleport(dist2 / static_cast<float>(span * span), lastStep2);
}

enum class PortRigidBlendKind {
  Cut,           // draw at the sim transform
  TranslateOnly, // centre lerps, rotation takes the sim value
  Full,          // centre lerps, rotation slerps
};

// Shared snap rule. `dist2` = squared centre distance between the two ticks,
// `rotDot` = |dot| of their unit quaternions. A teleport always cuts. A turn
// over 45 degrees cuts an ordinary actor; a pivoted body (the rolling morph
// ball) keeps interpolating its centre, because its rotation is its roll and
// spinning past 45 degrees a tick must not drop the translation.
inline PortRigidBlendKind PortClassifyRigidBlend(float dist2, float rotDot, bool pivoted,
                                                 float lastStep2 = 0.f) {
  if (PortIsTeleport(dist2, lastStep2))
    return PortRigidBlendKind::Cut;
  if (rotDot < 0.9238795f)
    return pivoted ? PortRigidBlendKind::TranslateOnly : PortRigidBlendKind::Cut;
  return PortRigidBlendKind::Full;
}

// The blend itself, shared by CActor::PortBlendRigid and the tests. `Ops`
// supplies the math: Rigid(xf, rot) (orthonormal form of xf, rotation out),
// Translation(xf), SetTranslation(xf, v), Dot(q, q), Slerp(q, q, t) and
// Build(q, centre). `pivot` is a world offset from the actor origin to its
// visual centre; that centre lerps and the turn happens about it.
template <class Xf, class Vec, class Quat, class Ops>
bool PortBlendRigidGeneric(const Ops& ops, const Xf& from, const Xf& to, float t, Xf& blend,
                           Xf& cur, const Vec& pivot, bool pivoted, float lastStep2 = 0.f) {
  const Vec prevPos = ops.Translation(from) + pivot;
  const Vec curPos = ops.Translation(to) + pivot;
  Quat prevRot, curRot;
  ops.Rigid(from, prevRot);
  cur = ops.Rigid(to, curRot);
  ops.SetTranslation(cur, curPos);
  const PortRigidBlendKind kind =
      PortClassifyRigidBlend((curPos - prevPos).MagSquared(), ops.AbsDot(prevRot, curRot), pivoted,
                             lastStep2);
  if (kind == PortRigidBlendKind::Cut)
    return false;
  const Vec centre = prevPos + (curPos - prevPos) * t;
  blend = ops.Build(kind == PortRigidBlendKind::Full ? ops.Slerp(prevRot, curRot, t) : curRot,
                    centre);
  return true;
}
