// SPDX-License-Identifier: MIT
#pragma once

// PrimedGun: a boss fight started from the debug menu (DEBUG > TELEPORT > BOSS FIGHTS) or the
// console (`bossfight`), also on a save that has beaten that boss already.
//
// A beaten boss stays beaten through two things the world state keeps: its room's script layers
// (the boss's layer off, the one after the fight on) and the script mailbox, whose stored messages
// the room's objects get as it loads (the boss told it is dead, the doors told to stay open). So
// for this one visit the fight's rooms load as a new game has them: their layers are the world's
// defaults and the mailbox's messages are not delivered to them, while every other room stays the
// save's. Then the start steps run: the triggers and relays the shader tours fire to start each
// fight on a new game (tools/quest_shader_tour.py, tools/shader_tour_bosses.py).
//
// The save's layers and the rooms' stored messages come back when such a room unloads and when
// the player leaves for another world, and every write of the game state (the memory card, the
// backup buffer) writes them instead of the visit's. They come back exactly as the save had them:
// nothing the fight switched in its rooms is kept (an intro's layer left on by a fight left
// halfway, the boss's death), so the save's progress is the same after the visit, beaten boss or
// not. What the visit changes outside its rooms stays: the player's items (a reward collected
// again), another room's layers the fight's scripts switch.
//
// The game-free parts are here (tests/port_boss_fight.cpp); each game's fights and hooks are in
// platform/port_boss_fight.cpp. Same file in both PrimedGun forks.

#include <cstdint>
#include <utility>
#include <vector>

namespace PortBossFight {

enum class StepKind : uint8_t {
  Wait,     // seconds
  Fire,     // an object sends its connections for a state (a trigger's Entered): the console's `fire`
  Send,     // a message to an object: the console's `send`
  Layer,    // Echoes: a layer of the start room streamed in (the console's `layer`), waited for
  Teleport, // the player to a position, facing kept (the console's `tp`)
  Reload,   // the world loaded again into the start room (a layer swap's objects come with it)
};

struct Step {
  StepKind kind = StepKind::Wait;
  uint32_t id = 0;    // Fire, Send: the object's editor id; Layer: the layer
  uint32_t value = 0; // Fire: the state; Send: the message
  float x = 0.f;      // Teleport: the position; Wait: x is the seconds
  float y = 0.f;
  float z = 0.f;
};

inline Step Wait(float seconds) {
  Step step;
  step.x = seconds;
  return step;
}
inline Step Fire(uint32_t editorId, uint32_t state) {
  Step step;
  step.kind = StepKind::Fire;
  step.id = editorId;
  step.value = state;
  return step;
}
inline Step Send(uint32_t editorId, uint32_t message) {
  Step step;
  step.kind = StepKind::Send;
  step.id = editorId;
  step.value = message;
  return step;
}
inline Step Layer(uint32_t layer) {
  Step step;
  step.kind = StepKind::Layer;
  step.id = layer;
  return step;
}
inline Step Teleport(float x, float y, float z) {
  Step step;
  step.kind = StepKind::Teleport;
  step.x = x;
  step.y = y;
  step.z = z;
  return step;
}
inline Step Reload() {
  Step step;
  step.kind = StepKind::Reload;
  return step;
}

struct Fight {
  const char* name = "";       // as the menu lists it: the boss, then its room or world
  const char* key = "";        // the console's name for it
  uint32_t world = 0;          // MLVL
  std::vector< uint32_t > areas; // MREA: the rooms the fight runs through, the one it starts in first
  std::vector< Step > start;
  float settle = 1.f;          // seconds the start room runs before the first step
};

// The rooms of the fight being started or run.
class Session {
public:
  struct Room {
    uint32_t mrea = 0;
    int index = -1;     // its area index in the world, once it has loaded
    bool fresh = false; // it loaded with the new-game layers, and the save's are not back yet
    bool done = false;  // the save's are back: a later load is the save's
    uint64_t saved = 0; // the save's bits
    // The save's stored messages of the room: each memory relay of the area, and whether the
    // mailbox held it.
    std::vector< std::pair< uint32_t, bool > > relays;
  };

  void Begin(uint32_t world, const std::vector< uint32_t >& areas) {
    m_world = world;
    m_rooms.clear();
    for (uint32_t mrea : areas) {
      Room room;
      room.mrea = mrea;
      m_rooms.push_back(room);
    }
    m_arrived = false;
    m_startLoads = 0;
  }
  void End() {
    m_world = 0;
    m_rooms.clear();
    m_arrived = false;
    m_startLoads = 0;
  }
  bool Active() const { return !m_rooms.empty(); }
  uint32_t World() const { return m_world; }
  // An area of the fight's world has started to load: the warp has arrived.
  bool Arrived() const { return m_arrived; }
  // Loads of the start room so far (a Reload step waits for the next one).
  int StartLoads() const { return m_startLoads; }
  std::vector< Room >& Rooms() { return m_rooms; }
  const std::vector< Room >& Rooms() const { return m_rooms; }

  Room* Find(uint32_t world, uint32_t mrea) {
    if (world != m_world) {
      return nullptr;
    }
    for (Room& room : m_rooms) {
      if (room.mrea == mrea) {
        return &room;
      }
    }
    return nullptr;
  }
  const Room* Find(uint32_t world, uint32_t mrea) const { return const_cast< Session* >(this)->Find(world, mrea); }

