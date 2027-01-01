#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

// The GameCube memory RetroAchievements' conditions read, made from the port's own objects.
//
// The set's conditions are evaluated by rcheevos against the console's addresses. The port keeps
// the game in native structures, so each frame Write lays out, big-endian, the ones the
// conditions go through: the retail globals at the disc's own addresses, and the objects they
// point to in an arena past the retail data. Nothing here knows an achievement.
//
// Offsets are the field names' (x8cc_nextAreaId is at 0x8cc) and the globals decomp/config's.
// Filled from the game by port_guest_memory.cpp.

namespace PortGuestMemory {

// Where a disc has them.
struct Layout {
  uint32_t gameState;    // the pointer to CGameState the conditions use (CGameGlobalObjects)
  uint32_t stateManager; // CStateManager itself
  uint32_t actorShift;   // how much later than their names say the fields past CActor are
};
// Null for a disc whose layout isn't known here. `id` is the disc's first eight bytes.
inline const Layout* FindLayout(const std::array< uint8_t, 8 >& id) {
  static constexpr Layout kUsa0 = {0x4578cc, 0x45a1a8, 0};
  static constexpr Layout kUsa2 = {0x45892c, 0x45b208, 0x10};
  if (std::memcmp(id.data(), "GM8E", 4) != 0) {
    return nullptr;
  }
  return id[7] == 0 ? &kUsa0 : id[7] == 2 ? &kUsa2 : nullptr;
}

struct MapInfo {
  std::vector< bool > visited; // rooms
  bool station = false;
};
struct World {
  uint32_t id = 0;
  int32_t area = 0;
  MapInfo map;
};
struct Layers {
  int32_t count = 0;
  uint64_t bits = 0;
};
struct Item {
  int32_t amount = 0;
  int32_t capacity = 0;
};
struct Scan {
  uint32_t id = 0;
  float time = 0.f;
};
struct PlayerState {
  bool alive = false;
  uint32_t enabledItems = 0;
  int32_t beam = 0;
  float health = 0.f;
  float resistance = 0.f;
  int32_t visor = 0;
  int32_t nextVisor = 0;
  float visorFactor = 0.f;
  int32_t suit = 0;
  std::vector< Item > items; // 41
  std::vector< Scan > scans;
  int32_t scanned = 0; // the scan rate's two halves
  int32_t scansTotal = 0;
};
struct Field {
  uint32_t offset = 0; // as the port's field name says
  uint32_t value = 0;  // the raw bits
  uint8_t size = 4;    // 2 or 4
};
struct Entity {
  uint32_t index = 0; // in the object list, of 1024
  bool active = false;
  std::vector< Field > fields; // past CActor
};

// What the game holds now. `player` and `world` only tell one object from the next.
struct Snapshot {
  bool hasGame = false;
  uint32_t gameWorld = 0;
  double playTime = 0.0;
  bool hardMode = false;
  std::vector< World > worlds;
  PlayerState state;

  bool running = false; // there's a CStateManager
  const void* player = nullptr;
  const void* world = nullptr;
  uint32_t worldId = 0;
  int32_t area = 0;
  float escape = 0.f;
  uint16_t boss = 0xffff;
  uint32_t bossName = 0;
  uint32_t cineCameras = 0;
  std::vector< uint32_t > mailbox;
  MapInfo map;
  std::vector< Layers > layers;
  std::vector< Entity > entities;
};

class Ram {
public:
  static constexpr uint32_t kSize = 0x1800000;

  Ram() : mBytes(kSize), mKnown((kSize - kArena) / 2) {}

  void SetDisc(const std::array< uint8_t, 8 >& id) {
    std::memcpy(mBytes.data(), id.data(), id.size());
    mLayout = FindLayout(id);
  }
  bool Supported() const { return mLayout != nullptr; }
  // The first address read inside one of the objects that Write has nothing for, 0 for none. A
  // condition that reads one can't be trusted: the set changed since this was written.
  uint32_t Unknown() const { return mUnknown; }

  // rcheevos' read_memory: physical addresses. How many bytes there are, 0 outside the memory.
  uint32_t Read(uint32_t address, uint8_t* out, uint32_t size) {
    if (address >= kSize || size > kSize - address) {
      return 0;
    }
    std::memcpy(out, &mBytes[address], size);
    if (address >= kArena) {
      for (uint32_t i = 0; i < size; ++i) {
        if (!mKnown[(address + i - kArena) / 2] && mUnknown == 0) {
          mUnknown = address;
        }
      }
    }
    return size;
  }

