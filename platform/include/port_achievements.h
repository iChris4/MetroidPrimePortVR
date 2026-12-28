#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

// Achievements (F1 > Achievements, setting `achievements`), kept on this PC in
// achievements.txt in the user folder. Logged in to RetroAchievements, they also go to that
// account (port_retroach.h): each is one of its GameCube set's, with names of our own here.
//
// Items count from the game's own pickups (CScriptPickup), so the cheats and the console's `give`
// never earn one. The rest are changes seen from one frame in play to the next, from the frame
// after a load on, so what a save holds doesn't either. The Tracker and the Watcher are pure so
// they can be tested without the game; the glue in port_achievements.cpp feeds them.
//
// What earns each follows PrimeRecomp's runtime/hle/achievements.c (MIT, see
// packaging/licenses/primerecomp-MIT.txt).

class CPlayerState;

namespace PortAchievements {

// CPlayerState::EItemType, checked in port_achievements.cpp.
enum EItem {
  kItem_None = -1,
  kItem_Missiles = 4,
  kItem_IceBeam = 1,
  kItem_WaveBeam = 2,
  kItem_PlasmaBeam = 3,
  kItem_MorphBallBombs = 6,
  kItem_PowerBombs = 7,
  kItem_Flamethrower = 8,
  kItem_ThermalVisor = 9,
  kItem_ChargeBeam = 10,
  kItem_SuperMissile = 11,
  kItem_GrappleBeam = 12,
  kItem_XRayVisor = 13,
  kItem_IceSpreader = 14,
  kItem_SpaceJumpBoots = 15,
  kItem_MorphBall = 16,
  kItem_BoostBall = 18,
  kItem_SpiderBall = 19,
  kItem_GravitySuit = 21,
  kItem_VariaSuit = 22,
  kItem_PhazonSuit = 23,
  kItem_Wavebuster = 28,
  kItem_Nature = 36,
};

enum EKind {
  kKind_Item,      // `item` picked up
  kKind_ItemHard,  // ... in Hard mode
  kKind_After,     // ... with `other` already held
  kKind_Before,    // ... with `other` not held yet
  kKind_Artifacts, // the 12th Chozo Artifact
  kKind_Percent,   // the item percentage reaches `item`
  kKind_Event,     // `item` is an EEvent
  kKind_EventHard, // ... in Hard mode
};

enum EEvent {
  kEvent_Queen,
  kEvent_Escape,
  kEvent_EscapeFast,
  kEvent_HiveTotem,
  kEvent_ThardusCold,
  kEvent_Ridley,
  kEvent_Prime,
  kEvent_FastFinish,
  kEvent_QueenQuick,
  kEvent_FlaahgraMirrors,
  kEvent_OmegaArmor,
  kEvent_RidleyClean,
  kEvent_EssenceQuick,
  kEvent_MapFrigate,
  kEvent_MapChozo,
  kEvent_MapPhendrana,
  kEvent_MapMines,
  kEvent_RoomsTallon,
  kEvent_RoomsChozo,
  kEvent_RoomsMagmoor,
  kEvent_RoomsPhendrana,
  kEvent_RoomsMines,
  kEvent_Scans25,
  kEvent_Scans50,
  kEvent_Scans100,
  kEvent_Research,
  kEvent_Count
};

struct Achievement {
  const char* id; // in achievements.txt: never change one
  const char* name;
  const char* description;
  uint32_t set; // its id in RetroAchievements' set
  EKind kind;
  int item;
  int other;
};

inline constexpr std::array< Achievement, 62 > kList = {{
    {"morph_ball", "Small Spaces", "Find the Morph Ball.", 437019, kKind_Item, kItem_MorphBall, kItem_None},
    {"charge_beam", "Hold Fire", "Find the Charge Beam.", 410522, kKind_Item, kItem_ChargeBeam, kItem_None},
    {"morph_ball_bombs", "Rolling Thunder", "Find the Morph Ball Bombs.", 403541, kKind_Item, kItem_MorphBallBombs, kItem_None},
    {"varia_suit", "Heatproof", "Find the Varia Suit.", 432198, kKind_Item, kItem_VariaSuit, kItem_None},
    {"boost_ball", "Half-Pipe", "Find the Boost Ball.", 410524, kKind_Item, kItem_BoostBall, kItem_None},
    {"space_jump", "Second Wind", "Find the Space Jump Boots.", 403542, kKind_Item, kItem_SpaceJumpBoots, kItem_None},
    {"wave_beam", "Live Wire", "Find the Wave Beam.", 437020, kKind_Item, kItem_WaveBeam, kItem_None},
    {"super_missile", "Five at Once", "Find the Super Missile.", 410525, kKind_Item, kItem_SuperMissile, kItem_None},
    {"thermal_visor", "Warm Bodies", "Find the Thermal Visor.", 403543, kKind_Item, kItem_ThermalVisor, kItem_None},
    {"spider_ball", "On the Rails", "Find the Spider Ball.", 432199, kKind_Item, kItem_SpiderBall, kItem_None},
    {"ice_beam", "Below Zero", "Find the Ice Beam.", 410526, kKind_Item, kItem_IceBeam, kItem_None},
    {"gravity_suit", "Dry Land", "Find the Gravity Suit.", 403544, kKind_Item, kItem_GravitySuit, kItem_None},
    {"power_bombs", "Stand Back", "Find the Power Bombs.", 437021, kKind_Item, kItem_PowerBombs, kItem_None},
    {"grapple_beam", "Hanging On", "Find the Grapple Beam.", 410527, kKind_Item, kItem_GrappleBeam, kItem_None},
    {"xray_visor", "Nothing Hidden", "Find the X-Ray Visor.", 403545, kKind_Item, kItem_XRayVisor, kItem_None},
    {"plasma_beam", "Melting Point", "Find the Plasma Beam.", 432200, kKind_Item, kItem_PlasmaBeam, kItem_None},
    {"phazon_suit", "Corrupted", "Find the Phazon Suit.", 410528, kKind_Item, kItem_PhazonSuit, kItem_None},
    {"wavebuster", "Lightning Rod", "Find the Wavebuster.", 403546, kKind_Item, kItem_Wavebuster, kItem_None},
    {"ice_spreader", "Black Ice", "Find the Ice Spreader.", 437025, kKind_Item, kItem_IceSpreader, kItem_None},
    {"flamethrower", "Slow Burn", "Find the Flamethrower.", 410533, kKind_Item, kItem_Flamethrower, kItem_None},
    {"artifacts", "Key to the Crater", "Find all 12 Chozo Artifacts.", 431406, kKind_Artifacts, kItem_None, kItem_None},
    {"charge_after_thermal", "Better Late", "Find the Charge Beam with the Thermal Visor already in hand.", 437028, kKind_After, kItem_ChargeBeam, kItem_ThermalVisor},
    {"space_jump_before_boost", "Out of Order", "Find the Space Jump Boots before the Boost Ball.", 410523, kKind_Before, kItem_SpaceJumpBoots, kItem_BoostBall},
    {"nature_before_super", "Early Harvest", "Find the Artifact of Nature before the Super Missile.", 447128, kKind_Before, kItem_Nature, kItem_SuperMissile},
    {"hard_bombs", "Hard: Rolling Thunder", "Find the Morph Ball Bombs in Hard mode.", 106438, kKind_ItemHard, kItem_MorphBallBombs, kItem_None},
    {"hard_varia", "Hard: Heatproof", "Find the Varia Suit in Hard mode.", 437024, kKind_ItemHard, kItem_VariaSuit, kItem_None},
    {"hard_wave", "Hard: Live Wire", "Find the Wave Beam in Hard mode.", 410531, kKind_ItemHard, kItem_WaveBeam, kItem_None},
    {"hard_spider", "Hard: On the Rails", "Find the Spider Ball in Hard mode.", 111504, kKind_ItemHard, kItem_SpiderBall, kItem_None},
    {"hard_phazon", "Hard: Corrupted", "Find the Phazon Suit in Hard mode.", 432202, kKind_ItemHard, kItem_PhazonSuit, kItem_None},
    {"items_25", "Packing Light", "Reach 25% of the items.", 437026, kKind_Percent, 25, kItem_None},
    {"items_50", "Getting Heavy", "Reach 50% of the items.", 410530, kKind_Percent, 50, kItem_None},
    {"items_100", "Not One Missed", "Reach 100% of the items.", 403551, kKind_Percent, 100, kItem_None},
    {"queen", "Long Live the Queen", "Defeat the Parasite Queen.", 403538, kKind_Event, kEvent_Queen, kItem_None},
    {"escape", "Soft Landing", "Escape the Frigate Orpheon.", 403539, kKind_Event, kEvent_Escape, kItem_None},
    {"hive_totem", "Nest Cleared", "Defeat the Hive Mecha and find the Missile Launcher.", 403540, kKind_Event, kEvent_HiveTotem, kItem_None},
    {"ridley", "Clipped Wings", "Defeat Meta Ridley and enter the Impact Crater.", 403547, kKind_Event, kEvent_Ridley, kItem_None},
    {"prime", "Planet Saved", "Defeat Metroid Prime.", 437022, kKind_Event, kEvent_Prime, kItem_None},
    {"escape_fast", "No Rush at All", "Escape the Frigate Orpheon with 4:00 or more left.", 420453, kKind_Event, kEvent_EscapeFast, kItem_None},
    {"thardus_cold", "Bare Eyes", "Defeat Thardus without using the Thermal Visor.", 403663, kKind_Event, kEvent_ThardusCold, kItem_None},
    {"fast_finish", "Beat the Clock", "Defeat Metroid Prime in 3:30 or less.", 428437, kKind_Event, kEvent_FastFinish, kItem_None},
    {"queen_quick", "Hold Your Breath", "Defeat the Parasite Queen before she attacks.", 434917, kKind_Event, kEvent_QueenQuick, kItem_None},
    {"flaahgra_mirrors", "Lights Out", "Defeat Flaahgra before it turns a mirror back to the sun.", 443049, kKind_Event, kEvent_FlaahgraMirrors, kItem_None},
    {"omega_armor", "Stay Broken", "Defeat the Omega Pirate before he regrows all of his armor.", 434933, kKind_Event, kEvent_OmegaArmor, kItem_None},
    {"ridley_clean", "Grounded", "Take no damage from Meta Ridley's fight once he can't fly.", 432201, kKind_Event, kEvent_RidleyClean, kItem_None},
    {"essence_quick", "Quick Change", "Defeat Metroid Prime's Essence before her fourth change.", 434916, kKind_Event, kEvent_EssenceQuick, kItem_None},
    {"hard_queen", "Hard: Long Live the Queen", "Defeat the Parasite Queen in Hard mode.", 437023, kKind_EventHard, kEvent_Queen, kItem_None},
    {"hard_hive_totem", "Hard: Nest Cleared", "Defeat the Hive Mecha in Hard mode.", 410529, kKind_EventHard, kEvent_HiveTotem, kItem_None},
    {"hard_ridley", "Hard: Clipped Wings", "Defeat Meta Ridley in Hard mode.", 410532, kKind_EventHard, kEvent_Ridley, kItem_None},
    {"hard_prime", "Hard: Planet Saved", "Defeat Metroid Prime in Hard mode.", 206016, kKind_EventHard, kEvent_Prime, kItem_None},
    {"map_frigate", "Ship's Plans", "Use the Frigate Orpheon's map station.", 403548, kKind_Event, kEvent_MapFrigate, kItem_None},
    {"map_chozo", "Old Roads", "Use the Chozo Ruins' map station.", 426349, kKind_Event, kEvent_MapChozo, kItem_None},
    {"map_phendrana", "Snow Tracks", "Use Phendrana Drifts' map station.", 426350, kKind_Event, kEvent_MapPhendrana, kItem_None},
    {"map_mines", "Mine Plans", "Use the Phazon Mines' map station.", 432204, kKind_Event, kEvent_MapMines, kItem_None},
    {"rooms_tallon", "Local Guide", "Visit every room of Tallon Overworld.", 432203, kKind_Event, kEvent_RoomsTallon, kItem_None},
    {"rooms_chozo", "Archaeologist", "Visit every room of the Chozo Ruins.", 403549, kKind_Event, kEvent_RoomsChozo, kItem_None},
    {"rooms_magmoor", "Lava Walk", "Visit every room of Magmoor Caverns.", 437027, kKind_Event, kEvent_RoomsMagmoor, kItem_None},
    {"rooms_phendrana", "Snowed In", "Visit every room of Phendrana Drifts.", 403550, kKind_Event, kEvent_RoomsPhendrana, kItem_None},
    {"rooms_mines", "Deep Shift", "Visit every room of the Phazon Mines.", 426351, kKind_Event, kEvent_RoomsMines, kItem_None},
    {"scans_25", "First Pages", "Complete 25% of the scans.", 410534, kKind_Event, kEvent_Scans25, kItem_None},
    {"scans_50", "Half the Library", "Complete 50% of the scans.", 403552, kKind_Event, kEvent_Scans50, kItem_None},
    {"scans_100", "The Whole Library", "Complete 100% of the scans.", 432205, kKind_Event, kEvent_Scans100, kItem_None},
    {"research", "Peer Reviewed", "Complete the Log Book's Research section.", 434919, kKind_Event, kEvent_Research, kItem_None},
}};

// Worlds and rooms by asset id.
enum EWorld { kWorld_Frigate, kWorld_Tallon, kWorld_Chozo, kWorld_Magmoor, kWorld_Phendrana, kWorld_Mines, kWorld_Crater, kWorld_Count };
inline constexpr std::array< uint32_t, kWorld_Count > kWorldIds = {
    0x158EFE17, 0x39F2DE28, 0x83F6FF6F, 0x3EF8237C, 0xA8BE6291, 0xB1AC4D65, 0xC13B09D1};
inline constexpr uint32_t kRoomHiveTotem = 0xC8309DF6;
inline constexpr uint32_t kRoomQuarantineCave = 0x70181194;

enum EBoss { kBoss_Queen, kBoss_Flaahgra, kBoss_Omega, kBoss_Ridley, kBoss_Essence, kBoss_Count };

// Turns what the game is doing into events. One per game: Rebase() at every load.
class Watcher {
public:
  struct Frame {
    uint32_t world = 0;
    uint32_t room = 0;
    float escape = 0.f; // seconds left, 0 when it isn't running
    double playTime = 0.0; // seconds
    bool thermalVisor = false; // in use
    bool spiderBall = false;   // held
  };
  struct Place {
    bool mapStation = false;
    int visited = 0;
    int total = 0;
  };
  // Read now and then: it takes longer.
  struct Totals {
    std::array< Place, kWorld_Count > worlds;
    int scans = 0;
    int scansTotal = 0;
    int research = 0;
    int researchTotal = 0;
  };

