// The game's objects as port_guest_memory.h lays them out.
#include "port_guest_memory.h"

#include "MetroidPrime/CMapWorldInfo.hpp"
#include "MetroidPrime/CScriptLayerManager.hpp"
#include "MetroidPrime/CScriptMailbox.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/CWorld.hpp"
#include "MetroidPrime/Cameras/CCameraManager.hpp"
#include "MetroidPrime/Enemies/CFlaahgra.hpp"
#include "MetroidPrime/Enemies/CMetroidPrimeStage2.hpp"
#include "MetroidPrime/Enemies/CNewIntroBoss.hpp"
#include "MetroidPrime/Enemies/COmegaPirate.hpp"
#include "MetroidPrime/Enemies/CPatterned.hpp"
#include "MetroidPrime/Enemies/CRidley.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/Player/CWorldState.hpp"
#include "MetroidPrime/TCastTo.hpp"
#include "port_debug.h"

#include <algorithm>

// A friend of the classes whose fields have no accessor.
struct PortGuestAccess {
  static uint32_t Bits(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
  }

  static void Map(const CMapWorldInfo& from, PortGuestMemory::MapInfo& to) {
    to.station = from.mMapStationUsed;
    to.visited.resize(static_cast< size_t >(from.mVisitedAreas.size()));
    for (int i = 0; i < from.mVisitedAreas.size(); ++i) {
      to.visited[static_cast< size_t >(i)] = from.mVisitedAreas[i];
    }
  }

  static void Player(const CPlayerState& from, PortGuestMemory::PlayerState& to) {
    to.alive = from.x0_24_alive;
    to.enabledItems = from.x4_enabledItems;
    to.beam = from.x8_currentBeam;
    to.health = from.xc_health.GetHP();
    to.resistance = from.xc_health.GetKnockBackResistance();
    to.visor = from.x14_currentVisor;
    to.nextVisor = from.x18_transitioningVisor;
    to.visorFactor = from.x1c_visorTransitionFactor;
    to.suit = from.x20_currentSuit;
    to.items.clear();
    for (int i = 0; i < from.x24_powerups.size(); ++i) {
      to.items.push_back({from.x24_powerups[i].x0_amount, from.x24_powerups[i].x4_capacity});
    }
    to.scans.clear();
    for (int i = 0; i < from.x170_scanTimes.size(); ++i) {
      to.scans.push_back({static_cast< uint32_t >(from.x170_scanTimes[i].first), from.x170_scanTimes[i].second});
    }
    to.scanned = from.x180_scanCompletionRateFirst;
    to.scansTotal = from.x184_scanCompletionRateSecond;
  }

  static void Game(CGameState& from, PortGuestMemory::Snapshot& to) {
    to.gameWorld = static_cast< uint32_t >(from.x84_mlvlId);
    to.playTime = from.xa0_playTime;
    to.hardMode = from.x228_24_hardMode;
    to.worlds.clear();
    for (int i = 0; i < from.x88_worldStates.size(); ++i) {
      const CWorldState& state = from.x88_worldStates[i];
      PortGuestMemory::World world;
      world.id = static_cast< uint32_t >(state.GetWorldAssetId());
      world.area = state.GetCurrentArea().Value();
      const rstl::rc_ptr< CMapWorldInfo > map = state.GetMapWorldInfo();
      if (map.GetPtr() != nullptr) {
        Map(*map, world.map);
      }
      to.worlds.push_back(world);
    }
    // By id, as CMemoryCard lists them and so a game loaded or started has them; the state made at
    // boot can have the disc's order.
    std::sort(to.worlds.begin(), to.worlds.end(),
              [](const PortGuestMemory::World& a, const PortGuestMemory::World& b) { return a.id < b.id; });
  }

