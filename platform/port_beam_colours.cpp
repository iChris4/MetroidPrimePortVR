// Beam colour customisation (port_beam_colours.h).

#include "port_beam_colours.h"

#include "port_characters_mod.h"
#include "port_debug.h"

#include <dolphin/gx/GXExtra.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace PortBeamColours {
namespace {

struct Beam {
  const char* key;
  const char* name;
  uint32_t reference;
};

// The saturated texels' mean hue and saturation of each beam's glow textures, at value 1:
// Power 2BA2C91C/683B5A1C (h 31 and 56), Ice 2EE307AE/142BF3A2, Wave 73934A6F/DCA4E794,
// Plasma E58C24C1/20BEA729, Phazon 3FC8598C/3F4AD85A/24244332/B86EB9FA.
constexpr std::array<Beam, kBeamCount> kBeams = {{
    {"power", "Power Beam", 0xFFC933},
    {"ice", "Ice Beam", 0xA3E0FF},
    {"wave", "Wave Beam", 0xB299FF},
    {"plasma", "Plasma Beam", 0xFF210D},
    {"phazon", "Phazon Beam", 0x38A5FF},
}};

std::array<std::optional<uint32_t>, kBeamCount> sPicks;
bool sSuppressed = false;
int sBeam = -1;
bool sGlowOnly = false;

struct Rgb {
  double r, g, b;
};

Rgb Unpack(uint32_t rgb) {
  return {double((rgb >> 16) & 0xFF) / 255.0, double((rgb >> 8) & 0xFF) / 255.0, double(rgb & 0xFF) / 255.0};
}

// The chroma (the colour less its grey) as an angle about the grey axis from red, its length over the
// grey (a saturation that a scale of the colour keeps), and the HSV value.
struct Polar {
  double angle, sat, value;
};

Polar ToPolar(const Rgb& c) {
  const double grey = (c.r + c.g + c.b) / 3.0;
  const double x = c.r - grey;
  const double y = c.g - grey;
  const double z = c.b - grey;
  // Coordinates in the plane normal to (1,1,1): along (2,-1,-1)/sqrt6 and (0,1,-1)/sqrt2.
  const double u = (2.0 * x - y - z) / std::sqrt(6.0);
  const double v = (y - z) / std::sqrt(2.0);
  const double length = std::sqrt(u * u + v * v);
  return {std::atan2(v, u), grey > 0.0 ? length / grey : 0.0, std::max({c.r, c.g, c.b})};
}

void Apply(int beam, bool glowOnly) {
  float rows[3][3];
  if (beam >= 0 && !sSuppressed && Matrix(beam, rows)) {
    GXSetColorMatrix(rows, glowOnly ? GX_TRUE : GX_FALSE);
  } else {
    GXSetColorMatrix(nullptr, GX_FALSE);
  }
}

}  // namespace

const char* Key(int beam) { return beam >= 0 && beam < kBeamCount ? kBeams[beam].key : ""; }
const char* Name(int beam) { return beam >= 0 && beam < kBeamCount ? kBeams[beam].name : ""; }

uint32_t DefaultColour(int beam) { return beam >= 0 && beam < kBeamCount ? kBeams[beam].reference : 0xFFFFFF; }

std::optional<uint32_t> Colour(int beam) {
  return beam >= 0 && beam < kBeamCount ? sPicks[beam] : std::nullopt;
}

void SetColour(int beam, std::optional<uint32_t> rgb) {
  if (beam >= 0 && beam < kBeamCount) {
    sPicks[beam] = rgb ? std::optional<uint32_t>(*rgb & 0xFFFFFFu) : std::nullopt;
  }
}

namespace {

// Takes one colour to the other.
void Turn(uint32_t reference, uint32_t picked, float rows[3][3]) {
  const Polar from = ToPolar(Unpack(reference));
  const Polar to = ToPolar(Unpack(picked));
  // M = v (G + s R(theta) (I - G)), G the projection onto grey (all 1/3), R the rotation about it.
  const double theta = to.sat > 0.0 ? to.angle - from.angle : 0.0;
  const double s = from.sat > 0.0 ? to.sat / from.sat : 0.0;
  const double v = from.value > 0.0 ? to.value / from.value : 0.0;
  const double c = std::cos(theta);
  const double sn = std::sin(theta) / std::sqrt(3.0);
  const double t = (1.0 - c) / 3.0;
  // Rodrigues' rotation about k = (1,1,1)/sqrt3: c I + sin [k]x + (1 - c) k k^T.
  const double rot[3][3] = {
      {c + t, t - sn, t + sn},
      {t + sn, c + t, t - sn},
      {t - sn, t + sn, c + t},
  };
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      // R (I - G) = R - G, since R keeps grey.
      const double g = 1.0 / 3.0;
      rows[i][j] = float(v * (g + s * (rot[i][j] - g)));
    }
  }
}

