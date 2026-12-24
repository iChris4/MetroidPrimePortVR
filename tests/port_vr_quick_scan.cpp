// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the quick scan (platform/include/vr/vr_quick_scan.h): the visor both ways, when the
// lock is pressed and pressed again, what ends it, and the stick that takes it up.
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_quick_scan.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace PortVr::QuickScan;

constexpr double kStep = 1.0 / 72.0;
constexpr double kHalfChange = 0.2; // the game's visor change: out, then in

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr quick scan regression failed: %s\n", what);
    std::abort();
  }
}

// The game as the tracker sees it: the visor change's time, and a lock at a new press of L.
struct Game {
  Tracker tracker;
  Input in;
  Output out;
  bool was_lock = false;
  bool can_lock = true;
  double change_at = 0.0;
  int presses = 0;

  Game() {
    in.available = true;
    in.at_head = true;
    in.gameplay = true;
    in.now = 10.0;
  }

  void Step() {
    in.now += kStep;
    if (in.visor != in.next_visor && in.now >= change_at) {
      in.visor = in.next_visor;
    }
    out = tracker.Update(in);
    if (out.visor != kNoVisor && in.gameplay && out.visor != in.next_visor) {
      in.next_visor = out.visor;
      change_at = in.now + kHalfChange;
    }
    if (out.lock && !was_lock) {
      ++presses;
      in.locked = in.target && can_lock;
    } else if (!out.lock) {
      in.locked = false;
    }
    was_lock = out.lock;
  }

  void Run(double seconds) {
    for (const double end = in.now + seconds; in.now < end;) {
      Step();
    }
  }
};

void TestScan() {
  Game game;
  game.Step();
  Check(!game.out.active && game.out.visor == kNoVisor && !game.out.owns_stick, "nothing by itself");

  game.in.trigger = true;
  game.in.target = true; // the Combat Visor's
  game.Step();
  Check(game.out.active && game.out.visor == kScanVisor && game.out.owns_stick, "the press asks for the visor");
  Check(!game.out.lock, "no lock in the Combat Visor");
  Check(game.in.next_visor == kScanVisor, "the visor changes at once");
  game.Run(0.15);
  Check(game.presses == 0 && game.in.visor == kCombatVisor, "nor before the Scan Visor is up");
  game.Run(0.15);
  Check(game.in.visor == kScanVisor && game.out.lock && game.in.locked && game.presses == 1, "then it locks");
  Check(game.out.visor == kNoVisor, "nothing more to ask");

  game.in.at_head = false;
  game.Run(1.0);
  Check(game.out.active && game.out.lock && game.presses == 1, "the hand may come down");

  game.in.trigger = false;
  game.Step();
  Check(!game.out.lock && !game.out.active && game.out.visor == kCombatVisor, "letting go asks for the way back");
  Check(game.in.next_visor == kCombatVisor, "at once");
  game.Step();
  Check(game.out.visor == kNoVisor && !game.out.owns_stick, "and is done");
}

void TestTargets() {
  Game game;
  game.in.trigger = true;
  game.Run(1.0);
  Check(game.in.visor == kScanVisor && game.presses == 0, "nothing to lock: no press");
  game.in.target = true;
  game.Step();
  Check(game.out.lock && game.presses == 1, "it locks when something comes up");
  game.Run(0.5);
  Check(game.out.lock && game.presses == 1, "and holds it");

  // Looking away breaks the lock: let go for a while, then the next target.
  game.in.locked = false;
  game.Step();
  Check(!game.out.lock, "a broken lock lets go");
  game.Run(kReleaseSeconds - 2 * kStep);
  Check(!game.out.lock, "for long enough");
  game.Run(3 * kStep);
  Check(game.out.lock && game.presses == 2, "and presses again");

  // A press the game does not take.
  game.can_lock = false;
  game.in.locked = false;
  game.Step();
  game.Run(1.0);
  Check(game.presses >= 4 && game.presses <= 6, "a press that locks nothing is tried again");
}

