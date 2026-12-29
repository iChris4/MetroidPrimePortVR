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
// 2: left hands where Prime's is. 3: the guns as they are held, the alternate forms move, no flat glows.
// 4: Trace and Weavel walk forwards, the guns move (PortGunMoves).
inline constexpr int kVersion = 4;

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
// Samus and the balls of Other M: with the Spider Ball, Prime's own is used, which has its parts.
constexpr bool LeavesSpider(int hunter) { return hunter == 3 || hunter > 16; }
// The alternate forms that do not roll, a CMDL for each moment: set 0, and set 1 while walking
// (PortAltForm). kFrameRate of them to a second; the frames of a set are numbered without a gap.
constexpr uint32_t FrameId(int hunter, int set, int frame) {
  return PortModelVariant::Id(0x48424600u + uint32_t(hunter), set << 12 | frame); // "HBF"
}
inline constexpr float kFrameRate = 60.f;

// Every texture there is twice: with the DS' pixels, and smoothed under this id (setting
// hunters_smooth_textures, from the next time the mods load).
constexpr uint32_t SmoothId(uint32_t txtr) { return PortModelVariant::Id(txtr, 0x534D54); } // "SMT"
void SetSmooth(bool on);
bool Smooth();
// Whether the loaded mods have the textures the setting asks for.
bool SmoothApplied();
// The hunter whose alternate form the loaded mods serve as the ball of a CPlayerState::EPlayerSuit, or 0.
int BallOf(int suit, bool spider);
// Whether that ball is another game's, whole: Prime's Spider Ball glass is not drawn over it, and it
// glows in the colour of BallGlow (CMorphBall::skBallHullGlowColors).
bool OwnBall(int suit, bool spider);
int BallGlow(int suit, bool spider);

} // namespace PortHunters