// The same, as bright: a turn to a pale colour from a deep one (Plasma's red) keeps its grey, a
// third of its brightness, so the rows are scaled until the reference reaches the picked colour.
void TurnBright(uint32_t reference, uint32_t picked, float rows[3][3]) {
  Turn(reference, picked, rows);
  const Rgb from = Unpack(reference);
  double top = 0.0;
  for (int i = 0; i < 3; ++i) {
    top = std::max(top, rows[i][0] * from.r + rows[i][1] * from.g + rows[i][2] * from.b);
  }
  const double gain = top > 0.0 ? std::max(ToPolar(Unpack(picked)).value / top, 1.0) : 1.0;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      rows[i][j] = float(rows[i][j] * gain);
    }
  }
}

struct Look {
  uint32_t shot, door; // 0 = the game's
};
// By game (Prime 2, Prime 3) and beam (Power, Ice, Wave, Plasma, Phazon), from each cannon's own glow textures. Echoes'
// Ice is its Dark Beam, Wave its Annihilator, Plasma its Light Beam; Corruption's blue, green and red
// looks go to Ice, Wave and Plasma. A door as blue as the ones any beam opens would pass for one.
constexpr Look kLooks[2][kBeamCount] = {
    {{0, 0}, {0xC212FF, 0xA62BFF}, {0xEAF5E0, 0xC4CCC0}, {0xFFDC60, 0xFFDC60}, {0, 0}},
    {{0, 0}, {0x2B99FF, 0}, {0x62FF2C, 0x62FF2C}, {0xFF551D, 0xFF551D}, {0xC8FF20, 0}},
};

// The disc's beam doors: the shield's two models, the force field's colour texture, and the mean of
// the shield's texture at full value.
struct Door {
  uint32_t cmdl, vertical, colour, reference;
  int beam;
};
constexpr Door kDoors[] = {
    {0x59649E9D, 0xB7A8A4C9, 0xBE4CD99D, 0xFFFFFF, 1},
    {0x33188D1B, 0x095B0B93, 0xF68DF7F1, 0xBF99FF, 2},
    {0xBBBA1EC7, 0xDEAF0118, 0xFC095F6C, 0xFF502C, 3},  // the vertical one is port_custom_res.h's
};

int sGame = kPrime;

// Dark Samus' and the Phazon Trooper's Power Beam, with no colour picked for it.
constexpr uint32_t kBluePower = 0x3C96FF;
bool BlueNow(int beam) {
  return beam == 0 && !sPicks[0] && PortCharacters::BluePowerBeam() && !PortDebug::OriginalExperience();
}

uint32_t GameLook(int beam, uint32_t Look::*part) {
  return sGame != kPrime && beam >= 0 && beam < kBeamCount ? kLooks[sGame - 1][beam].*part : 0;
}

// What is grey has no hue to turn: its brightness takes the colour.
void Paint(uint32_t colour, float rows[3][3]) {
  const Rgb rgb = Unpack(colour);
  const double channels[3] = {rgb.r, rgb.g, rgb.b};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      rows[i][j] = float(channels[i] / 3.0);
    }
  }
}

bool DoorMatrix(int beam, float rows[3][3]) {
  const std::optional<uint32_t> colour = DoorColour(beam);
  const auto door = std::find_if(std::begin(kDoors), std::end(kDoors), [beam](const Door& d) { return d.beam == beam; });
  if (!colour || door == std::end(kDoors)) {
    return false;
  }
  if (door->reference != 0xFFFFFF) {
    TurnBright(door->reference, *colour, rows);
    return true;
  }
  Paint(*colour, rows); // the Ice doors
  return true;
}

bool TrooperMatrix(int beam, float rows[3][3]) {
  const std::optional<uint32_t> colour = ChosenColour(beam);
  if (!colour || beam >= int(std::size(kTrooperColours))) {
    return false;
  }
  if (kTrooperColours[beam] == 0xFFFFFF) {
    Paint(*colour, rows);
  } else {
    TurnBright(kTrooperColours[beam], *colour, rows);
  }
  return true;
}

}  // namespace

