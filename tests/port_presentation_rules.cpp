// Presented-transform rules (issue #70): camera snapshots only count in the
// tick that wrote them, and the rolling ball blends about its centre.

#include "port_presentation_rules.h"
#include "port_test.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

struct V {
  double x = 0, y = 0, z = 0;
  V operator+(const V& o) const { return {x + o.x, y + o.y, z + o.z}; }
  V operator-(const V& o) const { return {x - o.x, y - o.y, z - o.z}; }
  V operator*(float f) const { return {x * f, y * f, z * f}; }
  float MagSquared() const { return float(x * x + y * y + z * z); }
};
// Orientation = rotation about X (a ball rolling along Y); quaternion = angle.
struct Q {
  double a = 0;
};
struct Xf {
  V pos;
  double rollX = 0; // rotation about X
};
// V is the vector used by the production template; rotate the lifted centre.
V RotX(const V& v, double a) {
  return {v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a)};
}
struct Ops {
  Xf Rigid(const Xf& xf, Q& q) const {
    q.a = xf.rollX;
    return xf;
  }
  V Translation(const Xf& xf) const { return xf.pos; }
  void SetTranslation(Xf& xf, const V& v) const { xf.pos = v; }
  float AbsDot(const Q& a, const Q& b) const { return float(std::fabs(std::cos((b.a - a.a) / 2))); }
  Q Slerp(const Q& a, const Q& b, float t) const { return {a.a + (b.a - a.a) * t}; }
  Xf Build(const Q& q, const V& c) const { return {c, q.a}; }
};
} // namespace

