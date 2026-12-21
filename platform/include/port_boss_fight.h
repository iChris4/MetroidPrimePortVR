// SPDX-License-Identifier: MIT
#pragma once

// PrimedGun: the boss fights of DEBUG > TELEPORT > BOSS FIGHTS and the console's `bossfight`,
// started also on a save that has beaten the boss (port_boss_fight_core.h says how). Game thread
// only.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class CGameState;
class CStateManager;

namespace PortBossFight {

int Count();
// As the menu lists it: the boss, then its room.
const char* Name(int index);
// The console's name for it.
const char* Key(int index);
// The fight a console argument names (its key or its number), or -1.
int Find(const std::string& arg);
// Warps to the fight's start room, where the fight starts once the room has loaded. False
// without a game.
bool Start(int index);
// One line for the console: the fight under way and how far it is.
std::string Status();

// The decomp's hooks.
// CGameArea::VerifyTokenList and LoadScriptObjects, before the area's layers are read: a fight's
// room gets the new-game layers.
void AreaReadsLayers(CStateManager& mgr, int area);
// CStateManager::AreaLoaded: whether the area's load skips the mailbox's stored messages.
bool SkipsMailbox(CStateManager& mgr, int area);
void AreaLoaded(CStateManager& mgr, int area);
// CStateManager::PrepareAreaUnload: a fight's room gets the save's layers and messages back.
void AreaUnloads(CStateManager& mgr, int area);
// CStateManager::Update: the start steps.
void Tick(CStateManager& mgr, float dt);
// CGameState's constructors: a new game state (a death's continue, a loaded state, another
// save) has its own layers, and the fight is over.
void GameStateReplaced();

// CGameState::PutTo: while it lives, the fight's rooms hold the save's layers and messages, so
// the save, the backup buffer and a save state write the save's progress.
class SaveScope {
public:
  explicit SaveScope(CGameState& state);
  ~SaveScope();
  SaveScope(const SaveScope&) = delete;
  SaveScope& operator=(const SaveScope&) = delete;

private:
  CGameState* m_state = nullptr;
  std::vector< std::pair< int, uint64_t > > m_live;         // area, its bits before the scope
  std::vector< std::pair< uint32_t, bool > > m_liveRelays; // relay, held before the scope
};

} // namespace PortBossFight
