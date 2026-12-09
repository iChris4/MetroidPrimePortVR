#include "port_samus_hand.h"
#include <cmath>
#include <cstdlib>
static void Check(bool ok) { if (!ok) std::abort(); }
int main() {
  for (int suit=0; suit<4; ++suit) {
    SamusHand::Inputs open;
    auto rest=SamusHand::HandFromInputs(static_cast<SamusHand::Suit>(suit),open);
    for(int step=0;step<=100;++step) {
      SamusHand::Inputs in;
      in.squeeze=in.trigger=in.trigTouch=in.thumbTouch=step/100.f;
      const auto pose=SamusHand::HandFromInputs(static_cast<SamusHand::Suit>(suit),in);
      SamusHand::Quat q[SamusHand::kJointCount];
      SamusHand::FingerLocalQuats(static_cast<SamusHand::Suit>(suit),pose,q);
      for(int j=0;j<SamusHand::kJointCount;++j) {
        Check(std::isfinite(pose.j[j].flex));
        Check(std::fabs(q[j].w*q[j].w+q[j].x*q[j].x+q[j].y*q[j].y+q[j].z*q[j].z-1.f)<.001f);
      }
      for(int j=4;j<SamusHand::kJointCount;++j) Check(pose.j[j].flex>=rest.j[j].flex);
      rest=pose;
    }
    SamusHand::Inputs excessive,full;
    excessive.squeeze=excessive.trigger=excessive.trigTouch=excessive.thumbTouch=2.f;
    full.squeeze=full.trigger=full.trigTouch=full.thumbTouch=1.f;
    auto a=SamusHand::HandFromInputs(static_cast<SamusHand::Suit>(suit),excessive);
    auto b=SamusHand::HandFromInputs(static_cast<SamusHand::Suit>(suit),full);
    for(int j=0;j<SamusHand::kJointCount;++j) Check(std::fabs(a.j[j].flex-b.j[j].flex)<.001f);
  }
  Check(SamusHand::SmoothLevel(.4f,true,0.f)==.4f);
}
