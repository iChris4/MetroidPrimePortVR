#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

// Achievements (F1 > Game > Achievements, setting `achievements`), kept on this PC in
// achievements.txt in the user folder. Logged in to RetroAchievements, they also go to that
// account (port_retroach.h): each is one of its GameCube set's, with names of our own here.
//
// They are earned by the game's own item pickups (CScriptPickup), so what a loaded save holds,
// the cheats and the console's `give` never earn one. The Tracker is pure so it can be tested
// without the game; the glue in port_achievements.cpp feeds it.

class CPlayerState;

namespace PortAchievements {

// CPlayerState::EItemType, checked in port_achievements.cpp.
enum EItem {
  kItem_None = -1,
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

inline constexpr std::array< Achievement, 32 > kList = {{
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
}};

// The inventory around a pickup.
struct Counts {
  bool held = false; // the item being picked up
  int artifacts = 0;
  int percent = 0;
};

class Tracker {
public:
  // An item picked up in play; `holds(item)` tells whether Samus has another one. Returns the
  // rows of kList this earned for the first time.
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
      }
      if (met && !mEarned[i]) {
        mEarned[i] = true;
        mWhen[i] = now;
        earned.push_back(i);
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

private:
  std::array< bool, kList.size() > mEarned = {};
  std::array< int64_t, kList.size() > mWhen = {};
  std::vector< std::string > mUnknown;
};

// Port glue (port_achievements.cpp). Main thread.

// From CScriptPickup: the inventory before the item goes in, then once it has.
Counts Count(const CPlayerState& state, int item);
void OnPickup(const CPlayerState& state, int item, const Counts& before);
// Once a frame: hands what's earned to RetroAchievements while achievements are on.
void Tick();
bool Earned(size_t row);
// The notice for the last one earned, in the game's font; call between BeginScene and EndScene.
void Draw();
// Shows a sample notice (the F1 menu's Test button).
void ShowSample();

} // namespace PortAchievements
