#pragma once

#include "port_beam_colours.h"

#include <cstdint>
#include <optional>

class CCubeModel;

// The lights of Prime's troopers (PortPrimePirates::Trooper) worn as a body or a left arm are drawn in a TEV
// register's colour, as the game does its own: CSpacePirate's x8cc_trooperColor.
namespace PortTrooperLights {
// Before the body served under that CMDL is drawn; nothing for one that is no trooper's.
void SetBody(uint32_t cmdl);
// Before the left arm is, with a CPlayerState::EPlayerSuit.
void SetLeftArm(int suit);
// Before the gun of a beam is, when it is a trooper's.
void SetGun(int beam);

// While an enemy trooper draws: its lights in the colour chosen for the beam that hurts it, when there is one
// and the setting is on. `beam` is that beam, `cmdl` its model's id.
class Enemy {
public:
  Enemy(int beam, uint32_t cmdl, const CCubeModel* model);
  ~Enemy();
  Enemy(const Enemy&) = delete;
  Enemy& operator=(const Enemy&) = delete;

private:
  std::optional<PortBeamColours::Scope> m_scope;
};
} // namespace PortTrooperLights
