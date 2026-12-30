#pragma once

#include "port_model_variant.h"

#include <cstdint>
#include <cstdio>
#include <string>

// What the game and the mod loader need of the "prime-pirates" mod: Metroid Prime's own Space Pirates
// as bodies to play as, made from the disc being played (PortPrime3Suits::ImportPrimePirates).
namespace PortPrimePirates {

inline constexpr const char* kModName = "prime-pirates";
inline constexpr const char* kStampName = ".prime-pirates-version";
// Bump when the output changes.
// 2: the Power Trooper's yellow.
// 3: their arms, and the Shadow Pirate.
// 4: the Flying and Aqua Pirates.
// 5: their weapons straight before the eyes, the Flying and Aqua Pirates' on the right.
// 6: left hands where Prime's is, the Shadow Pirate armed, the Flying Pirates' feet the right way round.
// 7: the Phazon Trooper.
// 8: the fire in their eyes, the Aqua Pirate's arms solid, his lights and the Flying Pirate's their own.
// 9: the troopers' lights in a colour given as they are drawn, fire in the Shadow
// Pirate's eyes too.
// 10: none in the troopers', as in the game; one Trooper, not one for each beam.
// 11: their weapon's lights in a colour given as it is drawn too.
inline constexpr int kVersion = 11;

// By number (PortCharacters).
inline constexpr const char* kForms[] = {"Samus",       "Space Pirate", "Trooper",
                                         "Ice Trooper", "Wave Trooper", "Plasma Trooper",
                                         "Shadow Pirate", "Flying Pirate", "Aqua Pirate",
                                         "Phazon Trooper"}; // not of the game
// The Power Trooper is the one there is to play as: the lights follow the beam, and these are the same but for theirs.
constexpr bool SameTrooper(int form) { return form >= 3 && form <= 5; }
inline constexpr int kFormCount = int(sizeof(kForms) / sizeof(kForms[0]));
// A pirate for each suit (PortPrime3Suits::kSuitNames).
inline constexpr int kSuitForms[] = {1, 6, 8, 9};
// In the first two once the Space Jump Boots are there.
inline constexpr int kFlying = 7;

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310000 + form * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310001 + form * 2); }

constexpr bool Trooper(int form) { return form == 2 || form == 9; }

// Beside a body, the fire in its eyes: the PART, the joint, where from it in the rest pose, its size, and 1 when only
// what makes it moves with the head, 2 when all of it does.
inline std::string EyesFile(uint32_t body) {
  char name[24];
  std::snprintf(name, sizeof(name), ".%08X.eyes", body);
  return name;
}

} // namespace PortPrimePirates
