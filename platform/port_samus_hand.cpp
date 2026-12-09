// Adapted from PrimoidVR by Nishirasu (RCPrevidi), commit 8f2e58d.
// https://github.com/RCPrevidi/PrimoidVR
#include "port_samus_hand.h"

#include <cmath>

namespace SamusHand {
namespace {
#include "port_samus_hand_data.inc"

enum { kThumb = 0, kIndex = 1, kMiddle = 2, kRing = 3, kPinky = 4 };

struct D3 {
  double v[3];
};
struct Finger {
  D3 j[2];
};

D3 Of(const float a[3]) { return D3{{a[0], a[1], a[2]}}; }
Finger Of2(const float a[2][3]) { return Finger{{Of(a[0]), Of(a[1])}}; }

D3 Lerp3(const D3& a, const D3& b, double t) {
  return D3{{a.v[0] + (b.v[0] - a.v[0]) * t, a.v[1] + (b.v[1] - a.v[1]) * t, a.v[2] + (b.v[2] - a.v[2]) * t}};
}

Finger LerpFinger(const Finger& a, const Finger& b, double t) {
  const double t1 = 1 - (1 - t) * (1 - t);
  const double t2 = t * t;
  return Finger{{Lerp3(a.j[0], b.j[0], t1), Lerp3(a.j[1], b.j[1], t2)}};
}

double Clamp01(double x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

struct Q {
  double w, x, y, z;
};
Q QAxis(const float a[3], double deg) {
  const double h = deg * 3.14159265358979323846 / 360.0;
  const double s = std::sin(h);
  const double l = std::sqrt(double(a[0]) * a[0] + double(a[1]) * a[1] + double(a[2]) * a[2]);
  return Q{std::cos(h), a[0] / l * s, a[1] / l * s, a[2] / l * s};
}
Q QMul(const Q& a, const Q& b) {
  return Q{a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
           a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

void Put(HandDeg& out, int finger, const Finger& f) {
  for (int k = 0; k < 2; ++k) {
    JointDeg& d = out.j[finger * 2 + k];
    d.flex = static_cast<float>(f.j[k].v[0]);
    d.spread = static_cast<float>(f.j[k].v[1]);
    d.twist = static_cast<float>(f.j[k].v[2]);
  }
}

}

const char* const kJointNames[kJointCount] = {"L_thumb_1",  "L_thumb_2",  "L_Index_1", "L_Index_2", "L_middle_1",
                                              "L_middle_2", "L_Ring_1",   "L_Ring_2",  "L_Pinky_1", "L_Pinky_2"};

HandDeg HandFromInputs(Suit suit, const Inputs& in) {
  const int s = static_cast<int>(suit);
  const double squeeze = Clamp01(in.squeeze), trigger = Clamp01(in.trigger);
  const double trigNear = Clamp01(in.trigNear), trigTouch = Clamp01(in.trigTouch);
  const double thumbNear = Clamp01(in.thumbNear), thumbTouch = Clamp01(in.thumbTouch);
  HandDeg out;
  for (int f = kMiddle; f <= kPinky; ++f) Put(out, f, LerpFinger(Of2(kHold[s][f]), Of2(kFist[s][f]), squeeze));
  Finger base;
  for (int k = 0; k < 2; ++k)
    base.j[k] = Lerp3(Lerp3(Of(kIndexOff[k]), Of(kIndexNear[k]), trigNear), Of(kIndexOnTrigger[k]), trigTouch);
  const Finger fistIndex = Of2(kFist[s][kIndex]);
  const Finger byTrigger = LerpFinger(base, fistIndex, trigger * trigTouch);
  const Finger bySqueeze = LerpFinger(base, fistIndex, squeeze * trigTouch);
  Put(out, kIndex, byTrigger.j[0].v[0] >= bySqueeze.j[0].v[0] ? byTrigger : bySqueeze);
  const double t = std::fmax(thumbTouch, static_cast<double>(kThumbNearT) * thumbNear);
  Finger th = LerpFinger(Of2(kThumbOff), Of2(kThumbFist), t);
  th.j[0].v[1] += kThumbArcSpread * std::sin(3.14159265358979323846 * t);
  Put(out, kThumb, th);
  return out;
}

void FingerLocalQuats(Suit suit, const HandDeg& deg, Quat out[kJointCount]) {
  const int s = static_cast<int>(suit);
  for (int j = 0; j < kJointCount; ++j) {
    const JointDeg& d = deg.j[j];
    Q q = QMul(QMul(QAxis(kAxes[s][j][2], d.spread), QAxis(kAxes[s][j][1], d.twist)), QAxis(kAxes[s][j][0], d.flex));
    if (q.w < 0) q = Q{-q.w, -q.x, -q.y, -q.z};
    out[j].w = static_cast<float>(q.w);
    out[j].x = static_cast<float>(q.x);
    out[j].y = static_cast<float>(q.y);
    out[j].z = static_cast<float>(q.z);
  }
}

FlexJoint FlexJointSetup(Suit suit, int joint, const JointDeg& deg) {
  const int s = static_cast<int>(suit);
  const Q pre = QMul(QAxis(kAxes[s][joint][2], deg.spread), QAxis(kAxes[s][joint][1], deg.twist));
  const float* a = kAxes[s][joint][0];
  const double l = std::sqrt(double(a[0]) * a[0] + double(a[1]) * a[1] + double(a[2]) * a[2]);
  return FlexJoint{{pre.w, pre.x, pre.y, pre.z}, {a[0] / l, a[1] / l, a[2] / l}};
}

Quat FlexJointQuat(const FlexJoint& j, float flex) {
  const double deg = flex;
  const double h = deg * 3.14159265358979323846 / 360.0;
  const double s = std::sin(h);
  Q q = QMul(Q{j.pre[0], j.pre[1], j.pre[2], j.pre[3]}, Q{std::cos(h), j.axis[0] * s, j.axis[1] * s, j.axis[2] * s});
  if (q.w < 0) q = Q{-q.w, -q.x, -q.y, -q.z};
  Quat out;
  out.w = static_cast<float>(q.w);
  out.x = static_cast<float>(q.x);
  out.y = static_cast<float>(q.y);
  out.z = static_cast<float>(q.z);
  return out;
}

float SmoothLevel(float level, bool target, float dt, float seconds) {
  const float step = seconds > 0.f ? dt / seconds : 1.f;
  if (target) return level + step >= 1.f ? 1.f : level + step;
  return level - step <= 0.f ? 0.f : level - step;
}

}
