// Adapted from PrimoidVR by Nishirasu (RCPrevidi), commit 8f2e58d.
// https://github.com/RCPrevidi/PrimoidVR
#pragma once

#include <cstddef>

namespace SamusHand {

enum Suit { kPower = 0, kVaria = 1, kGravity = 2, kPhazon = 3 };

constexpr int kJointCount = 10;
extern const char* const kJointNames[kJointCount];

struct Inputs {
  float squeeze = 0.f;
  float trigger = 0.f;
  float trigNear = 0.f;
  float trigTouch = 0.f;
  float thumbNear = 0.f;
  float thumbTouch = 0.f;
};

struct JointDeg {
  float flex = 0.f, spread = 0.f, twist = 0.f;
};
struct HandDeg {
  JointDeg j[kJointCount];
};
struct Quat {
  float w = 1.f, x = 0.f, y = 0.f, z = 0.f;
};

HandDeg HandFromInputs(Suit suit, const Inputs& in);
void FingerLocalQuats(Suit suit, const HandDeg& deg, Quat out[kJointCount]);
struct FlexJoint {
  double pre[4];
  double axis[3];
};
FlexJoint FlexJointSetup(Suit suit, int joint, const JointDeg& deg);
Quat FlexJointQuat(const FlexJoint& j, float flex);

float SmoothLevel(float level, bool target, float dt, float seconds = 0.08f);

}
