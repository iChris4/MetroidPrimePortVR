// The troopers' lights. See port_trooper_lights.h.

#include "port_trooper_lights.h"

#include "port_beam_colours.h"
#include "port_characters_mod.h"
#include "port_prime_pirates_mod.h"

#include "Kyoto/Graphics/CColor.hpp"
#include "Kyoto/Graphics/CCubeModel.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"

#include <algorithm>

namespace {
CColor Colour(uint32_t rgb) { return CColor(uchar(rgb >> 16), uchar(rgb >> 8), uchar(rgb), uchar(255)); }

void Set(int character, int held = -1) {
  if (PortCharacters::Game(character) != 1 || !PortPrimePirates::Trooper(PortCharacters::Number(character))) {
    return;
  }
  // CSpacePirate's by weapon, with the beams' order; Phazon's is the port's.
  constexpr uint32_t kColours[PortBeamColours::kBeamCount] = {0xFDEF56, 0xFFFFFF, 0xC60EFF, 0xFE0028, 0x2882FF};
  constexpr int kPhazon = 4;
  const int number = PortCharacters::Number(character);
  int beam = number == 9 ? kPhazon : 0;
  uint32_t colour = kColours[beam];
  if (PortCharacters::TrooperLights() && gpGameState != nullptr) {
    beam = std::clamp(held >= 0 ? held : int(gpGameState->GetPlayerState()->GetCurrentBeam()), 0,
                      PortBeamColours::kBeamCount - 1);
    // The Phazon Trooper's Power Beam is blue, whoever holds the gun.
    colour = PortBeamColours::ShownColour(beam).value_or(number == 9 && beam == 0 ? kColours[kPhazon] : kColours[beam]);
  }
  gpRender->SetGXRegister1Color(Colour(colour));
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

void SetGun(int beam) { Set(PortCharacters::Armed(), beam); }

Enemy::Enemy(int beam, uint32_t cmdl, const CCubeModel* model) {
  const std::optional<uint32_t> colour =
      PortCharacters::TrooperLights() ? PortBeamColours::ChosenColour(beam) : std::nullopt;
  if (!colour) {
    return;
  }
  // The disc's models: the Power Trooper's lights are times the register, the Ice Trooper's are grey and can
  // be, and the other two have their colour, purple and red, in the textures.
  switch (cmdl) {
  case 0x45E6DE5B:
    CCubeModel::PortSetLightRegister(model);
    break;
  case 0x5EB5ADFA:
    CCubeModel::PortSetLightRegister(model, 2);
    break;
  case 0x202AC74C:
    CCubeModel::PortSetLightRegister(model, 0);
    break;
  case 0xF8691B86:
    break;
  default:
    // A mod's: Remastered's glow has a term of its own.
    m_scope.emplace(PortBeamColours::kTrooper + beam, true);
    return;
  }
  gpRender->SetGXRegister1Color(Colour(*colour));
}
Enemy::~Enemy() { CCubeModel::PortSetLightRegister(nullptr); }
} // namespace PortTrooperLights