  void Rebase() { *this = Watcher(); }

  void OnFrame(const Frame& now) {
    if (mHaveFrame) {
      const Frame& was = mFrame;
      if (now.world != was.world) {
        if (was.world == kWorldIds[kWorld_Frigate] && now.world == kWorldIds[kWorld_Tallon]) {
          Add(kEvent_Escape);
          if (mEscapeLast >= 240.f) {
            Add(kEvent_EscapeFast);
          }
        }
        if (now.world == kWorldIds[kWorld_Crater]) {
          Add(kEvent_Ridley);
        }
        // The Impact Crater is left for another known world on foot, for the ending otherwise.
        if (was.world == kWorldIds[kWorld_Crater] && !Known(now.world)) {
          Add(kEvent_Prime);
          if (now.playTime > 0.0 && now.playTime <= 3.5 * 3600.0) {
            Add(kEvent_FastFinish);
          }
        }
        mEscapeLast = 0.f;
      } else if (now.world == kWorldIds[kWorld_Frigate] && was.escape <= 0.f && now.escape > 0.f) {
        // The countdown starts as she falls into the reactor.
        Add(kEvent_Queen);
        Decide(kBoss_Queen, kEvent_QueenQuick);
      }
    }
    if (now.world == kWorldIds[kWorld_Frigate] && now.escape > 0.f) {
      mEscapeLast = now.escape;
    }
    if (now.room == kRoomQuarantineCave && !now.spiderBall) {
      if (!mThardus) {
        mThardus = true;
        mThardusThermal = false;
      }
      mThardusThermal = mThardusThermal || now.thermalVisor;
    }
    mFrame = now;
    mHaveFrame = true;
  }

