#pragma once

#include <array>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

// Achievements (F1 > Game > Achievements, setting `achievements`): a first set of five, kept
// on this PC in achievements.txt in the user folder. Nothing is sent anywhere.
//
// They are earned by the game's own item pickups (CScriptPickup), so what a loaded save holds,
// the cheats and the console's `give` never earn one. The Tracker is pure so it can be tested
// without the game; the glue in port_achievements.cpp feeds it.

class CPlayerState;

namespace PortAchievements {

// CPlayerState::EItemType, checked in port_achievements.cpp.
inline constexpr int kItemMorphBallBombs = 6;
inline constexpr int kItemThermalVisor = 9;
inline constexpr int kItemChargeBeam = 10;
inline constexpr int kItemMorphBall = 16;
inline constexpr int kItemVariaSuit = 22;

struct Achievement {
  const char* id; // in achievements.txt: never change one
  const char* name;
  const char* description;
  int item;      // the pickup that earns it
  int alsoHeld;  // an item that must be held by then, -1 for none
};

inline constexpr std::array< Achievement, 5 > kList = {{
    {"morph_ball", "Small Spaces", "Find the Morph Ball.", kItemMorphBall, -1},
    {"charge_beam", "Hold Fire", "Find the Charge Beam.", kItemChargeBeam, -1},
    {"morph_ball_bombs", "Rolling Thunder", "Find the Morph Ball Bombs.", kItemMorphBallBombs, -1},
    {"varia_suit", "Heatproof", "Find the Varia Suit.", kItemVariaSuit, -1},
    {"charge_after_thermal", "Better Late", "Find the Charge Beam with the Thermal Visor already in hand.",
     kItemChargeBeam, kItemThermalVisor},
}};

class Tracker {
public:
  // An item picked up in play; `held(item)` tells whether Samus has another one. Returns the
  // rows of kList this earned for the first time.
  template < class Held >
  std::vector< size_t > Pickup(int item, Held held) {
    std::vector< size_t > earned;
    for (size_t i = 0; i < kList.size(); ++i) {
      const Achievement& a = kList[i];
      if (!mEarned[i] && a.item == item && (a.alsoHeld < 0 || held(a.alsoHeld))) {
        mEarned[i] = true;
        earned.push_back(i);
      }
    }
    return earned;
  }

  bool Earned(size_t row) const { return row < mEarned.size() && mEarned[row]; }

  // achievements.txt: an id a line. Ids this version doesn't know are kept, for a newer one.
  void Load(const std::string& text) {
    mEarned = {};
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
      bool known = false;
      for (size_t i = 0; i < kList.size(); ++i) {
        if (line == kList[i].id) {
          mEarned[i] = known = true;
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
        text += std::string(kList[i].id) + "\n";
      }
    }
    for (const std::string& id : mUnknown) {
      text += id + "\n";
    }
    return text;
  }

private:
  std::array< bool, kList.size() > mEarned = {};
  std::vector< std::string > mUnknown;
};

// Port glue (port_achievements.cpp). Main thread.

// From CScriptPickup, once the item is in the inventory.
void OnPickup(const CPlayerState& state, int item);
bool Earned(size_t row);
// The notice for the last one earned, in the game's font; call between BeginScene and EndScene.
void Draw();
// Shows a sample notice (the F1 menu's Test button).
void ShowSample();

} // namespace PortAchievements