int main() {
  // Snapshots: fresh only in their own tick; generation 0 is never current.
  REQUIRE(PortSnapshotFresh(5, 5));
  REQUIRE(!PortSnapshotFresh(5, 6)); // a tick that skipped the camera Update
  REQUIRE(!PortSnapshotFresh(5, 9));
  REQUIRE(!PortSnapshotFresh(0, 0));
  REQUIRE(!PortSnapshotFresh(3, 0));
  // What the camera blends from: the pose of the tick just before, no older one.
  REQUIRE(PortSnapshotFromLastTick(5, 6));
  REQUIRE(!PortSnapshotFromLastTick(5, 5));
  REQUIRE(!PortSnapshotFromLastTick(5, 7));
  REQUIRE(!PortSnapshotFromLastTick(0, 1));

  // Poses: a frame over several ticks still blends, at the same moment as the camera.
  REQUIRE(PortPoseSpan(5, 6) == 1);
  REQUIRE(PortPoseSpan(5, 7) == 2);
  REQUIRE(PortPoseSpan(5, 9) == 4);
  REQUIRE(PortPoseSpan(5, 10) == 0);
  REQUIRE(PortPoseSpan(5, 5) == 0);
  REQUIRE(PortPoseSpan(0, 1) == 0);
  REQUIRE(PortPoseBlend(0.25f, 1) == 0.25f);
  REQUIRE(PortPoseBlend(0.f, 2) == 0.5f); // the tick between the two poses
  REQUIRE(PortPoseBlend(0.5f, 2) == 0.75f);
  REQUIRE(PortPoseBlend(1.f, 3) == 1.f);
  REQUIRE(!PortPoseBoneCut(0.93f, 15.9f, 1, 0.f));
  REQUIRE(PortPoseBoneCut(0.92f, 0.f, 1, 0.f));
  REQUIRE(!PortPoseBoneCut(0.92f, 0.f, 2, 0.f));
  REQUIRE(PortPoseBoneCut(0.70f, 0.f, 2, 0.f));
  REQUIRE(PortPoseBoneCut(1.f, 16.1f, 1, 0.f));
  REQUIRE(!PortPoseBoneCut(1.f, 63.9f, 2, 0.f));
  REQUIRE(PortPoseBoneCut(1.f, 64.1f, 2, 0.f));
  // A wing tip that speeds up past 4 units a tick is no cut; a new animation still is.
  REQUIRE(!PortPoseBoneCut(0.98f, 4.8f * 4.8f, 1, 3.9f * 3.9f));
  REQUIRE(!PortPoseBoneCut(0.98f, 9.6f * 9.6f, 2, 3.9f * 3.9f));
  REQUIRE(PortPoseBoneCut(0.98f, 199.f * 199.f, 1, 4.8f * 4.8f));

  // Rules: teleports always cut; turns cut ordinary actors only.
  REQUIRE(PortClassifyRigidBlend(0.f, 1.f, false) == PortRigidBlendKind::Full);
  REQUIRE(PortClassifyRigidBlend(16.1f, 1.f, false) == PortRigidBlendKind::Cut);
  REQUIRE(PortClassifyRigidBlend(16.1f, 1.f, true) == PortRigidBlendKind::Cut);
  REQUIRE(PortClassifyRigidBlend(0.01f, 0.5f, false) == PortRigidBlendKind::Cut);
  REQUIRE(PortClassifyRigidBlend(0.01f, 0.5f, true) == PortRigidBlendKind::TranslateOnly);
  REQUIRE(PortClassifyRigidBlend(0.01f, 0.95f, true) == PortRigidBlendKind::Full);
  // Issue #99: a body already moving fast keeps blending; a jump far beyond
  // its last step still cuts.
  REQUIRE(PortClassifyRigidBlend(36.f, 1.f, false, 25.f) == PortRigidBlendKind::Full);
  REQUIRE(PortClassifyRigidBlend(25.f, 1.f, false, 36.f) == PortRigidBlendKind::Full);
  REQUIRE(PortClassifyRigidBlend(400.f, 1.f, false, 25.f) == PortRigidBlendKind::Cut);
  REQUIRE(PortClassifyRigidBlend(36.f, 1.f, false, 0.f) == PortRigidBlendKind::Cut);
  REQUIRE(!PortIsTeleport(16.f, 0.f));

  // Production blend (PortBlendRigidGeneric, the body of CActor::PortBlendRigid).
  const Ops ops;
  const float r = 0.5f;
  const V lift{0, 0, r};
  auto blend = [&](const Xf& a, const Xf& b, float t, Xf& bl, Xf& cur, bool pivoted) {
    return PortBlendRigidGeneric<Xf, V, Q>(ops, a, b, t, bl, cur, pivoted ? lift : V{}, pivoted);
  };
  // A held arm blends its root in camera space, not between two world poses.
  // Walking and rotating the camera must not move a stationary tracked wrist
  // in that camera's frame; test both arm sides and all sub-tick phases.
  for (double side : {-1.,1.}) {
    const Xf held{{side*.25,.6,-.2},.15};
    for(int frame=0;frame<10;++frame) {
      const double angle=frame*.07;
      const V camera{frame*.13,frame*.2,1.7};
      const V world=camera+RotX(held.pos,angle);
      const Xf relative{RotX(world-camera,-angle),held.rollX};
      for(int phase=0;phase<=10;++phase) {
        Xf out,cur;
        REQUIRE(blend(held,relative,phase/10.f,out,cur,false));
        const V drawnWorld=camera+RotX(out.pos,angle);
        const V drawnLocal=RotX(drawnWorld-camera,-angle);
        REQUIRE((drawnLocal-held.pos).MagSquared()<1e-10f);
      }
    }
  }
  // The ball: origin moves 0.4 along Y, rolls ~34 degrees a tick. The drawn
  // centre is blend^-1-composed: view = C * R^-1; the presented centre of the
  // lifted offset is blendCentre + Rb * Rc^-1 * (curCentre - curCentre) = the
  // blend centre itself, so it must lerp the sim centres exactly.
  const Xf a{{0, 0, 0}, 0.0}, b{{0, 0.4, 0}, 0.6};
  for (int i = 0; i <= 10; ++i) {
    const float t = i / 10.f;
    Xf bl, cur;
    REQUIRE(blend(a, b, t, bl, cur, true));
    REQUIRE(std::fabs(bl.pos.y - 0.4 * t) < 1e-6);
    REQUIRE(std::fabs(bl.pos.z - r) < 1e-6);
    REQUIRE(std::fabs(bl.rollX - 0.6 * t) < 1e-6);
    // Endpoints: t=0 = previous pose, t=1 = current pose.
    if (i == 0)
      REQUIRE(std::fabs(bl.pos.y) < 1e-6 && std::fabs(bl.rollX) < 1e-9);
    if (i == 10)
      REQUIRE(std::fabs(bl.pos.y - 0.4) < 1e-6 && std::fabs(bl.rollX - 0.6) < 1e-9);
    // The old origin pivot: centre = blend origin + R_blend R_cur^-1 lift.
    const V off = RotX(lift, bl.rollX - cur.rollX);
    const double oldZ = off.z, oldY = 0.4 * t + off.y;
    if (i > 0 && i < 10)
      REQUIRE(std::fabs(oldY - 0.4 * t) > 1e-3 || std::fabs(oldZ - r) > 1e-3);
  }
  // Big roll (>45 degrees, 2 rad): pivoted keeps translation, current rotation.
  {
    const Xf big{{0, 0.4, 0}, 2.0};
    Xf bl, cur;
    REQUIRE(blend(a, big, 0.5f, bl, cur, true));
    REQUIRE(std::fabs(bl.pos.y - 0.2) < 1e-6);
    REQUIRE(std::fabs(bl.rollX - 2.0) < 1e-9); // TranslateOnly: sim rotation
    // The same turn cuts an ordinary actor.
    REQUIRE(!blend(a, big, 0.5f, bl, cur, false));
  }
  // Teleport cuts even when pivoted.
  {
    const Xf far{{0, 10, 0}, 0.0};
    Xf bl, cur;
    REQUIRE(!blend(a, far, 0.5f, bl, cur, true));
  }
  return 0;
}