  void OnTotals(const Totals& now) {
    if (mHaveTotals) {
      const Totals& was = mTotals;
      static constexpr struct {
        EWorld world;
        int map;
        int rooms;
      } kPlaces[] = {
          {kWorld_Frigate, kEvent_MapFrigate, -1},
          {kWorld_Tallon, -1, kEvent_RoomsTallon},
          {kWorld_Chozo, kEvent_MapChozo, kEvent_RoomsChozo},
          {kWorld_Magmoor, -1, kEvent_RoomsMagmoor},
          {kWorld_Phendrana, kEvent_MapPhendrana, kEvent_RoomsPhendrana},
          {kWorld_Mines, kEvent_MapMines, kEvent_RoomsMines},
      };
      for (const auto& p : kPlaces) {
        const Place& a = was.worlds[p.world];
        const Place& b = now.worlds[p.world];
        if (p.map >= 0 && !a.mapStation && b.mapStation) {
          Add(static_cast< EEvent >(p.map));
        }
        if (p.rooms >= 0 && b.total > 0 && a.visited < b.total && b.visited >= b.total) {
          Add(static_cast< EEvent >(p.rooms));
        }
      }
      const int before = Percent(was);
      const int after = Percent(now);
      if (before < 25 && after >= 25) {
        Add(kEvent_Scans25);
      }
      if (before < 50 && after >= 50) {
        Add(kEvent_Scans50);
      }
      if (before < 100 && after >= 100) {
        Add(kEvent_Scans100);
      }
      if (now.researchTotal > 0 && was.research < now.researchTotal && now.research >= now.researchTotal) {
        Add(kEvent_Research);
      }
    }
    mTotals = now;
    mHaveTotals = true;
  }

