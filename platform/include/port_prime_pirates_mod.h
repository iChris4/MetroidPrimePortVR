#pragma once

#include "port_model_variant.h"

#include <cstdint>

// What the game and the mod loader need of the "prime-pirates" mod: Metroid Prime's own Space Pirates
// as bodies to play as, made from the disc being played (PortPrime3Suits::ImportPrimePirates).
namespace PortPrimePirates {

inline constexpr const char* kModName = "prime-pirates";
inline constexpr const char* kStampName = ".prime-pirates-version";
// Bump when the output changes.
inline constexpr int kVersion = 1;

// By the setting prime_pirate.
inline constexpr const char* kForms[] = {"Samus",       "Space Pirate", "Power Trooper",
                                         "Ice Trooper", "Wave Trooper", "Plasma Trooper"};
inline constexpr int kFormCount = int(sizeof(kForms) / sizeof(kForms[0]));

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310000 + form * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310001 + form * 2); }

// From the next time the mods load.
void SetForm(int form);
int Form();
// The one the loaded mods serve.
int FormServed();

} // namespace PortPrimePirates
