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
inline constexpr int kVersion = 4;

// By the setting prime_pirate.
inline constexpr const char* kForms[] = {"Samus",       "Space Pirate", "Power Trooper",
                                         "Ice Trooper", "Wave Trooper", "Plasma Trooper",
                                         "Shadow Pirate", "Flying Pirate", "Aqua Pirate"};
inline constexpr int kFormCount = int(sizeof(kForms) / sizeof(kForms[0]));
// A pirate for each suit (PortPrime3Suits::kSuitNames), from the weakest to the strongest, each near its
// suit's colour.
inline constexpr int kBySuit = 100;
inline constexpr int kSuitForms[] = {1, 2, 4, 5};

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310000 + form * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int form) { return PortModelVariant::Id(cinf, 0x50310001 + form * 2); }

// From the next time the mods load.
void SetForm(int form);
int Form();
// A suit's own (settings prime_pirate_power, _varia, _gravity and _phazon), before the one for all; -1
// for none of its own.
void SetSuitForm(int suit, int form);
int SuitForm(int suit);
// Whether the loaded mods serve what the settings ask for.
bool Applied();

} // namespace PortPrimePirates