  // An item picked up in play; `first` when it wasn't held.
  void OnPickup(int item, uint32_t room, bool first) {
    if (item == kItem_Missiles && room == kRoomHiveTotem) {
      Add(kEvent_HiveTotem);
    }
    if (item == kItem_SpiderBall && first && mThardus) {
      if (!mThardusThermal) {
        Add(kEvent_ThardusCold);
      }
      mThardus = false;
    }
    if (item == kItem_PhazonSuit && first) {
      Decide(kBoss_Omega, kEvent_OmegaArmor);
    }
  }

  // The boss fights, from the bosses' own AI. A fight starts with the first Seen of a boss.
  void Seen(EBoss boss, const void* object) {
    if (mBoss[boss].object != object) {
      mBoss[boss] = Boss();
      mBoss[boss].object = object;
    }
  }
  // What a challenge forbids happened: the Queen's breath, Flaahgra going to turn a mirror, the
  // Omega Pirate's armor whole again.
  void Fail(EBoss boss) { mBoss[boss].failed = true; }
  void RidleyOnFoot() { mBoss[kBoss_Ridley].armed = true; }
  void SamusHurt() {
    if (mBoss[kBoss_Ridley].armed) {
      mBoss[kBoss_Ridley].failed = true;
    }
  }
  void EssenceChange() {
    if (++mBoss[kBoss_Essence].changes >= 4) {
      mBoss[kBoss_Essence].failed = true;
    }
  }
  void Dead(EBoss boss) {
    switch (boss) {
    case kBoss_Flaahgra:
      Decide(boss, kEvent_FlaahgraMirrors);
      break;
    case kBoss_Ridley:
      if (mBoss[boss].armed) {
        Decide(boss, kEvent_RidleyClean);
      }
      mBoss[boss].armed = false;
      break;
    case kBoss_Essence:
      Decide(boss, kEvent_EssenceQuick);
      break;
    default:
      break;
    }
  }