  // An area of `world` is about to read its layers. True when it is one of the fight's rooms that
  // has not loaded fresh yet: the caller gives it the defaults and calls MarkFresh. A room already
  // fresh (loaded again by a Reload step) keeps the bits it has.
  bool WantsFresh(uint32_t world, uint32_t mrea) {
    if (world == m_world && Active()) {
      m_arrived = true;
    }
    const Room* room = Find(world, mrea);
    return room != nullptr && !room->fresh && !room->done;
  }
  Room* MarkFresh(uint32_t world, uint32_t mrea, int index, uint64_t saved) {
    Room* room = Find(world, mrea);
    if (room != nullptr) {
      room->index = index;
      room->fresh = true;
      room->saved = saved;
    }
    return room;
  }
  // Whether the room's load skips the mailbox's stored messages.
  bool SkipsMailbox(uint32_t world, uint32_t mrea) const {
    const Room* room = Find(world, mrea);
    return room != nullptr && room->fresh;
  }
  void NoteLoaded(uint32_t world, uint32_t mrea) {
    if (world == m_world && !m_rooms.empty() && m_rooms.front().mrea == mrea) {
      ++m_startLoads;
    }
  }
  void MarkGivenBack(Room& room) {
    room.fresh = false;
    room.done = true;
  }
  // Every room has loaded fresh and been given back: nothing is left to do. (A room the player
  // never reached keeps the session until the player leaves the world.)
  bool AllGivenBack() const {
    for (const Room& room : m_rooms) {
      if (!room.done) {
        return false;
      }
    }
    return !m_rooms.empty();
  }

private:
  uint32_t m_world = 0;
  std::vector< Room > m_rooms;
  bool m_arrived = false;
  int m_startLoads = 0;
};

// What the start steps need from the game.
class StartGame {
public:
  virtual ~StartGame() = default;
  // The start room is loaded, the player is in it and the world runs.
  virtual bool StartRoomReady() = 0;
  virtual void Fire(uint32_t editorId, uint32_t state) = 0;
  virtual void Send(uint32_t editorId, uint32_t message) = 0;
  virtual void Layer(uint32_t layer) {}
  // A Layer step's layer is still streaming in.
  virtual bool LayerBusy() { return false; }
  virtual void Teleport(float x, float y, float z) = 0;
  virtual void Reload() {}
};

// The start steps, run one game update at a time once the start room is ready.
class Starter {
public:
  static constexpr float kArriveLimit = 90.f; // seconds the warp may take
  static constexpr float kStepLimit = 60.f;   // seconds a Layer or Reload step may take

  void Begin(const std::vector< Step >& steps, float settle) {
    m_steps = steps;
    m_settle = settle;
    m_index = 0;
    m_clock = 0.f;
    m_phase = Phase::Arrive;
    m_issued = false;
    m_gaveUp = false;
    m_loadsAt = 0;
  }
  void Stop() { m_phase = Phase::Idle; }
  bool Running() const { return m_phase != Phase::Idle; }
  // The start room never became ready: the warp did not happen, or not there.
  bool GaveUp() const { return m_gaveUp; }

  // False once the steps are over (or given up).
  bool Tick(float dt, StartGame& game, int startLoads) {
    if (m_phase == Phase::Idle) {
      return false;
    }
    m_clock += dt;
    if (m_phase == Phase::Arrive) {
      if (!game.StartRoomReady()) {
        if (m_clock > kArriveLimit) {
          m_gaveUp = true;
          m_phase = Phase::Idle;
          return false;
        }
        return true;
      }
      m_phase = Phase::Settle;
      m_clock = 0.f;
    }
    if (m_phase == Phase::Settle) {
      if (m_clock < m_settle) {
        return true;
      }
      m_phase = Phase::Steps;
      m_clock = 0.f;
    }
    while (m_index < m_steps.size()) {
      const Step& step = m_steps[m_index];
      switch (step.kind) {
      case StepKind::Wait:
        if (m_clock < step.x) {
          return true;
        }
        break;
      case StepKind::Fire:
        game.Fire(step.id, step.value);
        break;
      case StepKind::Send:
        game.Send(step.id, step.value);
        break;
      case StepKind::Teleport:
        game.Teleport(step.x, step.y, step.z);
        break;
      case StepKind::Layer:
        if (!m_issued) {
          game.Layer(step.id);
          m_issued = true;
          m_clock = 0.f;
          return true;
        }
        if (game.LayerBusy() && m_clock < kStepLimit) {
          return true;
        }
        m_issued = false;
        break;
      case StepKind::Reload:
        if (!m_issued) {
          m_loadsAt = startLoads;
          game.Reload();
          m_issued = true;
          m_clock = 0.f;
          return true;
        }
        if ((startLoads == m_loadsAt || !game.StartRoomReady()) && m_clock < kStepLimit) {
          return true;
        }
        m_issued = false;
        // The room settles again before the next step, as after the warp.
        ++m_index;
        m_phase = Phase::Settle;
        m_clock = 0.f;
        return true;
      }
      ++m_index;
      m_clock = 0.f;
    }
    m_phase = Phase::Idle;
    return false;
  }

private:
  enum class Phase : uint8_t { Idle, Arrive, Settle, Steps };
  std::vector< Step > m_steps;
  float m_settle = 0.f;
  size_t m_index = 0;
  float m_clock = 0.f;
  Phase m_phase = Phase::Idle;
  bool m_issued = false;
  bool m_gaveUp = false;
  int m_loadsAt = 0;
};

} // namespace PortBossFight
