#pragma once

// Metroid Prime Trilogy's radial beam and visor menus on a GameCube disc.
//
// The menus' code is in the port (CHudRadialSelect), but the two frames they draw, FRME_BeamSelect
// and FRME_VisorSelect, are only on the Wii disc. The import copies those two and what they use
// (models, textures, fonts) off the player's own Trilogy image into the mod folder
// "trilogy-radial-menus", which the mod loader serves (docs/MODS.md). Nothing of it ships with the
// port. A resource the GameCube disc has under the same id with other contents gets an id of its
// own, so nothing of the disc's changes.

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace PortTrilogyRadial {

inline constexpr const char* kModName = "trilogy-radial-menus";
// The ids the import gives the two frames, so the game finds them without a name.
inline constexpr uint32_t kVisorFrame = 0x50525631; // "PRV1"
inline constexpr uint32_t kBeamFrame = 0x50524231;  // "PRB1"
inline constexpr const char* kVisorName = "FRME_VisorSelect";
inline constexpr const char* kBeamName = "FRME_BeamSelect";

constexpr uint32_t FourCC(const char (&text)[5]) {
  return uint32_t(uint8_t(text[0])) << 24 | uint32_t(uint8_t(text[1])) << 16 | uint32_t(uint8_t(text[2])) << 8 |
         uint32_t(uint8_t(text[3]));
}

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
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> disc;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
};
// Writes the frames `visor` and `beam` (Trilogy's ids) and what they use. True on success, with
// how many files; else `error` says why.
bool Convert(const Io& io, uint32_t visor, uint32_t beam, int& files, std::string& error);

struct State {
  bool running = false;
  bool finished = false; // a run ended; ok and message are its result
  bool ok = false;
  std::string message;
};
// Imports from the Trilogy image at `path` in the background. False when a run is already going.
bool Start(const std::string& path);
State Status();
// Whether the import is in the mods folder.
bool Installed();
// Deletes the mod folder; a loaded one is served until the next reload.
bool Remove();

} // namespace PortTrilogyRadial