void TestStart() {
  Game away;
  away.in.at_head = false;
  away.in.trigger = true;
  away.Step();
  Check(!away.out.active, "a press away from the head is a lock-on");
  away.in.at_head = true;
  away.Step();
  Check(!away.out.active, "raising the hand with it held changes nothing");

  Game closed;
  closed.in.available = false;
  closed.in.trigger = true;
  closed.Step();
  Check(!closed.out.active && closed.out.visor == kNoVisor, "not when the visor cannot come up");

  Game menu;
  menu.in.gameplay = false;
  menu.in.trigger = true;
  menu.Step();
  menu.in.gameplay = true;
  menu.Step();
  Check(!menu.out.active, "nor with a press made in a menu");

  // With the Scan Visor on already it locks at once, and still ends in the Combat Visor.
  Game open;
  open.in.visor = open.in.next_visor = kScanVisor;
  open.in.target = true;
  open.in.trigger = true;
  open.Step();
  Check(open.out.active && open.out.lock && open.out.visor == kNoVisor, "the visor was on: only the lock");
  open.in.trigger = false;
  open.Step();
  Check(open.in.next_visor == kCombatVisor, "and back to the Combat Visor");
}

void TestShortPress() {
  // Let go in the middle of the change: it turns round.
  Game game;
  game.in.trigger = true;
  game.Run(0.1);
  game.in.trigger = false;
  game.Step();
  Check(game.in.visor == kCombatVisor && game.in.next_visor == kCombatVisor && game.presses == 0,
        "a tap comes straight back");
  game.Step();
  Check(game.out.visor == kNoVisor, "and is done");

  // And pressed again during the way back.
  game.in.trigger = true;
  game.Run(0.3);
  game.in.trigger = false;
  game.Step();
  game.in.trigger = true;
  game.Step();
  Check(game.out.active && game.in.next_visor == kScanVisor, "a second press starts over");
}

void TestLeaving() {
  // A shot takes her to the Combat Visor: the trigger is a lock-on then.
  Game game;
  game.in.target = true;
  game.in.trigger = true;
  game.Run(0.5);
  Check(game.out.lock, "scanning");
  game.in.next_visor = kCombatVisor;
  game.Step();
  Check(!game.out.active && game.out.visor == kNoVisor, "another visor ends it");
  game.in.trigger = false;
  game.Step();
  Check(game.out.visor == kNoVisor, "with nothing left to undo");

  // A menu over it: L is let go, and the way back waits for the game.
  Game menu;
  menu.in.target = true;
  menu.in.trigger = true;
  menu.Run(0.5);
  menu.in.gameplay = false;
  menu.Step();
  Check(!menu.out.lock, "no lock in a menu");
  menu.in.trigger = false;
  menu.Run(1.0);
  Check(menu.out.visor == kCombatVisor && menu.in.next_visor == kScanVisor, "the way back waits");
  menu.in.gameplay = true;
  menu.Step();
  Check(menu.in.next_visor == kCombatVisor, "for the game");
}

void TestStick() {
  Game game;
  game.in.stick = 1.0f;
  game.in.trigger = true;
  game.Run(0.5);
  Check(game.out.owns_stick, "the stick picks no visor during it");
  game.in.trigger = false;
  game.Run(0.5);
  Check(game.out.owns_stick, "nor after it while it is still held");
  game.in.stick = 0.0f;
  game.Step();
  Check(!game.out.owns_stick, "until it is back at rest");

  game.in.trigger = true;
  game.Step();
  game.tracker.Reset();
  game.in.trigger = false;
  game.Step();
  Check(!game.out.active && game.out.visor == kNoVisor && !game.out.owns_stick, "a reset forgets it");
}

} // namespace

int main() {
  TestScan();
  TestTargets();
  TestStart();
  TestShortPress();
  TestLeaving();
  TestStick();
  return 0;
}
