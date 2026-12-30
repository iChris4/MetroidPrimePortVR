#pragma once

#include <cstdint>

// The lights of Prime's troopers (PortPrimePirates::Trooper) worn as a body or a left arm are drawn in a TEV
// register's colour, as the game does its own: CSpacePirate's x8cc_trooperColor.
namespace PortTrooperLights {
// Before the body served under that CMDL is drawn; nothing for one that is no trooper's.
void SetBody(uint32_t cmdl);
// Before the left arm is, with a CPlayerState::EPlayerSuit.
void SetLeftArm(int suit);
} // namespace PortTrooperLights