  // The fields the conditions read of a boss. One a boss doesn't have is 0: the conditions check
  // its kind first.
  static void Boss(const CEntity& entity, PortGuestMemory::Entity& to) {
    float faintToSmall = 0.f, firing = 0.f, attack = 0.f, faint = 0.f;
    uint32_t visorPhase = 0, healed = 0, stage = 0, ridley = 0;
    uint16_t projectile = 0xffff, mirror = 0xffff;
    float health = 0.f;
    uint32_t kind = 0xffffffff;
    if (const CPatterned* patterned = TCastToConstPtr< CPatterned >(entity)) {
      kind = static_cast< uint32_t >(patterned->GetCharacterType());
      health = static_cast< const CAi* >(patterned)->x258_healthInfo.GetHP();
      switch (patterned->GetCharacterType()) {
      case CPatterned::kC_NewIntroBoss: {
        const CNewIntroBoss& boss = static_cast< const CNewIntroBoss& >(*patterned);
        firing = boss.x628_firingTime;
        attack = boss.x63c_attackTime;
        projectile = boss.x676_curProjectile.value;
        break;
      }
      case CPatterned::kC_Flaahgra: {
        const CFlaahgra& boss = static_cast< const CFlaahgra& >(*patterned);
        faintToSmall = boss.x56c_data.GetFaintToSmallHP();
        mirror = boss.x77c_targetMirrorWaypointId.value;
        faint = boss.x7d4_faintTime;
        break;
      }
      case CPatterned::kC_MetroidPrimeStage2:
        visorPhase =
            static_cast< uint32_t >(static_cast< const CMetroidPrimeStage2& >(*patterned).x6dc_currentVisorPhase);
        break;
      case CPatterned::kC_ElitePirate:
        // The Omega Pirate has the same kind, but says it isn't one.
        if (!static_cast< const CElitePirate* >(patterned)->IsElitePirate()) {
          healed = static_cast< const COmegaPirate* >(patterned)->xb4c_armorPiecesHealed;
        }
        break;
      case CPatterned::kC_Ridley: {
        const CRidley& boss = static_cast< const CRidley& >(*patterned);
        stage = static_cast< uint32_t >(boss.xc64_aiStage);
        ridley = boss.xc74_;
        break;
      }
      default:
        break;
      }
    }
    to.fields = {{0x258, Bits(health)},     {0x34c, kind},          {0x578, Bits(faintToSmall)}, {0x628, Bits(firing)},
                 {0x63c, Bits(attack)},     {0x676, projectile, 2}, {0x6dc, visorPhase},         {0x77c, mirror, 2},
                 {0x7d4, Bits(faint)},      {0xb4c, healed},        {0xc64, stage},              {0xc74, ridley}};
  }

  // The object, and Flaahgra's mirror waypoint with it.
  static void Entity(const CStateManager& mgr, TUniqueId id, PortGuestMemory::Snapshot& to) {
    const CEntity* entity = id.value != 0xffff ? mgr.GetObjectById(id) : nullptr;
    if (entity == nullptr) {
      return;
    }
    for (const PortGuestMemory::Entity& known : to.entities) {
      if (known.index == id.Value()) {
        return;
      }
    }
    PortGuestMemory::Entity out;
    out.index = id.Value();
    out.active = entity->GetActive();
    Boss(*entity, out);
    to.entities.push_back(out);
    const CPatterned* patterned = TCastToConstPtr< CPatterned >(*entity);
    if (patterned != nullptr && patterned->GetCharacterType() == CPatterned::kC_Flaahgra) {
      Entity(mgr, static_cast< const CFlaahgra* >(patterned)->x77c_targetMirrorWaypointId, to);
    }
  }

  static void Manager(CStateManager& mgr, PortGuestMemory::Snapshot& to) {
    to.player = mgr.GetPlayer();
    to.world = mgr.GetWorld();
    to.worldId = to.world != nullptr ? static_cast< uint32_t >(mgr.GetWorld()->IGetWorldAssetId()) : 0;
    to.area = mgr.GetNextAreaId().Value();
    to.escape = mgr.GetEscapeSequenceTimer();
    to.boss = mgr.GetBossId().value;
    to.bossName = mgr.GetBossStringIdx();
    if (const CCameraManager* cameras = mgr.GetCameraManager()) {
      to.cineCameras = static_cast< uint32_t >(cameras->x4_cineCameras.size());
    }
    if (const CScriptMailbox* mailbox = mgr.GetMailbox()) {
      for (int i = 0; i < mailbox->x0_relays.size(); ++i) {
        to.mailbox.push_back(mailbox->x0_relays[i].value);
      }
    }
    if (const CMapWorldInfo* map = mgr.MapWorldInfo()) {
      Map(*map, to.map);
    }
    if (const CScriptLayerManager* layers = mgr.WorldLayerState().GetPtr()) {
      const rstl::vector< CWorldLayers::Area >& areas = layers->GetAreaLayers();
      for (int i = 0; i < areas.size(); ++i) {
        to.layers.push_back({areas[i].m_layerCount, areas[i].m_layerBits});
      }
    }
    if (const CPlayerState* state = mgr.GetPlayerState()) {
      Player(*state, to.state);
    }
  }
};

namespace PortGuestMemory {

void Capture(Snapshot& out, uint16_t lastBoss) {
  out = Snapshot();
  if (gpGameState != nullptr) {
    out.hasGame = true;
    PortGuestAccess::Game(*gpGameState, out);
    if (const CPlayerState* state = gpGameState->GetPlayerState().GetPtr()) {
      PortGuestAccess::Player(*state, out.state);
    }
  }
  CStateManager* mgr = PortDebug::StateManager();
  if (mgr == nullptr) {
    return;
  }
  out.running = true;
  PortGuestAccess::Manager(*mgr, out);
  PortGuestAccess::Entity(*mgr, mgr->GetBossId(), out);
  TUniqueId last;
  last.value = lastBoss;
  PortGuestAccess::Entity(*mgr, last, out);
}

} // namespace PortGuestMemory
