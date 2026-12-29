#pragma once

#include <cstdint>

#include "port_model_variant.h"

// What the game and the mod loader need to know of the "echoes-suits" mod (port_echoes_suits.h, the import that
// makes it), without the import's headers.
namespace PortEchoesSuits {

// The mod's folder in the mods folder, and its stamp: kVersion, then the build's commit. Bump
// kVersion when the output changes.
inline constexpr const char* kModName = "echoes-suits";
inline constexpr const char* kStampName = ".echoes-suits-version";
// 1: Varia, Gravity (Echoes' Dark Suit) and Phazon (its Light Suit), cutscene and in-game bodies.
// 2: the pause screen's doll bodies; the Morph Balls (Varia, Dark as Gravity, Light as Phazon) and
//    the Dark Spider Ball as Gravity's.
// 3: the first-person arms, right and left (grapple).
// 4: the first-person arm cannon and its hologram, under variant ids (Cannon).
// 5: the cannon's Light and Annihilator sets swapped (kGunSets).
// 6: Dark Samus, one body per skeleton under DarkSamusId/DarkSamusSkinId (kDarkBodies).
// 7: the Varia and Light balls also as the Varia and Phazon Spider Balls.
// 8: Dark Samus's Morph Ball (kDarkBall).
// 9: her last form, the see-through one.
// 10: Space Pirates (kForms).
// 11: Echoes' pirates alone; Prime's are the prime-pirates mod.
// 12: the Dark Pirate Commando.
// 13: the arms of Dark Samus and the pirates.
inline constexpr int kVersion = 13;

// The first-person arm cannon (CGunWeapon::LoadGunModels: characters 0 and 1 of each beam's ANCS).
// Echoes' gun and hologram have Prime's ids and are skinned on its own CINF 46ED31E0, the same 50
// joints by name and place as Prime's (only the ids differ), so Prime's gun animations drive them.
// Each goes under the variant id Cannon(id), its material sets reordered by kGunSets: the game
// picks a gun's set by beam (CGunWeapon x20c_shaderIdx).
struct Gun {
  const char* what;  // for the log
  uint32_t cmdl, cskr;
};
inline constexpr uint32_t kGunCinf = 0x46ED31E0;
inline constexpr Gun kGuns[] = {
    {"arm cannon", 0x19AE626C, 0x7281CDBA},
    {"cannon hologram", 0xE6F4DEFC, 0x8DDB712A},
};
// The Echoes material set each Prime beam's gun wears, by CPlayerState::EBeamId (Power, Ice, Wave,
// Plasma, Phazon). Echoes' sets are Power, Dark, Light, Annihilator, then the fifth: Ice wears
// Dark, Wave Annihilator, Plasma Light.
inline constexpr uint32_t kGunSets[] = {0, 1, 3, 2, 4};
// The first-person gun's ANCS of each beam (CPlayerState::EBeamId order). The mod writes a variant
// of each, Cannon(ancs), whose characters 0 (the gun) and 1 (its hologram) are Echoes'.
inline constexpr uint32_t kBeamAncs[] = {0x41B63D84, 0xC1135EA3, 0x02B4357C, 0x6AB61E5E, 0x5E7FF762};
inline constexpr int kCannonKey = 0x4D5032;  // "MP2"
inline uint32_t Cannon(uint32_t id) { return PortModelVariant::Id(id, kCannonKey); }
// The ANCS CGunWeapon::LoadGunModels loads for a beam's ANCS: Cannon(ancs) while the mod serves it
// and the setting echoes_first_person_cannon (SetFirstPersonCannonShown) is on, else ancs.
uint32_t GunAncs(uint32_t ancs, int suit);
// Whether the body served there lets its inside show (Dark Samus' last form): it has no depth of its own
// drawn first then.
bool SeeThrough(uint32_t bodyCmdl);
// Whose arm cannon first person shows that way: 0 Prime's (or Dread's, which covers it), 1 Echoes',
// 2 Corruption's.
int GunGame();
void SetFirstPersonCannonShown(bool shown);
bool FirstPersonCannonShown();

// The Prime body CMDLs the mod writes (PortEchoesSuits::kTargets and kCopies): cutscene Varia,
// Gravity, Phazon, the Tallon Phazon copy, in-game Varia, Gravity, Phazon, then the doll's Varia,
// Gravity, Phazon. While the mod serves one, PortDreadSamus::Replaces holds for it: Echoes' bodies
// carry their own boots and visor. Not their cannon: the right forearm ends bare, and Prime's
// cannon is drawn on it (PortDreadSamus::HasOwnCannon).
inline constexpr uint32_t kBodies[] = {0x776C1A96, 0x57F5C930, 0x2782648E, 0xB333E1D7, 0xE449874A,
                                       0x57489AD3, 0x891E00FD, 0xA602C954, 0x11A5BC8A, 0x5644E7A1};
inline bool IsBody(uint32_t id) {
  for (const uint32_t body : kBodies) {
    if (body == id) return true;
  }
  return false;
}

// Dark Samus (Echoes' ANCS 2B513FD9, character Dark_Samus), converted once per Prime skeleton and
// written as CMDL DarkSamusId(cinf) and CSKR DarkSamusSkinId(cinf) (an id holds one type only).
// While the setting echoes_dark_samus (SetDarkSamus) is a form, the loader serves that pair under
// every body of the skeleton below, the Power Suit's included; the Fusion suits keep theirs. Takes effect when the mods next load.
inline constexpr int kDarkSamusKey = 0x44534D;  // "DSM"
inline constexpr int kDarkSamusSkinKey = 0x44534B;  // "DSK"
// By the setting's value (0: Samus). 1 is the armoured Dark Samus, 2 her last form (ANCS 765330FA's
// Dark_Samus_Form_2); then Echoes' pirates (PortPrime3Suits::ImportPirates).
inline constexpr const char* kForms[] = {
    "Samus", "Dark Samus", "Dark Samus, last form", "Space Pirate", "Dark Pirate", "Pirate Commando",
    "Dark Pirate Commando"};
inline constexpr int kFormCount = int(sizeof(kForms) / sizeof(kForms[0]));
// A pirate for each suit (PortPrime3Suits::kSuitNames), from the weakest to the strongest.
inline constexpr int kBySuit = 100;
inline constexpr int kSuitForms[] = {3, 4, 5, 6};
inline constexpr int kFirstPirate = 3;
constexpr uint32_t DarkSamusId(uint32_t cinf, int form = 1) {
  return PortModelVariant::Id(cinf, kDarkSamusKey + ((form - 1) << 24));
}
constexpr uint32_t DarkSamusSkinId(uint32_t cinf, int form = 1) {
  return PortModelVariant::Id(cinf, kDarkSamusSkinKey + ((form - 1) << 24));
}
struct DarkBody {
  uint32_t cinf;
  uint32_t cmdl, cskr;  // 0: none
};
// Power, Varia, Gravity and Phazon on the cutscene skeleton (with the two copies kCopies names:
// Varia's second skin, Tallon's Phazon body), in game, then on the doll.
inline constexpr DarkBody kDarkBodies[] = {
    {0x19C53902, 0xF39476F2, 0x98BBD924}, {0x19C53902, 0x776C1A96, 0x1C43B540}, {0x19C53902, 0, 0x8C72FDAC},
    {0x19C53902, 0x57F5C930, 0x3CDA66E6}, {0x19C53902, 0x2782648E, 0x4CADCB58}, {0x19C53902, 0xB333E1D7, 0},
    {0xA496DA02, 0x4A1A8FD3, 0x21352005}, {0xA496DA02, 0xE449874A, 0x8F66289C}, {0xA496DA02, 0x57489AD3, 0x3C673505},
    {0xA496DA02, 0x891E00FD, 0xE231AF2B}, {0xF76E70A6, 0xCC25E002, 0xA70A4FD4}, {0xF76E70A6, 0xA602C954, 0xCD2D6682},
    {0xF76E70A6, 0x11A5BC8A, 0x7A8A135C}, {0xF76E70A6, 0x5644E7A1, 0x3D6B4877},
};
// Her Morph Ball (Echoes' ANCS 654A3F97, character Dark_Samus_MorphBall: one joint, so rigid), fit
// once to each Prime ball of PortDreadSamus::kBallTargets as kBalls' are: ANCS DarkBallId(ancs)
// (character 0 on CMDL DarkBallId(cmdl), CSKR DarkBallSkinId(cmdl)) and low-poly CMDL
// DarkBallId(low). While Dark Samus is played, the loader serves them as every suit's ball.
inline constexpr uint32_t kDarkBall = 0x2F2C1E6F;
inline constexpr int kDarkBallKey = 0x445342;      // "DSB"
inline constexpr int kDarkBallSkinKey = 0x445343;  // "DSC"
constexpr uint32_t DarkBallId(uint32_t id) { return PortModelVariant::Id(id, kDarkBallKey); }
constexpr uint32_t DarkBallSkinId(uint32_t id) { return PortModelVariant::Id(id, kDarkBallSkinKey); }
// 0 off, else her form.
void SetDarkSamus(int form);
int DarkSamus();
// A suit's own (settings echoes_dark_samus_power, _varia, _gravity and _phazon), before the one for
// all; -1 for none of its own.
void SetSuitForm(int suit, int form);
int SuitForm(int suit);
// Whether the loaded mods serve what the settings ask for.
bool FormsApplied();

}  // namespace PortEchoesSuits
