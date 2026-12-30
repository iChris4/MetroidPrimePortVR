#pragma once

#include <cstdint>
#include <string>

// Who is played, and with whose arms: one list of the characters of every game's import, chosen for
// all the suits or for each, for the game, the menu and the mod loader (port_mods.cpp).
namespace PortCharacters {

// A character is 100 times its game (kGames) plus its number there: PortPrimePirates::kForms,
// PortEchoesSuits::kForms, PortPrime3Suits::kCharacters, PortHunters::kNames and PortOtherM::kNames. 0 is Samus, and a game's own hundred a
// pirate, a hunter or a character of that game for each suit.
// Samus' own suits, by the game they are of: her bodies, Morph Balls, left arms and arm cannon.
enum ESamus {
  kSamus = 0,      // Prime's, as Remastered's mod has them when it is on
  kSamusPrime = 1, // the same: an old setting
  kSamusEchoes = 2,
  kSamusPrime3 = 3,
  kSamusHunters = 4, // one of PortHunters' characters
  kSamusOtherM = 5,  // two of PortOtherM's, the Varia Suit from the Varia on
  kSamusDread = 6,
  kSamusRemastered = 7,
};
inline constexpr int kSamusCount = 8;
constexpr bool IsSamus(int character) { return character < 100; }
// The mod those suits are from, empty for none.
const char* SamusMod(int samus);
// Whether a mod of the port's own only has characters to pick, so that it loads whenever it is there
// (mods_disabled or not) and shows only what is picked.
bool LoadsByChoice(const std::string& mod);
// Characters whose arm is the same as another's are one in the lists of arms: that other, or itself.
int SameArm(int part, int character);
const char* ArmName(int part, int character);

inline constexpr struct {
  const char* name;
  const char* mod;
} kGames[] = {{"", ""},
              {"Metroid Prime", "prime-pirates"},
              {"Metroid Prime 2: Echoes", "echoes-suits"},
              {"Metroid Prime 3: Corruption", "prime3-suits"},
              {"Metroid Prime Hunters", "hunters"},
              {"Metroid: Other M", "other-m"}};
inline constexpr int kGameCount = int(sizeof(kGames) / sizeof(kGames[0]));
constexpr int Game(int character) { return character / 100; }
constexpr int Number(int character) { return character % 100; }
constexpr int ShadowPirate() { return 106; }
// One of its characters for each suit: its hundred, and its hundred plus this for the Federation's of
// Corruption and Other M.
inline constexpr int kFederation = 99;
constexpr bool IsSet(int character) { return character >= 100 && (Number(character) == 0 || Number(character) == kFederation); }
int OfSuit(int character, int suit); // which that is; any other is itself
// The CMDL id of the import for the body served under Prime's `cmdl`, or 0.
uint32_t ServedBody(uint32_t cmdl);
int ServedCharacter(uint32_t cmdl); // whose that is, or 0
// How many characters that game has: 1 to Count(game).
int Count(int game);
const char* Name(int character);
bool Known(int character); // one of those, or a set

// The body, and the two arms of the first person. Suits as PortPrime3Suits::kSuitNames.
enum Part { kBody, kLeftArm, kGun, kPartCount };
inline constexpr int kEverySuit = -1; // for `suit`: the choice for those without one of their own
inline constexpr int kSame = -1;      // for a suit: that choice
inline constexpr int kOwn = -2;       // for an arm: the body's
// The settings character, character_left_arm and character_gun_arm, and each with _power, _varia,
// _gravity and _phazon. From the next time the mods load.
void Set(Part part, int suit, int character);
int Get(Part part, int suit);
// What they come to for a suit: a character, or 0.
int Wanted(Part part, int suit);
bool Wants(int character); // for any part of any suit
// Prime's pirate for each suit gives way to the Flying Pirate in the first two once the Space Jump Boots are
// there. He is loaded with them, in the place of the Fusion Suit (kFlyingBody), and drawn by asking for that
// suit: `suit` is a CPlayerState::EPlayerSuit that is not a Fusion one, and what comes back is kFlyingSuit or itself.
inline constexpr int kFlyingSuit = 4;
void SetSpaceJump(bool has);
int LookSuit(int part, int suit);
bool Flies(int part, int suit); // whether that suit's, as the mods last loaded, does
// Those of the Fusion Suit, as PortEchoesSuits::kDarkBodies' and PortArms::kLeftArms'.
inline constexpr struct {
  uint32_t cinf, cmdl, cskr;
} kFlyingBody[] = {{0x19C53902, 0x33933FE9, 0x58BC903F}, {0xA496DA02, 0x39801E33, 0x52AFB1E5}, {0xF76E70A6, 0x0950C79D, 0x627F684B}};
inline constexpr uint32_t kFlyingArm = 0x1DA3DCEB, kFlyingArmSkin = 0x768C733D;
void Load();
int Loaded(Part part, int suit); // as the mods last loaded
bool Applied();
// The settings of before there was one list: prime_pirate, echoes_dark_samus and prime3_character,
// alone (suit kEverySuit) or by suit.
void SetOld(int game, int suit, int value);

// Its CMDL and CSKR on that skeleton of Samus' (PortEchoesSuits::kDarkBodies), 0 for Samus.
uint32_t BodyId(int character, uint32_t cinf);
uint32_t SkinId(int character, uint32_t cinf);

// The Shadow Pirate fades from sight now and then (setting shadow_pirate_cloak, on by default): how
// solid it is at `seconds`, 1 for the bodies and guns of others.
void SetCloak(bool on);
bool Cloak();
void ClearCloaked();
void AddCloaked(uint32_t id); // a body's CMDL or a gun's ANCS
float CloakAlpha(uint32_t id, float seconds);

// Prime's troopers' lights take the colour of the beam selected, the picked one or the other game's when there
// is one (setting trooper_beam_lights, on by default); off, each has its own.
void SetTrooperLights(bool byBeam);
bool TrooperLights();

// Whose weapon the first person has, as the gun last loaded (PortEchoesSuits::GunAncs). Dark Samus' and the
// Phazon Trooper's Power Beam is blue (port_beam_colours.h).
void SetArmed(int character);
int Armed();
bool BluePowerBeam();

} // namespace PortCharacters
