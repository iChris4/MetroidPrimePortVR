#include "port_characters_mod.h"

#include "port_dread_samus_mod.h"
#include "port_echoes_suits_mod.h"
#include "port_hunters_mod.h"
#include "port_other_m_mod.h"
#include "port_prime3_suits_mod.h"
#include "port_prime_pirates_mod.h"
#include "port_remastered_import.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>

namespace PortCharacters {
namespace {
constexpr int kSuits = PortPrime3Suits::kSuitCount;
struct Choice {
  int all;
  int suits[kSuits] = {kSame, kSame, kSame, kSame};
  int loaded[kSuits] = {};
};
Choice sChoices[kPartCount] = {{kSamus}, {kOwn}, {kOwn}};
bool sTrooperLights = true;
bool sCloak = true;
int sArmed = kSamus;
bool sSpaceJump = false;
bool sFlies[kPartCount][kSuits] = {}; // loaded as the pirate that flies with the boots
std::set<uint32_t> sCloaked;
} // namespace

bool Known(int character) {
  const int game = Game(character);
  return (character >= 0 && character < kSamusCount) || character == 399 || character == 599 || (character > 0 && game >= 1 && game < kGameCount && Number(character) <= Count(game));
}

int Count(int game) {
  switch (game) {
  case 1: return PortPrimePirates::kFormCount - 1;
  case 2: return PortEchoesSuits::kFormCount - 1;
  case 3: return PortPrime3Suits::kCharacterCount;
  case 4: return PortHunters::kCount;
  case 5: return PortOtherM::kCount;
  default: return 0;
  }
}

const char* Name(int character) {
  if (IsSamus(character) || !Known(character)) {
    static constexpr const char* kSamusNames[] = {
        "Prime 1 (Normal)", "Prime 1 (Normal)", "Samus (Prime 2: Echoes)", "Samus (Prime 3: Corruption)",
        "Samus (Hunters)",   "Samus (Other M)", "Samus (Dread)",           "Samus (Prime Remastered)"};
    return Known(character) ? kSamusNames[character] : kSamusNames[0];
  }
  const int number = Number(character);
  if (number == kFederation) {
    return "A Federation soldier for each suit";
  }
  if (number == 0) {
    return Game(character) == 5   ? "A character for each suit"
           : Game(character) == 4 ? "A hunter for each suit"
                                  : "A pirate for each suit";
  }
  return Game(character) == 1   ? PortPrimePirates::kForms[number]
         : Game(character) == 2 ? PortEchoesSuits::kForms[number]
         : Game(character) == 3 ? PortPrime3Suits::kCharacters[number - 1]
         : Game(character) == 4 ? PortHunters::kNames[number - 1]
                                : PortOtherM::kNames[number - 1];
}

const char* SamusMod(int samus) {
  switch (samus) {
  case kSamusEchoes: return PortEchoesSuits::kModName;
  case kSamusPrime3: return PortPrime3Suits::kModName;
  case kSamusHunters: return PortHunters::kModName;
  case kSamusOtherM: return PortOtherM::kModName;
  case kSamusDread: return PortDreadSamus::kModName;
  case kSamusRemastered: return PortRemastered::kImportModName;
  default: return "";
  }
}
bool LoadsByChoice(const std::string& mod) {
  for (int game = 1; game < kGameCount; ++game) {
    if (mod == kGames[game].mod) {
      return true;
    }
  }
  return mod == PortDreadSamus::kModName;
}

int SameArm(int part, int character) {
  struct Same {
    int first, last, as;
    int part; // kPartCount for both arms
  };
  // Those that differ in colour at most: the Troopers' of Prime, its Flying and Aqua Pirates', Echoes'
  // pirates' with their dark ones', Corruption's with the armoured ones'. The Federation's weapon is one.
  static constexpr Same kSame[] = {
      {109, 109, 102, kPartCount}, {107, 108, 107, kPartCount}, {203, 204, 203, kPartCount},
      {205, 206, 205, kPartCount}, {311, 311, 309, kPartCount}, {312, 312, 310, kPartCount},
      {303, 306, 304, kGun},       {304, 305, 304, kLeftArm},   {506, 506, 504, kGun},
      {505, 506, 505, kLeftArm}};
  for (const Same& same : kSame) {
    if (character >= same.first && character <= same.last && (same.part == kPartCount || same.part == part)) {
      return same.as;
    }
  }
  return character;
}
const char* ArmName(int part, int character) {
  switch (character) {
  case 102: return "Troopers";
  case 107: return "Flying and Aqua Pirates";
  case 203: return "Space Pirate and Dark Pirate";
  case 205: return "Pirate Commandos";
  case 304: return part == kGun ? "Federation arm weapon" : "Federation Troopers";
  case 504: return part == kGun ? "Adam and the heavy soldier" : Name(character);
  case 505: return part == kGun ? Name(character) : "Federation soldiers";
  default: return Name(character);
  }
}

void Set(Part part, int suit, int character) {
  character = character == kSamusPrime ? int(kSamus) : character;
  // Once a trooper for each beam.
  character = Game(character) == 1 && PortPrimePirates::SameTrooper(Number(character)) ? 102 : character;
  Choice& choice = sChoices[part];
  const bool own = character == kOwn && part != kBody;
  if (suit < 0) {
    choice.all = own || Known(character) ? character : part == kBody ? kSamus : kOwn;
  } else if (suit < kSuits) {
    choice.suits[suit] = own || Known(character) ? character : kSame;
  }
}
int Get(Part part, int suit) {
  return suit < 0 ? sChoices[part].all : suit < kSuits ? sChoices[part].suits[suit] : kSame;
}
namespace {
// Before a set comes to one.
int Picked(Part part, int suit) {
  const Choice& choice = sChoices[part];
  const int character = choice.suits[suit] != kSame ? choice.suits[suit] : choice.all;
  return character == kOwn ? Picked(kBody, suit) : character;
}
} // namespace
int Wanted(Part part, int suit) { return OfSuit(Picked(part, suit), suit); }
void SetSpaceJump(bool has) { sSpaceJump = has; }
bool Flies(int part, int suit) { return suit >= 0 && suit < kSuits && sFlies[part][suit]; }
int LookSuit(int part, int suit) {
  // CPlayerState::EPlayerSuit: Power, Gravity, Varia.
  return sSpaceJump && ((suit == 0 && sFlies[part][0]) || (suit == 2 && sFlies[part][1])) ? kFlyingSuit : suit;
}
int OfSuit(int character, int suit) {
  if (character == kSamusHunters) {
    return 403;
  }
  if (character == kSamusOtherM) {
    return suit == 0 ? 501 : 502;
  }
  if (character == 399) {
    return 300 + PortPrime3Suits::kSuitTroopers[suit];
  }
  if (character == 599) {
    return 500 + PortOtherM::kSuitSoldiers[suit];
  }
  if (IsSet(character)) {
    const int game = Game(character);
    return character + (game == 1   ? PortPrimePirates::kSuitForms[suit]
                        : game == 2 ? PortEchoesSuits::kSuitForms[suit]
                        : game == 3 ? PortPrime3Suits::kSuitPirates[suit]
                        : game == 4 ? PortHunters::kSuitForms[suit]
                                    : PortOtherM::kSuitForms[suit]);
  }
  return character;
}
bool Wants(int character) {
  for (int part = 0; part < kPartCount; ++part) {
    for (int suit = 0; suit < kSuits; ++suit) {
      if (Wanted(Part(part), suit) == character) {
        return true;
      }
    }
  }
  return false;
}
void Load() {
  for (int part = 0; part < kPartCount; ++part) {
    for (int suit = 0; suit < kSuits; ++suit) {
      sChoices[part].loaded[suit] = Wanted(Part(part), suit);
      sFlies[part][suit] = suit < 2 && Picked(Part(part), suit) == 100;
    }
  }
}
int Loaded(Part part, int suit) { return sChoices[part].loaded[suit]; }
bool Applied() {
  for (int part = 0; part < kPartCount; ++part) {
    for (int suit = 0; suit < kSuits; ++suit) {
      if (sChoices[part].loaded[suit] != Wanted(Part(part), suit)) {
        return false;
      }
    }
  }
  return true;
}

void SetOld(int game, int suit, int value) {
  // By game, then for all and for each suit; Prime's pirates went over Corruption's people, and those
  // over Echoes'.
  static int sOld[4][kSuits + 1] = {{}, {0, -1, -1, -1, -1}, {0, -1, -1, -1, -1}, {0, -1, -1, -1, -1}};
  if (game < 1 || game > 3 || suit >= kSuits) {
    return;
  }
  sOld[game][suit + 1] = value;
  const auto old = [&](int which, int of) {
    const int form = sOld[which][of + 1] >= 0 ? sOld[which][of + 1] : sOld[which][0];
    const bool bySuit = form == 100 || (which == 3 && form == PortPrime3Suits::kCharacterCount + 1);
    return form <= 0 ? kSamus : which * 100 + (bySuit ? 0 : form);
  };
  int picked[kSuits];
  for (int s = 0; s < kSuits; ++s) {
    picked[s] = kSamus;
    for (const int which : {1, 3, 2}) {
      picked[s] = picked[s] != kSamus ? picked[s] : old(which, s);
    }
  }
  const bool one = std::all_of(std::begin(picked), std::end(picked), [&](int p) { return p == picked[0]; });
  Set(kBody, kEverySuit, one ? picked[0] : kSamus);
  for (int s = 0; s < kSuits; ++s) {
    Set(kBody, s, one ? kSame : picked[s]);
  }
}

uint32_t BodyId(int character, uint32_t cinf) {
  const int number = Number(character);
  switch (number != 0 ? Game(character) : 0) {
  case 1: return PortPrimePirates::BodyId(cinf, number);
  case 2: return PortEchoesSuits::DarkSamusId(cinf, number);
  case 3: return PortPrime3Suits::CharacterId(number - 1, cinf);
  case 4: return PortHunters::BodyId(cinf, number);
  case 5: return PortOtherM::BodyId(cinf, number);
  default: return 0;
  }
}
uint32_t SkinId(int character, uint32_t cinf) {
  const int number = Number(character);
  switch (number != 0 ? Game(character) : 0) {
  case 1: return PortPrimePirates::SkinId(cinf, number);
  case 2: return PortEchoesSuits::DarkSamusSkinId(cinf, number);
  case 3: return PortPrime3Suits::CharacterSkinId(number - 1, cinf);
  case 4: return PortHunters::SkinId(cinf, number);
  case 5: return PortOtherM::SkinId(cinf, number);
  default: return 0;
  }
}

void SetArmed(int character) { sArmed = character; }
int Armed() { return sArmed; }
bool BluePowerBeam() { return sArmed == 109 || sArmed == 201 || sArmed == 202 || sArmed == 301; }

void SetTrooperLights(bool byBeam) { sTrooperLights = byBeam; }
bool TrooperLights() { return sTrooperLights; }

void SetCloak(bool on) { sCloak = on; }
bool Cloak() { return sCloak; }
void ClearCloaked() { sCloaked.clear(); }
void AddCloaked(uint32_t id) { sCloaked.insert(id); }
float CloakAlpha(uint32_t id, float seconds) {
  if (!sCloak || sCloaked.count(id) == 0) {
    return 1.f;
  }
  // Solid for six seconds, a flicker, faint for two and a half, and a flicker back.
  constexpr float kSolid = 6.f, kTurn = 0.6f, kFaint = 2.5f, kLeast = 0.22f;
  const float t = std::fmod(std::max(seconds, 0.f), kSolid + kFaint + 2.f * kTurn);
  if (t < kSolid) {
    return 1.f;
  }
  const float in = (t - kSolid) / kTurn, out = (t - kSolid - kTurn - kFaint) / kTurn;
  if (in >= 1.f && out <= 0.f) {
    return kLeast;
  }
  const float gone = in < 1.f ? in : 1.f - out;
  const bool blink = int(t * 15.f) % 2 != 0;
  return std::clamp(1.f - gone * (1.f - kLeast) - (blink ? 0.3f : 0.f), kLeast, 1.f);
}

} // namespace PortCharacters
