#pragma once

#include "port_model_variant.h"

#include <cstdint>

// What the game and the mod loader need of the "other-m" mod: Metroid: Other M's characters to play as,
// from the user's own disc (port_other_m.h).
namespace PortOtherM {

inline constexpr const char* kModName = "other-m";
inline constexpr const char* kStampName = ".other-m-version";
// Bump when the output changes.
// 2: left hands where Prime's is. 3: smaller sizes of every texture, the armour's shine and relief, the
// pistol by itself. 4: no shadow shape under Samus' armour, the soldiers' visors reflect, Melissa armed.
inline constexpr int kVersion = 4;
// Zero Suit Samus' pistol as PortCharacterArms::Io::pistol takes it, for Corruption's too.
constexpr uint32_t PistolId() { return PortModelVariant::Id(0x4F54484D, 0xFFFF); }

// By number, from 1 (PortCharacters).
inline constexpr const char* kNames[] = {"Samus, Power Suit (Other M)", "Samus, Varia Suit (Other M)",
                                         "Zero Suit Samus (Other M)",   "Adam Malkovich",
                                         "Galactic Federation soldier", "Heavy Federation soldier",
                                         "Melissa Bergman",             "Cyborg Zebesian"};
inline constexpr int kCount = int(sizeof(kNames) / sizeof(kNames[0]));
inline constexpr int kSuitForms[] = {1, 2, 5, 8};
inline constexpr int kSuitSoldiers[] = {5, 5, 6, 6}; // the Federation's two

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int number) { return PortModelVariant::Id(cinf, 0x4F4D0000 + number * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int number) { return PortModelVariant::Id(cinf, 0x4F4D0001 + number * 2); }
// The two suits bring their Morph Ball, under PortHunters::BallId with this for the hunter; 0: none.
constexpr int BallKey(int number) { return number <= 2 ? 16 + number : 0; }

} // namespace PortOtherM
