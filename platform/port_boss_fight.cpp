// SPDX-License-Identifier: MIT
// PrimedGun: Prime 1's boss fights for DEBUG > TELEPORT > BOSS FIGHTS and the console's
// `bossfight`. The fights' rooms and start steps are the shader tour's
// (tools/quest_shader_tour.py: BOSSES, BOSS_ARRIVE and the first lines of each boss_* step);
// port_boss_fight_core.h has the design.

#include "port_boss_fight.h"

#include "port_boss_fight_core.h"
#include "port_debug.h"
#include "port_log.h"

#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Math/CTransform4f.hpp"
#include "Kyoto/TToken.hpp"
#include "MetroidPrime/CEntity.hpp"
#include "MetroidPrime/CEntityInfo.hpp"
#include "MetroidPrime/CGameArea.hpp"
#include "MetroidPrime/CMemoryCard.hpp"
#include "MetroidPrime/CObjectList.hpp"
#include "MetroidPrime/CSaveWorldMemory.hpp"
#include "MetroidPrime/CScriptMailbox.hpp"
#include "MetroidPrime/CScriptLayerManager.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/CWorld.hpp"
#include "MetroidPrime/CWorldSaveGameInfo.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CWorldState.hpp"
#include "MetroidPrime/ScriptObjects/CScriptTrigger.hpp"
#include "MetroidPrime/TCastTo.hpp"

#include <cstdio>
#include <cstdlib>

