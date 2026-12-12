#include "vr/vr_arm_ik.h"
#include "vr/vr_cannon_grip.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
static void CheckAt(bool value, int line) {
  if (!value) {
    std::cerr << "Arm IK check failed at line " << line << '\n';
    std::abort();
  }
}
#define Check(x) CheckAt((x), __LINE__)
int main(int argc, char** argv) {
  using namespace PortVr::ArmIK;
  {
    const Vec head{10,20,30},rest=head+Vec{-.25,-.06,-.08};
    for(Vec target : {Vec{100,100,100},Vec{-100,-100,-100},rest}) {
      const auto shoulder=HeadBoundShoulder(head,rest,target,1.);
      Check(Length(shoulder-head)<=.38+1e-8);
      Check(Length(shoulder-rest)<=.02+1e-8);
    }
    const auto badRest=HeadBoundShoulder(head,head+Vec{0,0,-5},head+Vec{0,0,-5},1.);
    Check(Length(badRest-head)<=.38+1e-8);
  }
  {
    BodyReference body;
    body.eye={0,.1,1.6}; body.neck={0,0,1.4};
    body.hasNeck=true; body.hasCollar=true;
    const ShoulderPlacement base{{-.25,0,1.35},{-.1,0,1.4}};
    ShoulderChain chain;
    const auto neutral=chain.Update(base,body,{0,1,0},{0,1,0},0,
        {-.3,.4,1.1},-1,1,1./60.);
    Check(std::abs(Length(neutral.shoulder-neutral.collar)-Length(base.shoulder-base.collar))<1e-8);
    for(int i=0;i<120;++i) chain.Update(base,body,{0,1,0},{0,0,1},.6,
        {-.3,.4,1.9},-1,1,1./60.);
    const auto raised=chain.Update(base,body,{0,1,0},{0,0,1},.6,
        {-.3,.4,1.9},-1,1,1./60.);
    Check(Length(raised.collar-base.collar)>.02); // head/neck affects whole chain
    Check(raised.shoulder.z-raised.collar.z > neutral.shoulder.z-neutral.collar.z);
    const Vec delta{30,-20,5};
    const auto moved=chain.Update({base.shoulder+delta,base.collar+delta},body,
        {0,1,0},{0,0,1},.6,{-.3+delta.x,.4+delta.y,1.9+delta.z},-1,1,0);
    Check(Length(moved.shoulder-raised.shoulder-delta)<1e-8); // no world-space lag
    ShoulderChain other;
    const auto mirrored=other.Update({{.25,0,1.35},{.1,0,1.4}},body,{0,1,0},{0,1,0},0,
        {.3,.4,1.1},1,1,1./60.);
    Check(Length(mirrored.shoulder-Vec{-neutral.shoulder.x,neutral.shoulder.y,neutral.shoulder.z})<1e-8);
    const Vec wrist{0,.5,0}, elbow{-.2,.2,-.1};
    const auto visible=VisibleForearmElbow(elbow,wrist,{0,1,0},.3);
    Check(Dot(Unit(wrist-visible),Unit(wrist-elbow))>.999999);
    Check(Dot(Unit(wrist-visible),Unit(wrist))<.95); // final skin retains the bend
  }
  {
    // Sweep past both vertical poles with a rolling palm. The bend must stay
    // finite, perpendicular and continuous; left-handed poses must mirror.
    AnatomicalBend left, right;
    Vec previous{};
    for (int i=0;i<=1440;++i) {
      const double a=i*3.14159265358979323846/360.;
      const Vec direction{.01,std::sin(a),std::cos(a)};
      const Vec palm{0,std::cos(a*.5),std::sin(a*.5)};
      const Vec thumb{-std::cos(a),0,std::sin(a)};
      const auto l=left.Update({0,1,0},-1,direction,palm,thumb,1./120.);
      const auto r=right.Update({0,1,0},1,{-direction.x,direction.y,direction.z},
          {-palm.x,palm.y,palm.z},{-thumb.x,thumb.y,thumb.z},1./120.);
      Check(std::isfinite(Length(l)) && std::abs(Length(l)-1)<1e-8);
      Check(std::abs(Dot(l,Unit(direction)))<1e-8);
      Check(Length(r-Vec{-l.x,l.y,l.z})<1e-8);
      if(i) Check(Dot(l,previous)>.99);
      previous=l;
    }
    AnatomicalBend neutral, rotated;
    const auto a=neutral.Update({0,1,0},-1,{0,.5,-.2},{0,1,0},{-1,0,0},1./60.);
    const auto b=rotated.Update({1,0,0},-1,{.5,0,-.2},{1,0,0},{0,1,0},1./60.);
    Check(Length(b-Vec{a.y,-a.x,a.z})<1e-8); // virtual turns rotate the whole frame
    const auto before=neutral.bend;
    neutral.Update({0,1,0},-1,{0,.5,-.2},{0,-1,0},{1,0,0},0.);
    Check(Length(neutral.bend-before)<1e-8);
    neutral.Reset();
    const auto zero=neutral.Update({0,1,0},-1,{0,0,0},{0,0,0},{0,0,0},1./60.);
    Check(std::isfinite(Length(zero)) && std::abs(Length(zero)-1)<1e-8);
  }
  {
    ShoulderContinuity continuity;
    Check(continuity.Resume());
    Check(!continuity.Resume());
    continuity.NoteMenu(2); // opened and closed while simulation was paused
    Check(continuity.Resume());
    Check(!continuity.Resume());
    continuity.Suspend(); // Morph Ball, cutscene, or cinema view
    Check(continuity.Resume());
    continuity.NoteMenu(2);
    Check(!continuity.Resume());
    Heading heading;
    const Vec forward{0,1,0}, turned{std::sqrt(.5),std::sqrt(.5),0};
    heading.Update(forward,{0,0,1},forward,true,1./60.,0.);
    heading.Update(turned,{0,0,1},forward,true,1./60.,0.);
    Check(Dot(heading.forward,forward)>.999); // ordinary head-only look stays put
    heading = {}; // re-anchor once on return
    heading.Update(turned,{0,0,1},forward,true,1./60.,0.);
    Check(Dot(heading.forward,turned)>.999);
    heading.Update(forward,{0,0,1},forward,true,1./60.,0.);
    Check(Dot(heading.forward,turned)>.999); // then resume hand-guided following
  }

  {
    const Vec shoulder{0,0,0};
    double scale=1.;
    for(int i=0;i<120;++i) scale=FlexibleScale(shoulder,{0,.6,0},.5,.5,scale,1./60.);
    Check(std::abs(scale-.85)<1e-6);
    auto shortArm=Solve(shoulder,{0,.6,0},{1,0,0},.5*scale,.5*scale);
    auto native=Solve(shoulder,{0,.6,0},{1,0,0},.5,.5);
    Check(std::abs(shortArm.elbow.x)<std::abs(native.elbow.x));
    Check(Length(shortArm.wrist-Vec{0,.6,0})<1e-7);
    scale=FlexibleScale(shoulder,{0,1.1,0},.5,.5,.85,1./60.);
    auto extended=Solve(shoulder,{0,1.1,0},{1,0,0},.5*scale,.5*scale);
    Check(Length(extended.wrist-Vec{0,1.1,0})<1e-7);
    Check(std::abs(extended.upperLength-extended.forearmLength)<1e-9);
    Check(FlexibleScale(shoulder,{0,5,0},.5,.5,1.,1./60.)==1.15);
    Check(FlexibleScale(shoulder,{0,.2,0},.5,.5,1.,1./60.)>.85);
    const auto left=FlexibleScale({-.2,0,0},{-.4,.5,0},.5,.5,1.,1./60.);
    const auto right=FlexibleScale({.2,0,0},{.4,.5,0},.5,.5,1.,1./60.);
    Check(left==right);
  }
  {
    Check(PortVr::CannonGripDistance({0.f,.5f,0.f},{0.f,0.f,0.f},{0.f,1.f,0.f})==0.f);
    Check(std::abs(PortVr::CannonGripDistance({.3f,.5f,0.f},{0.f,0.f,0.f},{0.f,1.f,0.f})-.3f)<1e-5f);
    Check(std::abs(PortVr::CannonGripDistance({0.f,1.2f,0.f},{0.f,0.f,0.f},{0.f,1.f,0.f})-.2f)<1e-5f);
    Check(PortVr::CannonGripDistance({3.f,4.f,0.f},{0.f,0.f,0.f},{0.f,0.f,0.f})==5.f);
    PortVr::CannonGrip grip;
    Check(!grip.Update(true,true,.4f));
    Check(grip.Update(true,true,.1f)); // closed grip can enter the grab volume
    grip.Update(true,false,.1f);
    Check(grip.Update(true,true,.1f));
    Check(grip.Update(true,true,.3f)); // hysteresis during cannon movement
    Check(!grip.Update(true,true,.5f));
    Check(!grip.Update(true,true,.1f)); // pull-away cannot regrab until release
    grip.Update(true,false,.1f);
    Check(grip.Update(true,true,.1f));
    Check(!grip.Update(false,true,.1f));
    Check(!grip.Update(true,true,.1f)); // tracking recovery cannot latch held grip
    grip.Update(true,false,.1f);
    Check(grip.Update(true,true,.1f));
    Check(!grip.Update(true,false,.1f));
  }
  constexpr double pi = 3.14159265358979323846;
  const auto gaze = [&](double degrees) {
    return Vec{std::sin(degrees * pi / 180), std::cos(degrees * pi / 180), 0};
  };
  // Primoid's torso trigger and speed: no movement at 19 degrees; 3 degrees
  // per 60 Hz tick after crossing the 20-degree turn zone.
  Heading heading;
  for (int i = 0; i < 60; ++i)
    heading.Update(gaze(19), {0, 0, 1});
  Check(Dot(heading.forward, {0, 1, 0}) > .999999 && !heading.turning);
  heading.Update(gaze(21), {0, 0, 1});
  Check(Dot(heading.forward, gaze(3)) > .999999 && heading.turning);
  for (int i = 0; i < 10; ++i)
    heading.Update(gaze(21), {0, 0, 1});
  Check(Dot(heading.forward, gaze(21)) > .999999 && !heading.turning);
  Heading vertical;
  for (int i = 0; i < 35; ++i)
    vertical.Update({0, 0, -1}, {1, 0, 0});
  Check(Dot(vertical.forward, {1, 0, 0}) > .999999); // yaw remains observable looking down
  const auto saved = vertical.offset;
  vertical.Update({0, 0, -1}, {1, 0, 0}, {1, 0, 0}, false);
  Check(std::abs(vertical.offset - saved) < 1e-9); // virtual body yaw carries through
  Heading fast;
  fast.Update(gaze(90), {0, 0, 1}, {0, 1, 0}, true, .1);
  Check(Dot(fast.forward, gaze(18)) > .999999);
  // Head-only turns must not rotate the torso, even after a prior turn.
  Heading gated;
  gated.Update(gaze(40), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., 0);
  for (int i = 0; i < 120; ++i)
    gated.Update(gaze(50), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., 0);
  Check(Dot(gated.forward, {0, 1, 0}) > .999999);
  for (int i = 0; i < 120; ++i)
    gated.Update(gaze(50), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., 10 * pi / 180);
  Check(Dot(gated.forward, {0, 1, 0}) > .999999); // small hand movements ignored
  HandTurnCue cue;
  cue.Observe({0, .4, 0}, {0, 1, 0}, pi / 2);
  for (int i = 0; i < 60; ++i) {
    const double error = pi / 2 - gated.offset;
    const double motion = cue.Observe({.4, 0, 0}, {1, 0, 0}, error);
    const double old = gated.offset;
    gated.Update(gaze(90), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., motion);
    cue.Consume(HandTurnCue::Wrap(gated.offset - old));
  }
  Check(std::abs(gated.offset - 75 * pi / 180) <
        1e-8); // hand motion consumed, not a latched permission
  const double held = gated.offset;
  for (int i = 0; i < 120; ++i) {
    const double error = 40*pi/180.-gated.offset;
    const double motion = cue.Observe({.4, 0, 0}, {1, 0, 0}, error);
    gated.Update(gaze(0), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., motion);
  }
  Check(std::abs(gated.offset - held) < 1e-8); // looking back with a stationary hand holds torso
  Heading initiallySideways;
  initiallySideways.Update(gaze(90), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., 0);
  Check(Dot(initiallySideways.forward, gaze(90)) > .999999);
  initiallySideways.Update(gaze(40), {0, 0, 1}, {0, 1, 0}, true, 1. / 60., 0);
  Check(Dot(initiallySideways.forward, gaze(90)) > .999999); // only initial facing is seeded
  HandTurnCue oldMotion;
  oldMotion.Observe({0, .4, 0}, {0, 1, 0}, 0);
  oldMotion.Observe({.4, 0, 0}, {1, 0, 0}, 0);
  Check(oldMotion.Observe({.4, 0, 0}, {1, 0, 0}, pi / 2) == 0); // old wrist motion is discarded
  // Primoid's fixed pole in body space, mirrored for the other hand.
  Check(Length(ElbowPole({0, 1, 0}, -1) - Vec{-.25, -.35, -.25}) < 1e-9);
  Check(Length(ElbowPole({0, 1, 0}, 1) - Vec{.25, -.35, -.25}) < 1e-9);
  for (double side : {-1., 1.})
    for (double x : {-.9, 0., .9})
      for (double y : {-.8, 0., .8})
        for (double z : {-1., 0., 1.}) {
          const Vec shoulder{side * .23, 0, 1.4}, hand{x, y, z + 1.4};
          const auto p = Solve(shoulder, hand, ElbowPole({0, 1, 0}, side), .33, .29);
          Check(std::abs(p.upperLength - .33) < 1e-9 && std::abs(p.forearmLength - .29) < 1e-9);
          Check(std::abs(Length(p.elbow - p.shoulder) - .33) < 1e-8);
          Check(std::abs(Length(p.wrist - p.elbow) - .29) < 1e-8);
          Check(Length(p.wrist - p.shoulder) <= .999 * .62 + 1e-9);
          Check(Length(p.wrist - p.shoulder) >= .04 + .02 * .62 - 1e-9);
        }
  const auto far = Solve({0, 0, 0}, {0, 2, 0}, {-.25, -.35, -.25}, .33, .29);
  Check(std::abs(far.wrist.y - .61938) < 1e-9); // fixed reach, no stretching
  const auto middle = Solve({0, 0, 0}, {0, .4, 0}, {-.25, -.35, -.25}, .33, .29);
  Check(std::abs(middle.elbow.y - .231) < 1e-9);
  Check(std::abs(middle.elbow.x - middle.elbow.z) < 1e-9 && middle.elbow.x < 0);
  for (Vec target : {Vec{-.2, .5, -.3}, Vec{.3, -.4, .2}, Vec{0, 0, 1}, Vec{0, 0, -1}}) {
    const Vec shoulder{.1, 0, 0};
    const auto elbow = VisibleForearmElbow(shoulder, target, {0, 1, 0}, .3);
    Check(std::abs(Length(target - elbow) - .3) < 1e-9);
    Check(Dot(Unit(target - elbow), Unit(target - shoulder)) > .999999);
  }
  const auto coincidentForearm = VisibleForearmElbow({0, 0, 0}, {0, 0, 0}, {0, 1, 0}, .3);
  Check(Length(coincidentForearm - Vec{0, -.3, 0}) < 1e-9);
  BodyReference ref{{0, .1, 1.6}, {-.2, 0, 1.4}, {-.1, 0, 1.4}, true, true};
  ref.hips = {0, 0, .85};
  ref.hasHips = true;
  const double units = 1.5, scale = units * .935 * 1.75 / 1.6;
  for (bool mirrored : {false, true}) {
    const double floor = 3;
    const auto upright =
        PlaceShoulder({4, -3, floor + 1.6 * scale}, {0, 1, 0}, ref, units, mirrored, 0, floor);
    Check(std::abs(upright.shoulder.z - (floor + 1.4 * scale)) < 1e-9);
    Check((upright.shoulder.x - 4) * (mirrored ? 1 : -1) > 0);
    const auto crouched =
        PlaceShoulder({4, -3, floor + .9 * scale}, {0, 1, 0}, ref, units, mirrored, 0, floor);
    Check(crouched.shoulder.z < upright.shoulder.z);
    const auto shifted = PlaceShoulder({4, -3, floor + 1 + 1.6 * scale}, {0, 1, 0}, ref, units,
                                       mirrored, 0, floor + 1);
    Check(std::abs(shifted.shoulder.z - upright.shoulder.z - 1) < 1e-9);
    const auto tall=PlaceShoulder({4,-3,floor+1+1.6*scale},{0,1,0},ref,units,
                                   mirrored,0,floor);
    Check(std::abs(tall.shoulder.z-upright.shoulder.z-1)<1e-9);

    const auto moved = FollowCollar(upright.collar, upright.shoulder, {4, 0, 5});
    const Vec a = upright.shoulder - upright.collar, b = moved - upright.collar;
    Check(std::abs(Length(a) - Length(b)) < 1e-9);
    Check(Dot(Unit(a), Unit(b)) >= std::cos(20 * pi / 180) - 1e-9);
  }
  for (Vec from : {Vec{0, 1, 0}, Vec{1, 0, 0}, Vec{.3, -.7, .2}})
    for (Vec to : {Vec{0, 1, 0}, Vec{0, -1, 0}, Vec{0, 1, .001}, from * -1}) {
      const auto arc = ShortestArc(from, to);
      Check(Length(arc.Apply(Unit(from)) - Unit(to)) < 1e-7);
    }
  for (double angle : {-2., -1., 0., 1., 2.})
    Check(std::abs(BendPlaneTwist({0, 0, 1}, {1, 0, .2}, {std::cos(angle), std::sin(angle), .7}) -
                   angle) < 1e-9);
  // Local trace replay retains actual timing; output torso headings for visual
  // diagnosis. Level gaze equality is deliberately not a success criterion:
  // Primoid allows its original torso turn zone and catch-up speed.
  if (argc > 1) {
    std::ifstream input(argv[1]);
    Check(bool(input));
    std::ofstream output;
    if (argc > 2)
      output.open(argv[2]);
    Heading replay;
    std::string line;
    double previous = 0;
    int count = 0;
    while (std::getline(input, line)) {
      std::replace(line.begin(), line.end(), ',', ' ');
      std::istringstream row(line);
      double ms;
      Vec f, base, up;
      Check(bool(row >> ms >> f.x >> f.y >> f.z >> base.x >> base.y >> base.z >> up.x >> up.y >>
                 up.z));
      replay.Update(f, up, base, true, count ? (ms - previous) / 1000 : 1. / 60.);
      Check(std::isfinite(replay.forward.x) && std::isfinite(replay.forward.y));
      if (output)
        output << ms << ',' << replay.forward.x << ',' << replay.forward.y << ',' << replay.turning
               << '\n';
      previous = ms;
      ++count;
    }
    Check(count > 0);
    std::cout << "Primoid movement replay: " << count << " samples\n";
  }
}