void SetGameColours(int game) { sGame = game > kPrime && game < kGameCount ? game : kPrime; }
int GameColours() { return sGame; }

std::optional<uint32_t> DoorColour(int beam) {
  const uint32_t colour = PortDebug::OriginalExperience() ? 0 : GameLook(beam, &Look::door);
  return colour != 0 ? std::optional<uint32_t>(colour) : std::nullopt;
}

std::optional<uint32_t> ShownColour(int beam) {
  return BlueNow(beam) ? std::optional<uint32_t>(kBluePower) : ChosenColour(beam);
}

std::optional<uint32_t> ChosenColour(int beam) {
  if (beam < 0 || beam >= kBeamCount || PortDebug::OriginalExperience()) {
    return std::nullopt;
  }
  if (sPicks[beam]) {
    return sPicks[beam];
  }
  const uint32_t shot = GameLook(beam, &Look::shot);
  return shot != 0 ? std::optional<uint32_t>(shot) : std::nullopt;
}

int DoorOfModel(uint32_t cmdl) {
  for (const Door& door : kDoors) {
    if (cmdl == door.cmdl || cmdl == door.vertical) {
      return kDoor + door.beam;
    }
  }
  return -1;
}

int DoorOfTexture(uint32_t txtr) {
  for (const Door& door : kDoors) {
    if (txtr == door.colour) {
      return kDoor + door.beam;
    }
  }
  return -1;
}

bool GunMatrix(int beam, float rows[3][3]) {
  if (BlueNow(beam)) {
    TurnBright(kBeams[beam].reference, kBluePower, rows);
    return true;
  }
  if (beam < 0 || beam >= kBeamCount || PortDebug::OriginalExperience()) {
    return false;
  }
  // A character's weapon has its lights in Prime's colours: they follow the shots'. A Samus' has her game's.
  if (const uint32_t shot = GameLook(beam, &Look::shot);
      !sPicks[beam] && shot != 0 && !PortCharacters::IsSamus(PortCharacters::Armed())) {
    TurnBright(kBeams[beam].reference, shot, rows);
    return true;
  }
  if (!sPicks[beam] || *sPicks[beam] == kBeams[beam].reference) {
    return false;
  }
  Turn(kBeams[beam].reference, *sPicks[beam], rows);
  return true;
}

bool Matrix(int beam, float rows[3][3]) {
  if (beam >= kTrooper) {
    return TrooperMatrix(beam - kTrooper, rows);
  }
  if (beam >= kDoor) {
    return DoorMatrix(beam - kDoor, rows);
  }
  if (beam >= 0 && beam < kBeamCount && !sPicks[beam] && !PortDebug::OriginalExperience()) {
    if (const uint32_t shot = GameLook(beam, &Look::shot); shot != 0) {
      TurnBright(kBeams[beam].reference, shot, rows);
      return true;
    }
  }
  return GunMatrix(beam, rows);
}

void TintRgb(int beam, float rgb[3]) {
  float rows[3][3];
  if (!Matrix(beam, rows)) {
    return;
  }
  const float in[3] = {rgb[0], rgb[1], rgb[2]};
  for (int i = 0; i < 3; ++i) {
    rgb[i] = std::clamp(rows[i][0] * in[0] + rows[i][1] * in[1] + rows[i][2] * in[2], 0.f, 1.f);
  }
}

void SetSuppressed(bool suppressed) { sSuppressed = suppressed; }

Scope::Scope(int beam, bool glowOnly) : mPrevBeam(sBeam), mPrevGlowOnly(sGlowOnly) {
  if (beam < 0 && beam != kNoTint) {
    return;
  }
  sBeam = beam < 0 ? -1 : beam;
  sGlowOnly = glowOnly;
  if (sBeam != mPrevBeam || sGlowOnly != mPrevGlowOnly) {
    Apply(sBeam, sGlowOnly);
  }
}

Scope::~Scope() {
  if (sBeam != mPrevBeam || sGlowOnly != mPrevGlowOnly) {
    sBeam = mPrevBeam;
    sGlowOnly = mPrevGlowOnly;
    Apply(sBeam, sGlowOnly);
  }
}

int Current() { return sBeam; }

void Reapply() { Apply(sBeam, sGlowOnly); }

}  // namespace PortBeamColours
