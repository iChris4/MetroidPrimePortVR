// SPDX-License-Identifier: MIT
// PrimedGun: the game-free parts of a boss fight started from the debug menu
// (platform/include/port_boss_fight_core.h): which rooms load fresh, what of the save they keep
// to give back and when, and the start steps' order and waits.
// Same file in both PrimedGun forks.

#include "port_boss_fight_core.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace PortBossFight;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "boss fight regression failed: %s\n", what);
    std::abort();
  }
}

void RoomsLoadFreshOnce() {
  Session session;
  session.Begin(0x100, {0xA, 0xB});
  Check(session.Active() && !session.Arrived(), "begun, not arrived");
  Check(!session.WantsFresh(0x200, 0xA), "another world's room with the same id stays the save's");
  Check(!session.Arrived(), "another world is not the arrival");
  Check(!session.WantsFresh(0x100, 0xC), "a room outside the fight stays the save's");
  Check(session.Arrived(), "a room of the fight's world loading is the arrival");
  Check(session.WantsFresh(0x100, 0xA), "the start room loads fresh");
  Session::Room* marked = session.MarkFresh(0x100, 0xA, 7, 0b101);
  Check(marked != nullptr && marked == session.Find(0x100, 0xA), "MarkFresh returns the room");
  marked->relays = {{0x00070010, true}, {0x00070011, false}};
  Check(session.MarkFresh(0x100, 0xC, 9, 0) == nullptr, "a room outside the fight is not marked");
  Check(session.SkipsMailbox(0x100, 0xA), "a fresh room skips the mailbox");
  Check(!session.SkipsMailbox(0x100, 0xB), "a room not loaded yet does not");
  Check(!session.WantsFresh(0x100, 0xA), "a fresh room loaded again keeps its bits");
  Check(session.StartLoads() == 0, "no start load yet");
  session.NoteLoaded(0x100, 0xA);
  session.NoteLoaded(0x100, 0xB);
  Check(session.StartLoads() == 1, "only the start room's loads count");

  Session::Room* room = session.Find(0x100, 0xA);
  Check(room != nullptr && room->index == 7 && room->saved == 0b101, "the room keeps the save's bits");
  Check(room->relays.size() == 2 && room->relays[0].second && !room->relays[1].second,
        "and the save's messages");
  Check(!session.WantsFresh(0x100, 0xA) && room->saved == 0b101, "a load again keeps the save's bits");
  session.MarkGivenBack(*room);
  Check(!session.SkipsMailbox(0x100, 0xA), "a given-back room reads the mailbox again");
  Check(!session.WantsFresh(0x100, 0xA), "a given-back room loads as the save has it");
  Check(!session.AllGivenBack(), "room B is still to come");
  Check(session.WantsFresh(0x100, 0xB), "room B loads fresh in its turn");
  Session::Room* other = session.MarkFresh(0x100, 0xB, 8, 0);
  Check(other != nullptr && other->fresh && other->relays.empty(), "room B's record");
  session.MarkGivenBack(*other);
  Check(session.AllGivenBack(), "every room given back");
  session.End();
  Check(!session.Active() && !session.WantsFresh(0x100, 0xB), "ended");
}

struct Game : StartGame {
  bool ready = false;
  bool layerBusy = false;
  std::string calls;
  bool StartRoomReady() override { return ready; }
  void Fire(uint32_t id, uint32_t state) override { calls += "F" + std::to_string(id) + "." + std::to_string(state) + " "; }
  void Send(uint32_t id, uint32_t msg) override { calls += "S" + std::to_string(id) + "." + std::to_string(msg) + " "; }
  void Layer(uint32_t layer) override { calls += "L" + std::to_string(layer) + " "; }
  bool LayerBusy() override { return layerBusy; }
  void Teleport(float x, float, float) override { calls += "T" + std::to_string(static_cast< int >(x)) + " "; }
  void Reload() override { calls += "R "; }
};

