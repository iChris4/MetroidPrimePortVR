#pragma once

#include "port_model_variant.h"

#include <cstdint>

// What the game and the mod loader need of the "hunters" mod: Metroid Prime Hunters' bounty hunters to
// play as, each with its gun and its alternate form for a Morph Ball, from the user's own copy
// (port_hunters.h).
namespace PortHunters {

inline constexpr const char* kModName = "hunters";
inline constexpr const char* kStampName = ".hunters-version";
// Bump when the output changes.
// 2: left hands where Prime's is.
inline constexpr int kVersion = 2;

// By number, from 1 (PortCharacters).
inline constexpr const char* kNames[] = {"Kanden", "Noxus", "Samus (Hunters)", "Spire", "Sylux", "Trace", "Weavel"};
inline constexpr int kCount = int(sizeof(kNames) / sizeof(kNames[0]));
inline constexpr int kSuitForms[] = {3, 5, 6, 7};

// Each on every skeleton of Samus' (PortEchoesSuits::kDarkBodies), its own under
// PortPrime3Suits::SkeletonId(BodyId).
constexpr uint32_t BodyId(uint32_t cinf, int hunter) { return PortModelVariant::Id(cinf, 0x48550000 + hunter * 2); }
constexpr uint32_t SkinId(uint32_t cinf, int hunter) { return PortModelVariant::Id(cinf, 0x48550001 + hunter * 2); }
// The alternate form as each ball of PortDreadSamus::kBallTargets: its ANCS, CMDL, CSKR and low CMDL by
// the ids Prime's have.
constexpr uint32_t BallId(uint32_t id, int hunter) { return PortModelVariant::Id(id, 0x48424C00 + hunter); }     // "HBL"
constexpr uint32_t BallSkinId(uint32_t id, int hunter) { return PortModelVariant::Id(id, 0x48425300 + hunter); } // "HBS"
// Samus and Spire roll, and so do the balls of PortOtherM::BallKey; the others' alternate forms stand on
// the ground, and Noxus' spins on it.
constexpr bool Rolls(int hunter) { return hunter == 3 || hunter == 4 || hunter > 16; }
constexpr bool Spins(int hunter) { return hunter == 2; }

// Every texture there is twice: with the DS' pixels, and smoothed under this id (setting
// hunters_smooth_textures, from the next time the mods load).
constexpr uint32_t SmoothId(uint32_t txtr) { return PortModelVariant::Id(txtr, 0x534D54); } // "SMT"
void SetSmooth(bool on);
bool Smooth();
// Whether the loaded mods have the textures the setting asks for.
bool SmoothApplied();
// The hunter whose alternate form the loaded mods serve as the ball of a CPlayerState::EPlayerSuit, or 0.
int BallOf(int suit);

} // namespace PortHunters
