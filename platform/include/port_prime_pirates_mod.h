#pragma once

#include "port_model_variant.h"

#include <cstdint>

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
inline constexpr int kVersion = 7;

// By number (PortCharacters).
inline constexpr const char* kForms[] = {"Samus",       "Space Pirate", "Power Trooper",
                                         "Ice Trooper", "Wave Trooper", "Plasma Trooper",
                                         "Shadow Pirate", "Flying Pirate", "Aqua Pirate",
                                         "Phazon Trooper"}; // the Ice Trooper with blue lights, not of the game
inline constexpr int kFormCount = int(sizeof(kForms) / sizeof(kForms[0]));
// A pirate for each suit (PortPrime3Suits::kSuitNames).
inline constexpr int kSuitForms[] = {1, 6, 8, 9};
// In the first two once the Space Jump Boots are there.
inline constexpr int kFlying = 7;

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310000 + form * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310001 + form * 2); }

} // namespace PortPrimePirates