  void Write(const Snapshot& now) {
    if (mLayout == nullptr) {
      return;
    }
    const uint32_t game = kGame;
    U32(mLayout->gameState, now.hasGame ? Pointer(game) : 0);
    if (now.hasGame) {
      U32(game + 0x84, now.gameWorld);
      U32(game + 0x8c, static_cast< uint32_t >(now.worlds.size()));
      U32(game + 0x90, static_cast< uint32_t >(now.worlds.size()));
      U32(game + 0x94, Pointer(kWorlds));
      Double(game + 0xa0, now.playTime);
      U32(game + 0x228, now.hardMode ? 0x80000000u : 0);
      for (size_t i = 0; i < now.worlds.size() && i < kMaxWorlds; ++i) {
        const uint32_t at = kWorlds + static_cast< uint32_t >(i) * 0x18;
        const uint32_t map = kWorldMaps + static_cast< uint32_t >(i) * 0x200;
        U32(at, now.worlds[i].id);
        U32(at + 4, static_cast< uint32_t >(now.worlds[i].area));
        U32(at + 0xc, Pointer(map));
        Map(map, now.worlds[i].map);
      }
      Player(now.state);
    }

    const uint32_t mgr = mLayout->stateManager;
    U32(mgr + 0x810, now.running ? Pointer(kObjects) : 0);
    U32(mgr + 0x84c, Object(now.running ? now.player : nullptr, mPlayer, kPlayers));
    const uint32_t world = Object(now.running ? now.world : nullptr, mWorld, kWorldObjects);
    U32(mgr + 0x850, world);
    if (world != 0) {
      U32((world & 0x7fffffff) + 8, now.worldId);
    }
    U32(mgr + 0x870, now.running ? Pointer(kCameras) : 0);
    U32(kCameras + 8, now.cineCameras);
    // CStateManager shares it with CGameState, which has it before there's a world.
    U32(mgr + 0x8b8, now.hasGame ? Pointer(kStateRef) : 0);
    U32(kStateRef, Pointer(kState));
    U32(mgr + 0x8bc, now.running ? Pointer(kMailboxRef) : 0);
    U32(kMailboxRef, Pointer(kMailbox));
    U32(kMailbox - 4, 0); // what "the last relay" is with none
    U32(kMailbox, static_cast< uint32_t >(now.mailbox.size()));
    for (size_t i = 0; i < 512; ++i) {
      U32(kMailbox + 4 + static_cast< uint32_t >(i) * 4, i < now.mailbox.size() ? now.mailbox[i] : 0);
    }
    U32(mgr + 0x8c0, now.running ? Pointer(kMap) : 0);
    Map(kMap, now.map);
    U32(mgr + 0x8c8, now.running ? Pointer(kLayersRef) : 0);
    U32(kLayersRef, Pointer(kLayerManager));
    U32(kLayerManager + 4, static_cast< uint32_t >(now.layers.size()));
    U32(kLayerManager + 8, static_cast< uint32_t >(now.layers.size()));
    U32(kLayerManager + 0xc, Pointer(kLayers));
    for (uint32_t i = 0; i < kMaxAreas; ++i) {
      const Layers layers = i < now.layers.size() ? now.layers[i] : Layers();
      U32(kLayers + i * 0x10, static_cast< uint32_t >(layers.count));
      U32(kLayers + i * 0x10 + 8, static_cast< uint32_t >(layers.bits >> 32));
      U32(kLayers + i * 0x10 + 0xc, static_cast< uint32_t >(layers.bits));
    }
    U32(mgr + 0x8cc, now.running ? static_cast< uint32_t >(now.area) : 0);
    Float(mgr + 0xf0c, now.running ? now.escape : 0.f);
    U16(mgr + 0xf18, now.running ? now.boss : 0xffff);
    U32(mgr + 0xf20, now.running ? now.bossName : 0);
    Entities(now);
  }

private:
  // The arena. Objects have fixed places; a player or a world has two, so a new one has another
  // address than the last, as a new allocation would.
  static constexpr uint32_t kArena = 0xc00000;
  static constexpr uint32_t kPlayers = 0xc00000;
  static constexpr uint32_t kWorldObjects = 0xc00200;
  static constexpr uint32_t kStateRef = 0xc00400;
  static constexpr uint32_t kMailboxRef = 0xc00410;
  static constexpr uint32_t kLayersRef = 0xc00430;
  static constexpr uint32_t kLayerManager = 0xc00440;
  static constexpr uint32_t kCameras = 0xc00480;
  static constexpr uint32_t kMap = 0xc00500; // the reference, the object, the bits
  static constexpr uint32_t kGame = 0xc00800;
  static constexpr uint32_t kState = 0xc01000;
  static constexpr uint32_t kScans = 0xc02000;
  static constexpr uint32_t kMaxScans = 0x1000;
  static constexpr uint32_t kMailbox = 0xc0c000;
  static constexpr uint32_t kLayers = 0xc0d000;
  static constexpr uint32_t kMaxAreas = 0x100;
  static constexpr uint32_t kWorlds = 0xc0f000;
  static constexpr uint32_t kMaxWorlds = 64;
  static constexpr uint32_t kWorldMaps = 0xc10000;
  static constexpr uint32_t kObjects = 0xc20000;
  static constexpr uint32_t kEntities = 0xc30000;
  static constexpr uint32_t kEntitySize = 0x1000;

  struct Slot {
    const void* object = nullptr;
    uint32_t which = 0;
  };

  static uint32_t Pointer(uint32_t address) { return address | 0x80000000u; }