  std::vector< EEvent > Take() {
    std::vector< EEvent > events;
    events.swap(mEvents);
    return events;
  }

private:
  struct Boss {
    const void* object = nullptr;
    bool failed = false;
    bool armed = false;
    bool decided = false;
    int changes = 0;
  };

  static bool Known(uint32_t world) {
    for (const uint32_t id : kWorldIds) {
      if (id == world) {
        return true;
      }
    }
    return false;
  }
  static int Percent(const Totals& t) { return t.scansTotal > 0 ? t.scans * 100 / t.scansTotal : 0; }
  void Add(EEvent event) { mEvents.push_back(event); }
  void Decide(EBoss boss, EEvent event) {
    Boss& b = mBoss[boss];
    if (b.object != nullptr && !b.decided && !b.failed) {
      Add(event);
    }
    b.decided = true;
  }

  Frame mFrame;
  Totals mTotals;
  bool mHaveFrame = false;
  bool mHaveTotals = false;
  float mEscapeLast = 0.f;
  bool mThardus = false; // in Quarantine Cave, the Spider Ball not found yet
  bool mThardusThermal = false;
  std::array< Boss, kBoss_Count > mBoss = {};
  std::vector< EEvent > mEvents;
};

// The inventory around a pickup.
struct Counts {
  bool held = false; // the item being picked up
  int artifacts = 0;
  int percent = 0;
};

class Tracker {
public:
  // An item picked up in play; `holds(item)` tells whether Samus has another one. Returns the
  // rows of kList this earned for the first time (see SetEncore).
  template < class Holds >
  std::vector< size_t > Pickup(int item, const Counts& before, const Counts& after, bool hard, int64_t now,
                               Holds holds) {
    std::vector< size_t > earned;
    for (size_t i = 0; i < kList.size(); ++i) {
      const Achievement& a = kList[i];
      const bool first = a.item == item && !before.held;
      bool met = false;
      switch (a.kind) {
      case kKind_Item:
        met = first;
        break;
      case kKind_ItemHard:
        met = first && hard;
        break;
      case kKind_After:
        met = first && holds(a.other);
        break;
      case kKind_Before:
        met = first && !holds(a.other);
        break;
      case kKind_Artifacts:
        met = before.artifacts < 12 && after.artifacts >= 12;
        break;
      case kKind_Percent:
        met = before.percent < a.item && after.percent >= a.item;
        break;
      case kKind_Event:
      case kKind_EventHard:
        break;
      }
      if (met) {
        Earn(i, now, earned);
      }
    }
    return earned;
  }