namespace PortBossFight {
namespace {

std::vector< Fight > MakeFights() {
  std::vector< Fight > fights;
  const auto add = [&fights](const char* name, const char* key, uint32_t world, std::vector< uint32_t > areas,
                             std::vector< Step > start, float settle = 1.f) {
    Fight fight;
    fight.name = name;
    fight.key = key;
    fight.world = world;
    fight.areas = std::move(areas);
    fight.start = std::move(start);
    fight.settle = settle;
    fights.push_back(std::move(fight));
  };
  // The intro, whose last camera wakes her and the reactor's rings.
  add("Parasite Queen - Reactor Core", "parasitequeen", 0x158EFE17u, {0x87452DC1u}, {Fire(0x00190053u, kSS_Entered)});
  // The intro; its timers start the first round of war wasps.
  add("Hive Totem - Hive Totem", "hivetotem", 0x83F6FF6Fu, {0xC8309DF6u}, {Fire(0x00240140u, kSS_Entered)});
  // The player's way in: the intro, the drone rises.
  add("Incinerator Drone - Burn Dome", "incinerator", 0x83F6FF6Fu, {0x4148F7B0u}, {Fire(0x0030001Eu, kSS_Entered)});
  // The room's spawn point stands in the intro's trigger.
  add("Flaahgra - Sunchamber", "flaahgra", 0x83F6FF6Fu, {0x9A0A03EBu}, {});
  // The player's drop into the cave.
  add("Thardus - Quarantine Cave", "thardus", 0xA8BE6291u, {0x70181194u}, {Fire(0x00180074u, kSS_Entered)});
  // The player's way in: the cutscene, its break-out.
  add("Omega Pirate - Elite Quarters", "omegapirate", 0xB1AC4D65u, {0x3953C353u}, {Fire(0x001A02B0u, kSS_Entered)});
  // The artifacts are all in: the cutscene, his arrival.
  add("Meta Ridley - Artifact Temple", "metaridley", 0x39F2DE28u, {0x2398E906u}, {Fire(0x0010057Bu, kSS_Zero)});
  // Its wake-up and the jump in, through Subchambers One to Four, then Five and the lair.
  add("Metroid Prime - Subchamber One", "exoskeleton", 0xC13B09D1u,
      {0xDADF06C3u, 0x0749DF46u, 0x7A3AD91Eu, 0xA7AC009Bu, 0x77714498u, 0x1A666C55u},
      {Fire(0x00060095u, kSS_Entered), Fire(0x0006009Bu, kSS_Entered)});
  // Subchamber Five is a shaft: its cutscene (the fall into the lair) starts as it loads, or the
  // player falls before it.
  add("Metroid Prime Essence - Subchamber Five", "essence", 0xC13B09D1u, {0x77714498u, 0x1A666C55u},
      {Fire(0x000A0017u, kSS_Entered)}, 0.f);
  return fights;
}

const std::vector< Fight >& Fights() {
  static const std::vector< Fight > fights = MakeFights();
  return fights;
}

Session sSession;
Starter sStarter;
int sFight = -1; // the fight of the session

uint64_t LayerMask(const CScriptLayerManager& layers, int area) { return layers.GetAreaLayers()[area].m_layerBits; }

void SetLayerMask(CScriptLayerManager& layers, int area, uint64_t mask) {
  const int count = layers.GetAreaLayerCount(TAreaId(area));
  for (int l = 0; l < count; ++l) {
    layers.SetLayerActive(TAreaId(area), TLayerId(l), ((mask >> l) & 1) != 0);
  }
}

CScriptLayerManager* WorldLayers(CGameState& state, uint32_t world) {
  CScriptLayerManager* layers = state.StateForWorld(static_cast< CAssetId >(world)).GetLayerState().GetPtr();
  return layers;
}

bool HasArea(const CScriptLayerManager& layers, int area) {
  return area >= 0 && area < static_cast< int >(layers.GetAreaLayers().size());
}

// The area's own layers of a mask, for the log (the bits past them are left as they come).
unsigned long long Shown(const CScriptLayerManager& layers, int area, uint64_t bits) {
  const int count = layers.GetAreaLayerCount(TAreaId(area));
  return static_cast< unsigned long long >(count >= 64 ? bits : bits & ((uint64_t(1) << count) - 1));
}

// The bits a new game starts the area with: the world's defaults on the card.
bool DefaultBits(uint32_t world, int area, uint64_t& bits) {
  if (gpMemoryCard == nullptr) {
    return false;
  }
  const rstl::vector< CMemoryCard::MemoryWorld >& worlds = gpMemoryCard->GetMemoryWorlds();
  for (int i = 0; i < worlds.size(); ++i) {
    if (static_cast< uint32_t >(worlds[i].first) == world) {
      const rstl::vector< CWorldLayers::Area >& defaults = worlds[i].second.GetDefaultLayerStates();
      if (area < 0 || area >= static_cast< int >(defaults.size())) {
        return false;
      }
      bits = defaults[area].m_layerBits;
      return true;
    }
  }
  return false;
}

// The memory relays the world's save keeps for the area: the messages its objects get as it loads.
std::vector< uint32_t > AreaRelays(uint32_t world, int area) {
  std::vector< uint32_t > relays;
  if (gpMemoryCard == nullptr || gpSimplePool == nullptr ||
      !gpMemoryCard->HasSaveWorldMemory(static_cast< CAssetId >(world))) {
    return relays;
  }
  const TLockedToken< CWorldSaveGameInfo > saveWorld = gpSimplePool->GetObj(
      SObjectTag('SAVW', gpMemoryCard->GetSaveWorldMemory(static_cast< CAssetId >(world)).GetSaveWorldAssetId()));
  const rstl::vector< TEditorId >& ids = saveWorld->GetRelays();
  for (int i = 0; i < ids.size(); ++i) {
    if (ids[i].AreaNum() == area) {
      relays.push_back(ids[i].value);
    }
  }
  return relays;
}

CScriptMailbox* WorldMailbox(CGameState& state, uint32_t world) {
  return state.StateForWorld(static_cast< CAssetId >(world)).Mailbox().GetPtr();
}

// Each relay held or not as `relays` has it. Returns how many changed.
int SetRelays(CScriptMailbox& mailbox, const std::vector< std::pair< uint32_t, bool > >& relays) {
  int changed = 0;
  for (const auto& [id, held] : relays) {
    if (mailbox.HasMsg(TEditorId(id)) != held) {
      ++changed;
      if (held) {
        mailbox.AddMsg(TEditorId(id));
      } else {
        mailbox.RemoveMsg(TEditorId(id));
      }
    }
  }
  return changed;
}

uint32_t WorldId(const CStateManager& mgr) {
  const CWorld* world = mgr.GetWorld();
  return world != nullptr ? static_cast< uint32_t >(world->IGetWorldAssetId()) : 0;
}

uint32_t AreaMrea(const CStateManager& mgr, int area) {
  const CWorld* world = mgr.GetWorld();
  if (world == nullptr || area < 0 || area >= world->IGetAreaCount()) {
    return 0;
  }
  return static_cast< uint32_t >(world->GetAreaAlways(TAreaId(area)).GetAreaAssetId());
}

const char* FightName() { return sFight >= 0 ? Fights()[sFight].name : "?"; }

// The room back to the save's layers and stored messages, as the save had them.
void GiveBack(Session::Room& room) {
  CScriptLayerManager* layers = gpGameState != nullptr ? WorldLayers(*gpGameState, sSession.World()) : nullptr;
  if (layers != nullptr && HasArea(*layers, room.index)) {
    const uint64_t fight = LayerMask(*layers, room.index);
    SetLayerMask(*layers, room.index, room.saved);
    const int messages = SetRelays(*WorldMailbox(*gpGameState, sSession.World()), room.relays);
    PortLog::Write("[bossfight] %s: area %d (MREA %08X) back to the save's layers %llx (fight %llx) and its %zu "
                   "message(s) (%d changed)\n",
                   FightName(), room.index, room.mrea, Shown(*layers, room.index, room.saved),
                   Shown(*layers, room.index, fight), room.relays.size(), messages);
  }
  sSession.MarkGivenBack(room);
}

// Every fresh room back to the save's, and the session over.
void EndSession(const char* why) {
  if (!sSession.Active()) {
    return;
  }
  for (Session::Room& room : sSession.Rooms()) {
    if (room.fresh) {
      GiveBack(room);
    }
  }
  PortLog::Write("[bossfight] %s: over (%s)\n", FightName(), why);
  sStarter.Stop();
  sSession.End();
  sFight = -1;
}

CEntity* FindScript(CStateManager& mgr, uint32_t editorId) {
  const CObjectList& list = mgr.GetObjectListById(kOL_All);
  for (int i = list.GetFirstObjectIndex(); i != -1; i = list.GetNextObjectIndex(i)) {
    CEntity* ent = const_cast< CEntity* >(list[i]);
    if (ent != nullptr && ent->GetEditorId().Value() == (editorId & 0x3FFFFFFu)) {
      return ent;
    }
  }
  return nullptr;
}

class Game final : public StartGame {
public:
  explicit Game(CStateManager& mgr) : m_mgr(mgr) {}