void StepsWaitForTheRoomAndRunInOrder() {
  Game game;
  Starter starter;
  starter.Begin({Teleport(5.f, 0.f, 0.f), Fire(1, 3), Wait(2.f), Send(2, 13)}, 1.f);
  Check(starter.Running(), "running");
  Check(starter.Tick(0.5f, game, 0) && game.calls.empty(), "nothing before the room is ready");
  game.ready = true;
  Check(starter.Tick(0.5f, game, 0) && game.calls.empty(), "the settle starts");
  Check(starter.Tick(0.5f, game, 0) && game.calls.empty(), "still settling");
  Check(starter.Tick(0.6f, game, 0) && game.calls == "T5 F1.3 ", "the steps up to the wait in one tick");
  Check(starter.Tick(1.f, game, 0) && game.calls == "T5 F1.3 ", "waiting");
  Check(!starter.Tick(1.1f, game, 0) && game.calls == "T5 F1.3 S2.13 ", "the last step, then done");
  Check(!starter.Running() && !starter.GaveUp(), "done, not given up");
}

void NoStepsEndsOnceSettled() {
  Game game;
  game.ready = true;
  Starter starter;
  starter.Begin({}, 0.f);
  Check(!starter.Tick(0.016f, game, 0), "a fight without steps ends at arrival");
}

void ArrivalGivesUp() {
  Game game;
  Starter starter;
  starter.Begin({Fire(1, 3)}, 1.f);
  float t = 0.f;
  while (starter.Tick(1.f, game, 0)) {
    t += 1.f;
    Check(t < 200.f, "the arrival wait ends");
  }
  Check(starter.GaveUp() && game.calls.empty(), "given up without a step");
  starter.Begin({Fire(1, 3)}, 0.f);
  Check(!starter.GaveUp(), "a new start clears it");
}

void LayerWaitsWhileBusy() {
  Game game;
  game.ready = true;
  Starter starter;
  starter.Begin({Layer(2), Fire(1, 3)}, 0.f);
  game.layerBusy = true;
  Check(starter.Tick(0.1f, game, 0) && game.calls == "L2 ", "the layer is asked for");
  Check(starter.Tick(0.1f, game, 0) && game.calls == "L2 ", "busy: wait");
  game.layerBusy = false;
  Check(!starter.Tick(0.1f, game, 0) && game.calls == "L2 F1.3 ", "streamed in: the next step");
}

void ReloadWaitsForTheNextLoad() {
  Game game;
  game.ready = true;
  Starter starter;
  starter.Begin({Fire(1, 3), Reload(), Fire(2, 3)}, 0.5f);
  int loads = 1;
  Check(starter.Tick(0.1f, game, loads) && game.calls.empty(), "the settle starts");
  Check(starter.Tick(0.6f, game, loads) && game.calls == "F1.3 R ", "the reload is asked for");
  Check(starter.Tick(0.1f, game, loads) && game.calls == "F1.3 R ", "the room has not loaded again");
  game.ready = false;
  ++loads;
  Check(starter.Tick(0.1f, game, loads) && game.calls == "F1.3 R ", "loaded but not ready");
  game.ready = true;
  Check(starter.Tick(0.1f, game, loads) && game.calls == "F1.3 R ", "ready: it settles again");
  Check(starter.Tick(0.3f, game, loads) && game.calls == "F1.3 R ", "settling");
  Check(!starter.Tick(0.3f, game, loads) && game.calls == "F1.3 R F2.3 ", "then the step after the reload");
}

} // namespace

int main() {
  RoomsLoadFreshOnce();
  StepsWaitForTheRoomAndRunInOrder();
  NoStepsEndsOnceSettled();
  ArrivalGivesUp();
  LayerWaitsWhileBusy();
  ReloadWaitsForTheNextLoad();
  std::puts("boss fight tests passed");
  return 0;
}
