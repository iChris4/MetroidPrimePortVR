// The troopers' lights. See port_trooper_lights.h.

#include "port_trooper_lights.h"

#include "port_beam_colours.h"
#include "port_characters_mod.h"
#include "port_prime_pirates_mod.h"

#include "Kyoto/Graphics/CColor.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"

#include <algorithm>

namespace {
void Set(int character) {
  if (PortCharacters::Game(character) != 1 || !PortPrimePirates::Trooper(PortCharacters::Number(character))) {
    return;
  }
  // CSpacePirate's by weapon, with the beams' order; Phazon's is the port's.
  constexpr uint32_t kColours[PortBeamColours::kBeamCount] = {0xFDEF56, 0xFFFFFF, 0xC60EFF, 0xFE0028, 0x2882FF};
  constexpr int kPhazon = 4;
  const int number = PortCharacters::Number(character);
  int beam = number == 9 ? kPhazon : number - 2;
  uint32_t colour = kColours[beam];
  if (PortCharacters::TrooperLights() && gpGameState != nullptr) {
    beam = std::clamp(int(gpGameState->GetPlayerState()->GetCurrentBeam()), 0, PortBeamColours::kBeamCount - 1);
    // The Phazon Trooper's Power Beam is blue, whoever holds the gun.
    colour = PortBeamColours::ShownColour(beam).value_or(number == 9 && beam == 0 ? kColours[kPhazon] : kColours[beam]);
  }
  gpRender->SetGXRegister1Color(CColor(uchar(colour >> 16), uchar(colour >> 8), uchar(colour), uchar(255)));
}
} // namespace

namespace PortTrooperLights {
void SetBody(uint32_t cmdl) { Set(PortCharacters::ServedCharacter(cmdl)); }

void SetLeftArm(int suit) {
  // PortPrime3Suits::kSuitNames: Power, Varia, Gravity, Phazon.
  constexpr int kOrder[] = {0, 2, 1, 3};
  if (suit >= 0 && suit < 4) {
    Set(PortCharacters::Loaded(PortCharacters::kLeftArm, kOrder[suit]));
  }
}
} // namespace PortTrooperLights
