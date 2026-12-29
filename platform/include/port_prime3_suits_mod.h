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
inline constexpr int kVersion = 11;

// Corruption's people to play as, in the order of the setting prime3_character (0: Samus). Each is
// fit to Prime's three skeletons under ids of its own; the loader serves the chosen one's under
// every suit body of that skeleton, as it does Echoes' Dark Samus (PortEchoesSuits::kDarkBodies).
inline constexpr const char* kCharacters[] = {"Dark Samus",         "Zero Suit Samus", "Gandrayda",
                                              "Federation Trooper", "PED Trooper",     "Admiral Dane",
                                              "Rundas",             "Ghor",            "Space Pirate",
                                              "Phazon Space Pirate", "Armored Space Pirate", "Shield Pirate"};
inline constexpr int kCharacterCount = int(sizeof(kCharacters) / sizeof(kCharacters[0]));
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
// The value of prime3_character after the characters: a pirate for each suit, from the weakest to the
// strongest.
inline constexpr int kBySuit = kCharacterCount + 1;
inline constexpr int kSuitPirates[kSuitCount] = {9, 10, 12, 11};
constexpr const char* CharacterName(int character) {
  return character == kBySuit ? "A pirate for each suit" : character > 0 ? kCharacters[character - 1] : "Samus";
}
// From the next time the mods load. A suit's own (settings prime3_character_power, _varia, _gravity
// and _phazon) goes before the one for all; kEverySuits: none of its own.
inline constexpr int kEverySuits = -1;
void SetCharacter(int character);
int Character();
void SetSuitCharacter(int suit, int character);
int SuitCharacter(int suit);
// Whether the loaded mods serve what the settings ask for.
bool CharactersApplied();

// The Federation's arm weapon in place of the arm cannon, in first person (setting
// prime3_federation_weapon, from the next beam selected) and in the hands of those who carry one. Each
// beam's ANCS and its model go under a variant id, as Cannon's do; HandWeapon is the unskinned model
// at GUN_LCTR, its barrel along +X as the game's own cinematic beams have it.
constexpr uint32_t Weapon(uint32_t id) { return PortModelVariant::Id(id, 0x475746); } // "GWF"
inline constexpr uint32_t kHandWeapon = PortModelVariant::Id(0x19AE626C, 0x475748);   // "GWH"
void SetWeaponShown(bool shown);
bool WeaponShown();
// The model to draw at the hand of a body for a beam's: kHandWeapon or the sidearm (PortArms::kPistol)
// where the body holds one, else that one.
uint32_t HandWeapon(uint32_t beamCmdl, uint32_t bodyCmdl);
// Whether that body, a character's, has the weapon drawn on its arm.
bool HoldsWeapon(uint32_t bodyCmdl);
// Whether that body, a Space Pirate's, has a weapon of its own whose muzzle its GUN_LCTR is.
bool OwnMuzzle(uint32_t bodyCmdl);

} // namespace PortPrime3Suits