  uint32_t Object(const void* object, Slot& slot, uint32_t base) {
    if (object == nullptr) {
      return 0; // the next one is new, wherever it is
    }
    if (object != slot.object) {
      slot.object = object;
      slot.which ^= 1;
    }
    return Pointer(base + slot.which * 0x100);
  }

  void Bytes(uint32_t address, uint64_t value, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i) {
      mBytes[address + i] = static_cast< uint8_t >(value >> (8 * (size - 1 - i)));
      if (address >= kArena) {
        mKnown[(address + i - kArena) / 2] = true;
      }
    }
  }
  void U16(uint32_t address, uint16_t value) { Bytes(address, value, 2); }
  void U32(uint32_t address, uint32_t value) { Bytes(address, value, 4); }
  void Float(uint32_t address, float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    U32(address, bits);
  }
  void Double(uint32_t address, double value) {
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    Bytes(address, bits, 8);
  }

  // A reference to a CMapWorldInfo at `at`, the object at +0x10 and its bits at +0x60.
  void Map(uint32_t at, const MapInfo& map) {
    const uint32_t object = at + 0x10;
    const uint32_t bits = at + 0x60;
    constexpr uint32_t kWords = 0x40;
    U32(at, Pointer(object));
    U32(object, static_cast< uint32_t >(map.visited.size()));
    U32(object + 0x10, Pointer(bits));
    Bytes(object + 0x38, map.station ? 1 : 0, 1);
    for (uint32_t word = 0; word < kWords; ++word) {
      uint32_t value = 0;
      for (uint32_t bit = 0; bit < 32; ++bit) {
        const size_t i = word * 32 + bit;
        value |= i < map.visited.size() && map.visited[i] ? 1u << bit : 0u;
      }
      U32(bits + word * 4, value);
    }
  }

  void Player(const PlayerState& state) {
    const uint32_t at = kState;
    U32(at, state.alive ? 0x80000000u : 0);
    U32(at + 4, state.enabledItems);
    U32(at + 8, static_cast< uint32_t >(state.beam));
    Float(at + 0xc, state.health);
    Float(at + 0x10, state.resistance);
    U32(at + 0x14, static_cast< uint32_t >(state.visor));
    U32(at + 0x18, static_cast< uint32_t >(state.nextVisor));
    Float(at + 0x1c, state.visorFactor);
    U32(at + 0x20, static_cast< uint32_t >(state.suit));
    U32(at + 0x24, static_cast< uint32_t >(state.items.size()));
    for (uint32_t i = 0; i < 41; ++i) {
      const Item item = i < state.items.size() ? state.items[i] : Item();
      U32(at + 0x28 + i * 8, static_cast< uint32_t >(item.amount));
      U32(at + 0x2c + i * 8, static_cast< uint32_t >(item.capacity));
    }
    U32(at + 0x174, static_cast< uint32_t >(state.scans.size()));
    U32(at + 0x178, static_cast< uint32_t >(state.scans.size()));
    // Before the scans are set up there's no buffer.
    U32(at + 0x17c, state.scans.empty() ? 0 : Pointer(kScans));
    const uint32_t scans = std::min(static_cast< uint32_t >(state.scans.size()), kMaxScans);
    const uint32_t most = std::max(scans, mScans);
    mScans = scans;
    for (uint32_t i = 0; i < most; ++i) {
      const bool there = i < scans;
      U32(kScans + i * 8, there ? state.scans[i].id : 0);
      Float(kScans + i * 8 + 4, there ? state.scans[i].time : 0.f);
    }
    U32(at + 0x180, static_cast< uint32_t >(state.scanned));
    U32(at + 0x184, static_cast< uint32_t >(state.scansTotal));
  }

  void Entities(const Snapshot& now) {
    if (!mListMade) {
      mListMade = true;
      for (uint32_t i = 0; i < 1024; ++i) {
        U32(kObjects + 4 + i * 8, 0);
      }
    }
    for (const uint32_t index : mListed) {
      U32(kObjects + 4 + index * 8, 0);
    }
    mListed.clear();
    if (!now.running) {
      return;
    }
    for (const Entity& entity : now.entities) {
      const uint32_t index = entity.index & 0x3ff;
      const uint32_t at = kEntities + index * kEntitySize;
      mListed.push_back(index);
      U32(kObjects + 4 + index * 8, Pointer(at));
      U32(at + 0x30, entity.active ? 0x80000000u : 0);
      for (const Field& field : entity.fields) {
        Bytes(at + field.offset + mLayout->actorShift, field.value, field.size);
      }
    }
  }

  std::vector< uint8_t > mBytes;
  std::vector< bool > mKnown; // the arena's halfwords Write has filled
  const Layout* mLayout = nullptr;
  uint32_t mUnknown = 0;
  Slot mPlayer;
  Slot mWorld;
  uint32_t mScans = kMaxScans; // written last time
  bool mListMade = false;
  std::vector< uint32_t > mListed;
};

// Reads the game as it is now. `lastBoss` is the boss of the frame before, whose fields the
// conditions still read as it falls. Main thread (port_guest_memory.cpp).
void Capture(Snapshot& out, uint16_t lastBoss);

} // namespace PortGuestMemory
