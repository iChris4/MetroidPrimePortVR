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
inline constexpr int kVersion = 8;

// Corruption's people to play as, in the order of the setting prime3_character (0: Samus). Each is
// fit to Prime's three skeletons under ids of its own; the loader serves the chosen one's under
// every suit body of that skeleton, as it does Echoes' Dark Samus (PortEchoesSuits::kDarkBodies).
inline constexpr const char* kCharacters[] = {"Dark Samus",         "Zero Suit Samus", "Gandrayda",
                                              "Federation Trooper", "PED Trooper",     "Admiral Dane",
                                              "Rundas",             "Ghor"};
inline constexpr int kCharacterCount = int(sizeof(kCharacters) / sizeof(kCharacters[0]));
constexpr uint32_t CharacterId(int character, uint32_t cinf) {
  return PortModelVariant::Id(cinf, 0x50330000 + character * 2);
}
constexpr uint32_t CharacterSkinId(int character, uint32_t cinf) {
  return PortModelVariant::Id(cinf, 0x50330001 + character * 2);
}
// The CINF of a body CMDL the import wrote: Prime's joints where that body has them.
constexpr uint32_t SkeletonId(uint32_t cmdl) { return PortModelVariant::Id(cmdl, 0x503353); } // "P3S"
// From the next time the mods load.
void SetCharacter(int character);
int Character();
// The one the loaded mods serve.
int CharacterServed();

} // namespace PortPrime3Suits
