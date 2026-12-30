#pragma once

#include "port_model_variant.h"

#include <cstdint>

// What the game and the mod loader need of the "prime3-suits" mod (port_prime3_suits.h).
namespace PortPrime3Suits {

inline constexpr const char* kModName = "prime3-suits";
inline constexpr const char* kStampName = ".prime3-suits-version";
// Bump when the output changes.
// 1: the suits, left arms, Morph Balls and arm cannon.
// 2: the characters.
// 3: cutout textures with the right format (they stopped the game).
// 4: eyes stay in their face.
// 5: Rundas and Ghor.
// 6: a trunk that fits Samus' shoulders and a neck of their own.
// 7: the arm cannon's blue look on Ice and its red one on Plasma.
// 8: every body keeps its own proportions, on a skeleton of its own (SkeletonId).
// 9: Space Pirates, and the Federation's arm weapon.
// 10: the weapon with its materials.
// 11: the characters' arms, the sidearm and the weapon's lights by beam.
// 12: the characters' weapons straight before the eyes, Zero Suit Samus' hand on a grip.
// 13: left hands where Prime's is, the weapons part of the bodies.
// 14: Zero Suit Samus with Other M's pistol, when that was imported.
// 15: the sidearm again, and what WithOtherMPistol needs.
inline constexpr int kVersion = 15;

// Corruption's people to play as, by number (PortCharacters; 0: Samus). Each is
// fit to Prime's three skeletons under ids of its own; the loader serves the chosen one's under
// every suit body of that skeleton, as it does Echoes' Dark Samus (PortEchoesSuits::kDarkBodies).
inline constexpr const char* kCharacters[] = {"Dark Samus",         "Zero Suit Samus", "Gandrayda",
                                              "Federation Trooper", "PED Trooper",     "Admiral Dane",
                                              "Rundas",             "Ghor",            "Space Pirate",
                                              "Phazon Space Pirate", "Armored Space Pirate", "Shield Pirate"};
inline constexpr int kCharacterCount = int(sizeof(kCharacters) / sizeof(kCharacters[0]));
inline constexpr int kZeroSuit = 1; // of them
// An id of hers in the files that have Other M's pistol in its place.
constexpr uint32_t PistolId(uint32_t id) { return PortModelVariant::Id(id, 0x505354); } // "PST"
constexpr uint32_t CharacterId(int character, uint32_t cinf) {
  return PortModelVariant::Id(cinf, 0x50330000 + character * 2);
}
constexpr uint32_t CharacterSkinId(int character, uint32_t cinf) {
  return PortModelVariant::Id(cinf, 0x50330001 + character * 2);
}
// The CINF of a body CMDL the import wrote: Prime's joints where that body has them.
constexpr uint32_t SkeletonId(uint32_t cmdl) { return PortModelVariant::Id(cmdl, 0x503353); } // "P3S"
// The suit of each PortEchoesSuits::kDarkBodies body: 0 Power, 1 Varia, 2 Gravity, 3 Phazon.
inline constexpr int kSuitCount = 4;
inline constexpr const char* kSuitNames[kSuitCount] = {"Power Suit", "Varia Suit", "Gravity Suit", "Phazon Suit"};
inline constexpr int kBodySuits[] = {0, 1, 1, 2, 3, 3, 0, 1, 2, 3, 0, 1, 2, 3};
// A pirate for each suit, from the weakest to the strongest.
inline constexpr int kSuitPirates[kSuitCount] = {9, 10, 12, 11};
// The Federation's two, the PED one for the suits of more power.
inline constexpr int kSuitTroopers[kSuitCount] = {4, 4, 5, 5};

// The Federation's arm weapon as a first-person gun, for those who wear one (PortCharacters): each
// beam's ANCS and its model go under a variant id, as Cannon's do.
constexpr uint32_t Weapon(uint32_t id) { return PortModelVariant::Id(id, 0x475746); } // "GWF"
// Whether that body's GUN_LCTR is the muzzle of a weapon of its own: a Space Pirate's, or what others hold.
bool OwnMuzzle(uint32_t bodyCmdl);

} // namespace PortPrime3Suits