  bool StartRoomReady() override {
    const CWorld* world = m_mgr.GetWorld();
    if (world == nullptr || m_mgr.GetWantsToQuit() || m_mgr.GetGameState() != CStateManager::kGS_Running ||
        m_mgr.GetPlayer() == nullptr || WorldId(m_mgr) != sSession.World() || sSession.Rooms().empty()) {
      return false;
    }
    const TAreaId current = world->GetCurrentAreaId();
    if (!world->DoesAreaExist(current)) {
      return false;
    }
    const CGameArea& area = world->GetAreaAlways(current);
    const Session::Room& start = sSession.Rooms().front();
    return static_cast< uint32_t >(area.GetAreaAssetId()) == start.mrea && area.IsValidated() && start.fresh;
  }
  void Fire(uint32_t editorId, uint32_t state) override {
    CEntity* ent = FindScript(m_mgr, editorId);
    if (ent == nullptr) {
      PortLog::Write("[bossfight] %s: no object %08X to fire\n", FightName(), editorId);
      return;
    }
    ent->SendScriptMsgs(static_cast< EScriptObjectState >(state), m_mgr, kSM_None);
    PortLog::Write("[bossfight] %s: fired state %u of %08X\n", FightName(), state, editorId);
    // A trigger that deactivates on entry switches itself off when Samus walks in
    // (CScriptTrigger::Touch); fired from here it stayed on, and walking into it later
    // started the fight's intro a second time (Echoes' Spider Guardian and Quadraxis did).
    if (state == kSS_Entered) {
      CScriptTrigger* trigger = TCastToPtr< CScriptTrigger >(ent);
      if (trigger != nullptr && trigger->GetActive() && trigger->x148_26_deactivateOnEntered) {
        const TUniqueId uid = trigger->GetUniqueId();
        m_mgr.SendScriptMsg(uid, m_mgr.GetEditorIdForUniqueId(uid), kSM_Deactivate, kSS_Entered);
        PortLog::Write("[bossfight] %s: trigger %08X deactivated, as on entry\n", FightName(),
                       editorId);
      }
    }
  }
  void Send(uint32_t editorId, uint32_t message) override {
    CEntity* ent = FindScript(m_mgr, editorId);
    if (ent == nullptr) {
      PortLog::Write("[bossfight] %s: no object %08X to send to\n", FightName(), editorId);
      return;
    }
    m_mgr.SendScriptMsgAlways(ent->GetUniqueId(), kInvalidUniqueId, static_cast< EScriptObjectMessage >(message));
    PortLog::Write("[bossfight] %s: sent message %u to %08X\n", FightName(), message, editorId);
  }
  void Teleport(float x, float y, float z) override {
    CPlayer* player = m_mgr.Player();
    if (player == nullptr) {
      return;
    }
    const CVector3f pos(x, y, z);
    CVector3f look = player->GetTransform().GetForward();
    look.SetZ(0.f);
    if (!look.CanBeNormalized()) {
      look = CVector3f(0.f, 1.f, 0.f);
    }
    player->Teleport(CTransform4f::LookAt(pos, pos + look, CVector3f::Up()), m_mgr, true);
  }

private:
  CStateManager& m_mgr;
};

} // namespace

int Count() { return static_cast< int >(Fights().size()); }

const char* Name(int index) { return index >= 0 && index < Count() ? Fights()[index].name : ""; }

const char* Key(int index) { return index >= 0 && index < Count() ? Fights()[index].key : ""; }

int Find(const std::string& arg) {
  for (int i = 0; i < Count(); ++i) {
    if (arg == Fights()[i].key) {
      return i;
    }
  }
  char* end = nullptr;
  const long number = std::strtol(arg.c_str(), &end, 10);
  if (!arg.empty() && end != nullptr && *end == '\0' && number >= 1 && number <= Count()) {
    return static_cast< int >(number - 1);
  }
  return -1;
}

bool Start(int index) {
  if (index < 0 || index >= Count() || gpGameState == nullptr || PortDebug::StateManager() == nullptr) {
    return false;
  }
  // A fight under way gives its rooms back first: this one may share them, or the world.
  EndSession("another fight starts");
  const Fight& fight = Fights()[index];
  sFight = index;
  sSession.Begin(fight.world, fight.areas);
  sStarter.Begin(fight.start, fight.settle);
  PortDebug::RequestWorldTeleport(fight.world, fight.areas.front());
  PortLog::Write("[bossfight] %s: warping to world %08X MREA %08X\n", fight.name, fight.world, fight.areas.front());
  return true;
}

std::string Status() {
  if (!sSession.Active()) {
    return "no boss fight";
  }
  int fresh = 0;
  int back = 0;
  for (const Session::Room& room : sSession.Rooms()) {
    fresh += room.fresh ? 1 : 0;
    back += room.done ? 1 : 0;
  }
  char line[256];
  std::snprintf(line, sizeof(line), "%s: %s, %d room(s) with the fight's layers, %d given back", FightName(),
                sStarter.Running() ? (sSession.Arrived() ? "starting" : "warping") : "under way", fresh, back);
  return line;
}

void AreaReadsLayers(CStateManager& mgr, int area) {
  if (!sSession.Active() || gpGameState == nullptr) {
    return;
  }
  const uint32_t world = WorldId(mgr);
  if (world == 0) {
    return;
  }
  if (sSession.Arrived() && world != sSession.World()) {
    EndSession("the player left the world");
    return;
  }
  const uint32_t mrea = AreaMrea(mgr, area);
  if (!sSession.WantsFresh(world, mrea)) {
    return;
  }
  CScriptLayerManager* layers = WorldLayers(*gpGameState, world);
  uint64_t defaults = 0;
  if (layers == nullptr || !HasArea(*layers, area) || !DefaultBits(world, area, defaults)) {
    return;
  }
  const uint64_t saved = LayerMask(*layers, area);
  SetLayerMask(*layers, area, defaults);
  Session::Room* room = sSession.MarkFresh(world, mrea, area, saved);
  int held = 0;
  if (room != nullptr) {
    for (uint32_t relay : AreaRelays(world, area)) {
      room->relays.emplace_back(relay, WorldMailbox(*gpGameState, world)->HasMsg(TEditorId(relay)));
      held += room->relays.back().second ? 1 : 0;
    }
  }
  PortLog::Write("[bossfight] %s: area %d (MREA %08X) loads with the new-game layers %llx (save %llx), without the "
                 "save's %d stored message(s)\n",
                 FightName(), area, mrea, Shown(*layers, area, defaults), Shown(*layers, area, saved), held);
}

bool SkipsMailbox(CStateManager& mgr, int area) {
  return sSession.Active() && sSession.SkipsMailbox(WorldId(mgr), AreaMrea(mgr, area));
}

void AreaLoaded(CStateManager& mgr, int area) {
  if (sSession.Active()) {
    sSession.NoteLoaded(WorldId(mgr), AreaMrea(mgr, area));
  }
}

void AreaUnloads(CStateManager& mgr, int area) {
  if (!sSession.Active() || gpGameState == nullptr || sStarter.Running()) {
    return;
  }
  const uint32_t world = WorldId(mgr);
  Session::Room* room = sSession.Find(world, AreaMrea(mgr, area));
  if (room == nullptr || !room->fresh) {
    return;
  }
  GiveBack(*room);
  if (sSession.AllGivenBack()) {
    PortLog::Write("[bossfight] %s: over (every room given back)\n", FightName());
    sSession.End();
    sFight = -1;
  }
}

void Tick(CStateManager& mgr, float dt) {
  if (!sStarter.Running() || mgr.GetGameState() != CStateManager::kGS_Running || mgr.GetWantsToQuit()) {
    return;
  }
  Game game(mgr);
  if (sStarter.Tick(dt, game, sSession.StartLoads())) {
    return;
  }
  if (sStarter.GaveUp()) {
    PortLog::Write("[bossfight] %s: the start room never became ready\n", FightName());
    if (!sSession.Arrived()) {
      sSession.End();
      sFight = -1;
    }
    return;
  }
  PortLog::Write("[bossfight] %s: started\n", FightName());
}

void GameStateReplaced() {
  if (sSession.Active()) {
    // Its layers are the new state's own: nothing to give back.
    PortLog::Write("[bossfight] %s: over (a new game state)\n", FightName());
    sStarter.Stop();
    sSession.End();
    sFight = -1;
  }
}

SaveScope::SaveScope(CGameState& state) : m_state(&state) {
  if (!sSession.Active()) {
    return;
  }
  CScriptLayerManager* layers = WorldLayers(state, sSession.World());
  if (layers == nullptr) {
    return;
  }
  for (const Session::Room& room : sSession.Rooms()) {
    if (room.fresh && HasArea(*layers, room.index)) {
      m_live.emplace_back(room.index, LayerMask(*layers, room.index));
      SetLayerMask(*layers, room.index, room.saved);
      CScriptMailbox& mailbox = *WorldMailbox(state, sSession.World());
      for (const auto& [id, held] : room.relays) {
        m_liveRelays.emplace_back(id, mailbox.HasMsg(TEditorId(id)));
      }
      SetRelays(mailbox, room.relays);
    }
  }
}

SaveScope::~SaveScope() {
  if (m_live.empty()) {
    return;
  }
  CScriptLayerManager* layers = WorldLayers(*m_state, sSession.World());
  if (layers == nullptr) {
    return;
  }
  for (const auto& [area, bits] : m_live) {
    SetLayerMask(*layers, area, bits);
  }
  SetRelays(*WorldMailbox(*m_state, sSession.World()), m_liveRelays);
}

} // namespace PortBossFight
