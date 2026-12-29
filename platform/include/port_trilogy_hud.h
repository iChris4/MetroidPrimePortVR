#pragma once

// Metroid Prime Trilogy's HUD and radial beam and visor menus on a GameCube disc.
//
// The code for both is in the port (CSamusHud, CHudRadialSelect), but their frames are only on the
// Wii disc. The import copies those frames, the HUD's text and what they use (models, textures,
// fonts) off the player's own Trilogy image into the mod folder "trilogy-hud", which the mod loader
// serves (docs/MODS.md). Nothing of it ships with the port. A resource the GameCube disc has under
// the same id with other contents gets an id of its own, so nothing of the disc's changes.

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace PortTrilogyHud {

inline constexpr const char* kModName = "trilogy-hud";
constexpr uint32_t FourCC(const char (&text)[5]) {
  return uint32_t(uint8_t(text[0])) << 24 | uint32_t(uint8_t(text[1])) << 16 | uint32_t(uint8_t(text[2])) << 8 |
         uint32_t(uint8_t(text[3]));
}

// What the import looks for by name, and the id it gives each, so the game finds it without one.
struct Root {
  const char* name;
  uint32_t type;
  uint32_t id;
  bool visor = false; // one visor's (or the Morph Ball's) frame
};
inline constexpr Root kRoots[] = {
    {"FRME_VisorSelect", FourCC("FRME"), FourCC("PRV1")}, {"FRME_BeamSelect", FourCC("FRME"), FourCC("PRB1")},
    {"FRME_BaseHud", FourCC("FRME"), FourCC("PRH0")},     {"FRME_Helmet", FourCC("FRME"), FourCC("PRH1")},
    {"FRME_CombatHud", FourCC("FRME"), FourCC("PRH2"), true},   {"FRME_XRayHudNew", FourCC("FRME"), FourCC("PRH3"), true},
    {"FRME_ScanHud", FourCC("FRME"), FourCC("PRH4"), true},     {"FRME_ThermalHud", FourCC("FRME"), FourCC("PRH5"), true},
    {"FRME_BallHud", FourCC("FRME"), FourCC("PRH6"), true},     {"FRME_ScanHudFlat", FourCC("FRME"), FourCC("PRH7"), true},
    {"STRG_Hud", FourCC("STRG"), FourCC("PRHS")},
};
// The root of that name; null when there is none.
const Root* FindRoot(const char* name);

// The HUD's parts, each the GameCube's or Trilogy's (PortDebug::TrilogyHudPart): the visors, by
// EHudState, then the helmet with the base frame and the menus.
enum Part { kPart_Combat, kPart_XRay, kPart_Thermal, kPart_Scan, kPart_Ball, kPart_Base, kPartCount };

// Whether the running game's helmet, base frame and menus are Trilogy's: a Trilogy disc, or the
// import with the setting on (PortDebug::TrilogyHud) when the HUD was made (CSamusHud.cpp).
bool Shown();
// The same of the visor's frame, when it was last loaded.
bool VisorShown();

// A PAK's named resources ("FRME_BeamSelect" -> type and id). False when the header is cut short.
struct Named {
  uint32_t type = 0;
  uint32_t id = 0;
};
bool ParsePakNames(const uint8_t* data, size_t size, std::map<std::string, Named>& out);

struct Io {
  // The Trilogy image: the type of an id a frame or model can use (CMDL, TXTR, FONT; 0 for none),
  // and a resource, decompressed.
  std::function<uint32_t(uint32_t id)> wiiType;
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> wii;
  // The GameCube disc.
  std::function<bool(uint32_t id)> discHas;
  // A picture of a button, which the disc's own stands for: Trilogy has the Wii Remote's under the
  // same id, and the port shows the player's key or button over the disc's (port_prompts.h).
  std::function<bool(uint32_t id)> prompt;
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> disc;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
};
// A resource to bring over: its type and id on the image, and its id in the mod.
struct Wanted {
  uint32_t type = 0;
  uint32_t from = 0;
  uint32_t to = 0;
};
// Writes `wanted` and what they use. True on success, with how many files; else `error` says why.
bool Convert(const Io& io, const std::vector<Wanted>& wanted, int& files, std::string& error);

struct State {
  bool running = false;
  bool finished = false; // a run ended; ok and message are its result
  bool ok = false;
  std::string message;
};
// Imports from the Trilogy image at `path` in the background, then its languages when none were
// imported before (PortPalLanguages). False when a run is already going.
bool Start(const std::string& path);
State Status();
// Whether the import is in the mods folder.
bool Installed();
// Deletes the mod folder; a loaded one is served until the next reload.
bool Remove();

} // namespace PortTrilogyHud
