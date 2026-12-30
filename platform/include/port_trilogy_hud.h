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
// The scan visor's ring and brackets round what it points at. Apart from the HUD's: an import made
// before them lacks them.
inline constexpr Root kScanRoots[] = {
    {"CMDL_ScanReticleRing", FourCC("CMDL"), FourCC("PRR0")},
    {"CMDL_ScanReticleBracket", FourCC("CMDL"), FourCC("PRR1")},
    {"CMDL_ScanReticleProgress", FourCC("CMDL"), FourCC("PRR2")},
};
// The aiming cursor and the lock-on's rings, in CCompoundTargetReticle's order (port_trilogy_hud's Aim).
inline constexpr Root kAimRoots[] = {
    {"CMDL_CombatAimingCenter", FourCC("CMDL"), FourCC("PRA0")}, {"CMDL_CombatAimingArm", FourCC("CMDL"), FourCC("PRA1")},
    {"CMDL_OrbitLockArm", FourCC("CMDL"), FourCC("PRA2")},       {"CMDL_OrbitLockTech", FourCC("CMDL"), FourCC("PRA3")},
    {"CMDL_OrbitLockBrackets", FourCC("CMDL"), FourCC("PRA4")},  {"CMDL_OrbitLockBase", FourCC("CMDL"), FourCC("PRA5")},
    {"CMDL_OffScreen", FourCC("CMDL"), FourCC("PRA6")},
};
// The pause screen's console, which is a Wii (RS5.pak has it under the GameCube's id), and its panels.
inline constexpr Root kConsole = {"CMDL_GameCube", FourCC("CMDL"), FourCC("PRW0")};
inline constexpr Root kPause = {"FRME_PauseScreen", FourCC("FRME"), FourCC("PRP0")};
// Trilogy's movies, each under the GameCube one's name in a mod of their own.
inline constexpr const char* kMenuModName = "trilogy-menu";
struct Movie {
  const char* name;    // the GameCube's, in Video/
  const char* trilogy; // on the image
};
inline constexpr Movie kMovies[] = {
    {"00_first_start.thp", "fe/Video/mp1/Mp1_wii_Titles_To_Logo.thp"},
    {"01_startloop.thp", "fe/Video/mp1/Mp1_wii_Logo_Loop.thp"},
    {"02_start_fileselect_A.thp", "fe/Video/mp1/Mp1_wii_Logo_To_Main.thp"},
    {"03_fileselectloop.thp", "fe/Video/mp1/Mp1_wii_Main_Menu_Loop.thp"},
    {"04_fileselect_playgame_A.thp", "fe/Video/mp1/Mp1_wii_Main_To_Game.thp"},
    {"06_fileselect_GBA.thp", "fe/Video/mp1/Mp1_wii_Main_Menu_Loop.thp"},
    {"07_GBAloop.thp", "fe/Video/mp1/Mp1_wii_Main_Menu_Loop.thp"},
    {"08_GBA_fileselect.thp", "fe/Video/mp1/Mp1_wii_Main_Menu_Loop.thp"},
    {"attract0.thp", "fe/Video/mp1/Attract01.thp"},
    {"attract1.thp", "fe/Video/mp1/Attract02.thp"},
    // Its own endings and game over; the credits' and the gallery's movies are the disc's.
    {"AfterCredits.thp", "MP1/Video/AfterCredits.thp"},
    {"SpecialEnding.thp", "MP1/Video/SpecialEnding.thp"},
    {"losegame.thp", "MP1/Video/losegame.thp"},
    {"win_bad_begin.thp", "MP1/Video/win_bad_begin.thp"},
    {"win_bad_loop.thp", "MP1/Video/win_bad_loop.thp"},
    {"win_bad_end.thp", "MP1/Video/win_bad_end.thp"},
    {"win_good_begin.thp", "MP1/Video/win_good_begin.thp"},
    {"win_good_loop.thp", "MP1/Video/win_good_loop.thp"},
    {"win_good_end.thp", "MP1/Video/win_good_end.thp"},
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
// Whether the scan visor is Trilogy's: its lens in place of the dark surround, and no window until
// something is scanned.
bool ScanVisor();
// Whether the crosshair, the lock-on and its zones are Trilogy's: a Trilogy disc, or the import with the
// setting on when the game's reticle was made (CTargetReticles.cpp).
bool Aim();
// Whether the import has that one.
bool Has(const Root& root);
// Whether the movie at that path is one of the loaded trilogy-menu mod's; its 640x448 ones are shown 16:9.
bool IsMenuMovie(const char* path);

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
// Whether the import is in the mods folder, and whether it has all this build's does.
bool Installed();
bool Complete();
bool MenuInstalled();
// Deletes the mod folders; a loaded one is served until the next reload.
bool Remove();

} // namespace PortTrilogyHud