  std::vector< size_t > Event(EEvent event, bool hard, int64_t now) {
    std::vector< size_t > earned;
    for (size_t i = 0; i < kList.size(); ++i) {
      const Achievement& a = kList[i];
      if (a.item == event && (a.kind == kKind_Event || (a.kind == kKind_EventHard && hard))) {
        Earn(i, now, earned);
      }
    }
    return earned;
  }

  bool Earned(size_t row) const { return row < mEarned.size() && mEarned[row]; }
  // Unix time, 0 if not known.
  int64_t When(size_t row) const { return row < mWhen.size() ? mWhen[row] : 0; }

  // achievements.txt: an id a line, then the Unix time it was earned (the first version left
  // that out). Lines this version doesn't know are kept, for a newer one.
  void Load(const std::string& text) {
    mEarned = {};
    mWhen = {};
    mUnknown.clear();
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.empty() || line[0] == '#') {
        continue;
      }
      const size_t space = line.find(' ');
      const std::string id = line.substr(0, space);
      bool known = false;
      for (size_t i = 0; i < kList.size(); ++i) {
        if (id == kList[i].id) {
          mEarned[i] = known = true;
          mWhen[i] = space == std::string::npos ? 0 : std::strtoll(line.c_str() + space, nullptr, 10);
        }
      }
      if (!known) {
        mUnknown.push_back(line);
      }
    }
  }

  std::string Save() const {
    std::string text = "# Metroid Prime port: achievements earned\n";
    for (size_t i = 0; i < kList.size(); ++i) {
      if (mEarned[i]) {
        text += kList[i].id;
        if (mWhen[i] > 0) {
          text += " " + std::to_string(mWhen[i]);
        }
        text += "\n";
      }
    }
    for (const std::string& line : mUnknown) {
      text += line + "\n";
    }
    return text;
  }

  // Encore: one earned before is returned again, once per game loaded. The date stays the first.
  void SetEncore(bool encore) { mEncore = encore; }
  void Rearm() { mSeen = {}; }

private:
  void Earn(size_t row, int64_t now, std::vector< size_t >& earned) {
    const bool first = !mEarned[row];
    if (first) {
      mEarned[row] = true;
      mWhen[row] = now;
    }
    if (first || (mEncore && !mSeen[row])) {
      earned.push_back(row);
    }
    mSeen[row] = true;
  }

  bool mEncore = false;
  std::array< bool, kList.size() > mSeen = {}; // since the game was loaded

  std::array< bool, kList.size() > mEarned = {};
  std::array< int64_t, kList.size() > mWhen = {};
  std::vector< std::string > mUnknown;
};

// Port glue (port_achievements.cpp). Main thread.

// From CScriptPickup: the inventory before the item goes in, then once it has.
Counts Count(const CPlayerState& state, int item);
void OnPickup(const CPlayerState& state, int item, const Counts& before, uint32_t room);
// Once a frame: looks for what else was earned, and hands it to RetroAchievements.
void Tick();
// A game was loaded or started: what it holds isn't earned now.
void OnGameLoaded();
// A cheat was used (an item given, a teleport...): nothing more is earned until a game is loaded.
// PortDebug::CheatsOn counts as one for as long as it holds.
void NoteCheat();
bool CheatUsed();
// From the bosses' AI and CStateManager::ApplyLocalDamage (see Watcher).
Watcher& Watch();
// Here, or on the RetroAchievements account logged in to.
bool Earned(size_t row);
// The notices, oldest first: the overlay takes each to show it (PortDebug::DrawAchievementToast).
struct Notice {
  size_t row = 0;
  bool sample = false;
};
bool TakeNotice(Notice& out);
// In the headset, where the overlay isn't: the notice in the game's font. Call between BeginScene
// and EndScene.
void Draw();
// Shows a sample notice (the F1 menu's Test button).
void ShowSample();

} // namespace PortAchievements
