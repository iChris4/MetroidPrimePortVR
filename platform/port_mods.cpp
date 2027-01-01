// Mods folder startup (port_mods.h): finds the mods, works out which disc files
// they replace and which PAKs their loose resources patch, and registers the
// result with Aurora's DVD overlays.

#include "port_mods.h"
#include "port_retail_placement.h"
#include "port_env.h"
#include "port_strings.h"
#include "port_paths.h"
#include "port_ball_looks.h"
#include "port_suit_colours.h"
#include "port_remastered_storage.h"

#include "port_debug.h"
#include "port_disc.h"
#include "port_hd_font.h"
#include "port_hud_bars.h"
#include "port_log.h"
#include "port_remastered_import.h"
#include "port_dread_samus_mod.h"
#include "port_echoes_suits_mod.h"
#include "port_prime3_suits_mod.h"
#include "port_characters_mod.h"
#include "port_character_arms_mod.h"
#include "port_prime_pirates_mod.h"
#include "port_hunters_mod.h"
#include "port_other_m_mod.h"
#include "port_room_env.h"
#include "port_room_geo.h"
#include "port_room_effects.h"
#include "port_room_liquid.h"
#include "port_utf8_path.h"

#include <aurora/dvd.h>
#include <aurora/gfx.h>
#include <dolphin/gx.h>
#include <aurora/texture.hpp>
#include <dolphin/dvd.h>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <array>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>
#include <utility>

namespace fs = std::filesystem;

namespace PortMods {
namespace {

Status sStatus;
// Registered with Aurora; filled once, so the pointers handed out stay put.
std::vector<std::shared_ptr<const VirtualFile>> sFiles;
std::vector<std::string> sOverlayNames;

// <id>.dds files, and the textures (by owner) currently drawn from one.
std::unordered_map<uint32_t, std::string> sNativeTextures;
// <MREA id>.roomenv files, by area.
std::unordered_map<uint32_t, std::string> sRoomEnvs;
std::unordered_map<uint32_t, std::string> sMaterialCubes;
std::string sBrdfLut;
// gallery/NNN.jpg files, by file name, so a later mod's picture replaces an earlier one's.
std::map<std::string, std::string> sGallery;
std::vector<std::string> sRoomLods;
std::string sFont;
std::unordered_map<uint32_t, std::string> sRoomGeos;
std::unordered_map<uint32_t, std::string> sRoomLiquids;
std::unordered_map<uint32_t, std::string> sRoomEffects;
std::map<std::pair<uint32_t, uint32_t>, std::string> sResourceProviders;
std::unordered_map<uint32_t, std::string> sRoomEffectsProviders;
uint64_t sResourceGeneration = 0;
// <FRME id>.hudbars files, by frame.
std::unordered_map<uint32_t, std::string> sHudBars;
// The CMDLs the dread-samus mod serves (PortDreadSamus::Replaces).
std::set<uint32_t> sDreadBodies;
std::set<uint32_t> sDreadBalls;
std::set<uint32_t> sDreadLowBalls;
std::set<uint32_t> sDreadCannons;  // first-person cannon variants (PortDreadSamus::FirstPersonCannon)
// The Dread-proportioned CINFs it serves (PortDreadSamus::Skeleton).
std::set<uint32_t> sDreadSkeletons;
// The Prime 3 bodies' own, by the body CMDL they are served under (PortPrime3Suits::SkeletonId).
std::map<uint32_t, uint32_t> sBodySkeletons;
// The CMDLs the echoes-suits or prime3-suits mod serves (PortDreadSamus::Replaces too: its bodies carry their boots
// and visor, though not the suits' cannon).
std::set<uint32_t> sEchoesBodies;
// Of those, the ones Dark Samus stands in for: her body carries her cannon (PortDreadSamus::HasOwnCannon).
std::set<uint32_t> sDarkSamusBodies;
// The beam ANCS whose Echoes cannon variant it serves (PortEchoesSuits::GunAncs).
std::set<uint32_t> sEchoesGuns;
// The game they are from (PortEchoesSuits::GunGame).
int sGunGame = 0;
// The beam ANCS whose Federation weapon it serves, and the bodies whose arm it is drawn on.
std::set<uint32_t> sWeapons;
std::map<std::pair<int, bool>, int> sBallGlows; // PortHunters::OwnBall, by CPlayerState::EPlayerSuit
std::set<uint32_t> sMuzzleBodies; // PortPrime3Suits::OwnMuzzle
// The first-person gun of each suit (PortPrime3Suits::kSuitNames), when it is a character's: the one the
// PortArms::GunId ids are of, or the Federation's weapon.
uint32_t sSuitGun[PortPrime3Suits::kSuitCount + 1] = {}; // the last, of PortCharacters::kFlyingSuit
bool sSuitWeapon[PortPrime3Suits::kSuitCount + 1] = {};
std::map<uint32_t, int> sServedCharacters; // PortCharacters::ServedCharacter
std::map<uint32_t, uint32_t> sServedBodies; // PortCharacters::ServedBody
// PortHunters::BallOf: the hunter whose alternate form (or PortOtherM::BallKey) is each suit's ball, by CPlayerState::EPlayerSuit, the
// setting hunters_smooth_textures and what the mods last loaded with.
int sHunterBalls[4] = {};
bool sHuntersSmooth = false, sHuntersSmoothLoaded = false;
std::set<uint32_t> sArmGuns; // the PortArms::GunId ANCS served
std::set<uint32_t> sSeeThrough;
// thermal.lut: the thermal visor's heat gradient (port_thermal.h).
std::string sThermalLut;
// envfx.bin: Remastered's EnvironmentFX textures (port_envfx_assets.h).
std::string sEnvFx;
// shell.bin: Remastered's silhouette-shell textures (port_shell_assets.h).
std::string sShell;
// icy.bin: Remastered's frozen-enemy material (port_icy_assets.h).
std::string sIcy;
// retailplacements.bin: the transforms objects draw Remastered's per-object retail models through (port_retail_placement.h).
std::string sRetailPlacements;
// effectids.map: the retail effect ids a mod gives a second user its own effect for. Loaded on first use.
std::string sEffectIdMapPath;
std::mutex sEffectIdsMutex;
bool sEffectIdsLoaded = false;
std::map<std::array<uint32_t, 3>, uint32_t> sEffectIds;
struct BoundTexture {
  aurora::texture::ReplacementRegistration registration;
  uint32_t id = 0;
};
std::unordered_map<const void*, BoundTexture> sBoundTextures;
// Reload: the textures that were bound, to bind again from the new set.
std::vector<std::pair<const void*, uint32_t>> sRebind;
bool sOverlaysRegistered = false;
// PortMods<n>.pak files served (ExtraPakCount); never goes down.
int sExtraPaks = 0;

using PortUtf8::ToUtf8;

using PortUtf8::FromUtf8;

using port::EndsWith;
using port::Lower;

// --- Base disc access -------------------------------------------------------

struct BaseFile {
  void* handle = nullptr;
  int64_t pos = -1;
};

void* OpenBase(const VirtualFile& file) {
  void* handle = aurora_dvd_base_open(file.sourceEntry);
  return handle != nullptr ? new BaseFile{handle, -1} : nullptr;
}

int64_t ReadBaseAt(void* opaque, uint64_t offset, uint8_t* buffer, size_t length) {
  auto* file = static_cast<BaseFile*>(opaque);
  if (file->pos != int64_t(offset)) {
    if (aurora_dvd_base_seek(file->handle, int64_t(offset), 0) != int64_t(offset)) {
      file->pos = -1;
      return -1;
    }
    file->pos = int64_t(offset);
  }
  size_t done = 0;
  while (done < length) {
    const int64_t got = aurora_dvd_base_read(file->handle, buffer + done, length - done);
    if (got <= 0) {
      break;
    }
    done += size_t(got);
  }
  file->pos += int64_t(done);
  return int64_t(done);
}

void CloseBase(void* opaque) {
  auto* file = static_cast<BaseFile*>(opaque);
  aurora_dvd_base_close(file->handle);
  delete file;
}

const SourceIo sBaseIo{OpenBase, ReadBaseAt, CloseBase};

void* OverlayOpen(void* userData) {
  const auto& file = *static_cast<const std::shared_ptr<const VirtualFile>*>(userData);
  return new Reader(file, &sBaseIo);
}

void OverlayClose(void* handle) { delete static_cast<Reader*>(handle); }

int64_t OverlayRead(void* handle, uint8_t* buffer, size_t length) {
  return static_cast<Reader*>(handle)->Read(buffer, length);
}

int64_t OverlaySeek(void* handle, int64_t offset, int32_t whence) {
  return static_cast<Reader*>(handle)->Seek(offset, whence);
}

// The PAK's header: its first bytes, read until the table fits.
bool ReadPakHeader(const std::string& hostPath, int32_t entry, std::vector<uint8_t>& header, uint64_t& size,
                   PakTable& table) {
  VirtualFile probe;
  probe.sourceEntry = entry;
  Segment whole;
  if (!hostPath.empty()) {
    std::error_code ec;
    size = fs::file_size(FromUtf8(hostPath), ec);
    if (ec) {
      return false;
    }
    whole.kind = Segment::kHost;
    whole.hostPath = hostPath;
    whole.hostSize = size;
  } else {
    void* handle = aurora_dvd_base_open(entry);
    if (handle == nullptr) {
      return false;
    }
    const int64_t end = aurora_dvd_base_seek(handle, 0, 2);
    aurora_dvd_base_close(handle);
    if (end < 0) {
      return false;
    }
    size = uint64_t(end);
    whole.kind = Segment::kSource;
  }
  whole.length = size;
  probe.size = size;
  probe.segments.push_back(whole);
  Reader reader(std::make_shared<const VirtualFile>(std::move(probe)), &sBaseIo);

  size_t want = 64 * 1024;
  for (;;) {
    want = size_t(std::min<uint64_t>(want, size));
    header.resize(want);
    reader.Seek(0, 0);
    if (reader.Read(header.data(), want) != int64_t(want)) {
      return false;
    }
    size_t needed = 0;
    if (ParsePakTable(header.data(), header.size(), table, needed)) {
      return true;
    }
    if (needed == 0 || needed > size || want >= size) {
      return false;
    }
    want = std::max(needed, want * 2);
  }
}

std::string DiscPathFor(int32_t entry) {
  char path[512];
  if (!DVDConvertEntrynumToPath(entry, path, sizeof(path))) {
    return {};
  }
  std::string text = path;
  if (text.empty() || text[0] != '/') {
    text.insert(text.begin(), '/');
  }
  return text;
}

void Message(std::string text) {
  PortLog::Write("mods: %s\n", text.c_str());
  sStatus.messages.push_back(std::move(text));
}

// A mod's own notes are not disc files, and saying so for each is noise.
bool IsDocument(const std::string& name) {
  const std::string lower = Lower(name);
  return EndsWith(lower, ".txt") || EndsWith(lower, ".md") || EndsWith(lower, ".json") ||
         EndsWith(lower, ".png") || EndsWith(lower, ".jpg") || EndsWith(lower, ".ini") || lower == "license";
}

// The kImportParts entry a file of a Remastered import belongs to, by its folder and then its
// type; nullptr for one that always loads (textures, material cubes, the gallery).
const char* ImportPartOf(const fs::path& relative) {
  const std::string name = ToUtf8(relative.filename());
  uint32_t type = 0;
  uint32_t id = 0;
  // By type first, as the scan's geometry check: room geometry in any folder.
  if (PortRoomGeo::ParseFileName(name, id) || PortRoomLiquid::ParseFileName(name, id)) {
    return "geometry";
  }
  if (relative.has_parent_path()) {
    const std::string folder = Lower(ToUtf8(*relative.begin()));
    if (folder == "roomgeo") {
      return "geometry";
    }
    if (folder == "roomenv") {
      // A room's lighting goes with its geometry: Remastered's lights are made for its rooms.
      return PortRoomEffects::ParseFileName(name, id) ? "effects" : "geometry";
    }
    if (folder == PortRemastered::kHudFolder) {
      return "hud";
    }
    if (folder == PortRemastered::kTextFolder) {
      return "text";
    }
    if (folder == "font" || folder == "map") {
      return folder == "font" ? "font" : "map";
    }
    return folder == "video" ? "movies" : nullptr;
  }
  if (name == "effectids.map") {
    return "effects";
  }
  if (name == PortRetailPlacement::kFileName) {
    return "models";
  }
  if (!ParseLooseName(name, type, id)) {
    return nullptr;
  }
  switch (type) {
  case 0x54585452: // 'TXTR'
    return nullptr;
  case 0x50415254: // 'PART'
  case 0x454C5343: // 'ELSC'
  case 0x53574843: // 'SWHC'
  case 0x57505343: // 'WPSC'
  case 0x43525343: // 'CRSC'
  case 0x44505343: // 'DPSC'
  case 0x56454346: // 'VECF'
    return "effects";
  default:
    return "models";
  }
}

struct Replacement {
  std::string hostPath;
  uint64_t size = 0;
  size_t mod = 0;
};

} // namespace

namespace {
// Whether `loose` has the model and each of its material sets has a material: one without stops the
// game when it is drawn (the Federation weapon of prime3-suits version 9, imported on Windows).
bool HasMaterials(const std::map<std::pair<uint32_t, uint32_t>, LooseResource>& loose, uint32_t cmdl) {
  const auto found = loose.find({0x434D444Cu, cmdl}); // 'CMDL'
  std::ifstream in;
  if (found != loose.end()) {
    in.open(FromUtf8(found->second.hostPath), std::ios::binary);
  }
  if (!in.is_open()) {
    return false;
  }
  const std::string data = port::ReadAllText(in);
  const auto word = [&data](size_t at) {
    return at + 4 <= data.size() ? port::ReadBE32(reinterpret_cast<const uint8_t*>(data.data()) + at) : 0u;
  };
  const uint32_t sections = word(36), sets = word(40);
  size_t at = (44 + size_t(sections) * 4 + 31) & ~size_t(31);
  for (uint32_t set = 0; set < sets; ++set) {
    // The set's textures, then its number of materials.
    if (at >= data.size() || word(at + 4 + size_t(word(at)) * 4) == 0) {
      PortLog::Write("mods: %08X has no materials; it is left out (import again)\n", cmdl);
      return false;
    }
    at += word(44 + size_t(set) * 4);
  }
  return sets != 0;
}


// The mod folders a scan loads: the mods folder's own folders, plus the built-in Remastered import
// when it is installed outside it (port_remastered_storage.h). The import takes part in the same
// name order as the others - a later name still wins - and a shared mod of the same name never
// shadows it; a legacy shared import keeps standing in until a private one is installed.
std::vector<PortRemasteredStorage::ModFolder> ScanModFolders(const std::string& sharedFolder) {
  return PortRemasteredStorage::ScanFolders(sharedFolder, PortRemastered::InstalledModFolder());
}

bool HasRoomGeometryNow(const std::vector<PortRemasteredStorage::ModFolder>& mods) {
  for (const PortRemasteredStorage::ModFolder& mod : mods) {
    std::error_code ec;
    for (fs::recursive_directory_iterator it(FromUtf8(mod.path), fs::directory_options::skip_permission_denied,
                                             ec),
         end;
         !ec && it != end; it.increment(ec)) {
      uint32_t id = 0;
      if (PortRoomGeo::ParseFileName(ToUtf8(it->path().filename()), id)) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

std::string Folder() {
  std::string dir;
  if (const char* env = port::EnvString("MP_MODS"); env != nullptr && env[0] != '\0') {
    dir = env;
  } else {
    dir = PortPaths::UserFolder();
    if (dir.empty()) {
      return {};
    }
    dir += "mods";
  }
  std::error_code ec;
  fs::create_directories(FromUtf8(dir), ec);
  return dir;
}

bool HasRoomGeometry() {
  // The same folders the scan loads, the built-in import included: the frame buffers and the arena
  // are sized from this before there is a renderer (main.cpp).
  return HasRoomGeometryNow(ScanModFolders(Folder()));
}

bool HasEnabledRoomGeometry() {
  if (!PortDebug::ModsEnabled()) {
    return false;
  }
  const std::vector<std::string> disabled = SplitDisabled(PortDebug::ModsDisabled());
  std::vector<PortRemasteredStorage::ModFolder> mods = ScanModFolders(Folder());
  std::erase_if(mods, [&](const PortRemasteredStorage::ModFolder& mod) {
    const std::string name = ToUtf8(FromUtf8(mod.path).filename());
    return std::find(disabled.begin(), disabled.end(), name) != disabled.end();
  });
  return HasRoomGeometryNow(mods);
}

bool AnyModEnabled() {
  if (!PortDebug::ModsEnabled()) {
    return false;
  }
  const std::vector<std::string> disabled = SplitDisabled(PortDebug::ModsDisabled());
  for (const PortRemasteredStorage::ModFolder& mod : ScanModFolders(Folder())) {
    const std::string name = ToUtf8(FromUtf8(mod.path).filename());
    if (std::find(disabled.begin(), disabled.end(), name) == disabled.end()) {
      return true;
    }
  }
  return false;
}

const Status& CurrentStatus() { return sStatus; }

const char* StaleRemasteredImport() { return sStatus.staleImport.empty() ? nullptr : sStatus.staleImport.c_str(); }

namespace {
bool sSuspended = false;
}

void SetSuspended(bool suspended) { sSuspended = suspended; }

bool Suspended() { return sSuspended; }

// Every .pak on the disc, as (entryNum, path). On Trilogy the root is MP1/; the disc's
// other top-level folders stay reachable beside it, but they are the menu's and the
// other games' (MP3-format paks, and MP2 ids that would clash with Prime's), not ours.
std::vector<std::pair<int32_t, std::string>> DiscPaks() {
  std::vector<std::pair<int32_t, std::string>> paks;
  const bool trilogy = PortDisc::IsTrilogy(PortDisc::Current());
  std::vector<std::string> dirs{"/"};
  while (!dirs.empty()) {
    const std::string dirPath = dirs.back();
    dirs.pop_back();
    DVDDir dir;
    if (!DVDOpenDir(dirPath.c_str(), &dir)) {
      continue;
    }
    DVDDirEntry entry;
    while (DVDReadDir(&dir, &entry)) {
      if (entry.name == nullptr) {
        continue;
      }
      const std::string path = dirPath + entry.name;
      if (entry.isDir) {
        if (trilogy && dirPath == "/" &&
            (Lower(entry.name) == "fe" || Lower(entry.name) == "mp2" || Lower(entry.name) == "mp3")) {
          continue;
        }
        dirs.push_back(path + "/");
      } else if (EndsWith(Lower(path), ".pak")) {
        paks.emplace_back(int32_t(entry.entryNum), path);
      }
    }
    DVDCloseDir(&dir);
  }
  std::sort(paks.begin(), paks.end());
  return paks;
}

int ExtraPakCount() { return sExtraPaks; }

std::string ExtraPakName(int index) { return "PortMods" + std::to_string(index + 1); }

bool HasNativeTexture(uint32_t id) { return sNativeTextures.count(id) != 0; }

}  // namespace PortMods

bool PortDreadSamus::Replaces(uint32_t bodyCmdl) {
  return bodyCmdl != 0 && (PortMods::sDreadBodies.count(bodyCmdl) != 0 || PortMods::sEchoesBodies.count(bodyCmdl) != 0);
}
bool PortDreadSamus::ReplacesWithDread(uint32_t bodyCmdl) {
  return bodyCmdl != 0 && PortMods::sDreadBodies.count(bodyCmdl) != 0;
}
bool PortDreadSamus::HasOwnCannon(uint32_t bodyCmdl) {
  return ReplacesWithDread(bodyCmdl) || (bodyCmdl != 0 && PortMods::sDarkSamusBodies.count(bodyCmdl) != 0);
}
bool PortDreadSamus::ReplacesBall(int suit, bool spider) {
  return PortMods::sDreadBalls.count(BallModel(suit, spider)) != 0;
}
bool PortDreadSamus::ReplacesLowBall(int suit, bool spider) {
  return PortMods::sDreadLowBalls.count(BallModel(suit, spider)) != 0;
}
bool PortDreadSamus::ReplacesFirstPersonCannon(int suit) {
  const uint32_t id = FirstPersonCannon(suit);
  if (id == 0 || PortMods::sDreadCannons.count(id) == 0) {
    return false;
  }
  // CPlayerState::EPlayerSuit: Power, Gravity, Varia, Phazon.
  static constexpr int kSuits[] = {0, 2, 1, 3};
  const int gun = PortCharacters::Loaded(PortCharacters::kGun, kSuits[suit]);
  return gun == PortCharacters::kSamusDread;
}
bool PortArms::GunHasArm(uint32_t ancs) { return PortMods::sArmGuns.count(ancs) != 0; }
int PortCharacters::ServedCharacter(uint32_t cmdl) {
  const auto found = PortMods::sServedCharacters.find(cmdl);
  return found != PortMods::sServedCharacters.end() ? found->second : 0;
}
uint32_t PortCharacters::ServedBody(uint32_t cmdl) {
  const auto found = PortMods::sServedBodies.find(cmdl);
  return found != PortMods::sServedBodies.end() ? found->second : 0;
}
uint32_t PortArms::GunModel(uint32_t ancs) {
  for (const uint32_t body : PortMods::sSuitGun) {
    for (const uint32_t beam : PortEchoesSuits::kBeamAncs) {
      if (body != 0 && GunId(beam, body) == ancs) {
        return GunId(PortEchoesSuits::kGuns[0].cmdl, body);
      }
    }
  }
  return 0;
}
bool PortEchoesSuits::SeeThrough(uint32_t bodyCmdl) { return PortMods::sSeeThrough.count(bodyCmdl) != 0; }
void PortHunters::SetSmooth(bool on) { PortMods::sHuntersSmooth = on; }
bool PortHunters::Smooth() { return PortMods::sHuntersSmooth; }
bool PortHunters::SmoothApplied() { return PortMods::sHuntersSmooth == PortMods::sHuntersSmoothLoaded; }
int PortHunters::BallOf(int suit) {
  return suit >= 0 && suit < 4 ? PortMods::sHunterBalls[suit] : 0;
}
bool PortHunters::OwnBall(int suit, bool spider) { return PortMods::sBallGlows.count({suit, spider}) != 0; }
int PortHunters::BallGlow(int suit, bool spider) {
  const auto found = PortMods::sBallGlows.find({suit, spider});
  return found != PortMods::sBallGlows.end() ? found->second : 0;
}
bool PortPrime3Suits::OwnMuzzle(uint32_t bodyCmdl) { return PortMods::sMuzzleBodies.count(bodyCmdl) != 0; }
uint32_t PortEchoesSuits::GunAncs(uint32_t ancs, int suit) {
  // By CPlayerState::EPlayerSuit: Power, Gravity, Varia, Phazon.
  static constexpr int kSuits[] = {0, 2, 1, 3};
  const bool flying = PortCharacters::LookSuit(PortCharacters::kGun, suit) == PortCharacters::kFlyingSuit && suit < 4;
  const int own = flying ? PortPrime3Suits::kSuitCount : suit >= 0 && suit < 4 ? kSuits[suit] : 0;
  PortCharacters::SetArmed(flying ? 100 + PortPrimePirates::kFlying : PortCharacters::Loaded(PortCharacters::kGun, own));
  const uint32_t gun = PortArms::GunId(ancs, PortMods::sSuitGun[own]);
  if (PortMods::sSuitGun[own] != 0 && PortMods::sArmGuns.count(gun) != 0) {
    return gun;
  }
  if (PortMods::sSuitWeapon[own] && PortMods::sWeapons.count(ancs) != 0) { // a trooper's
    return PortPrime3Suits::Weapon(ancs);
  }
  if (flying) {
    return ancs;
  }
  // Samus' arm cannon, of the game picked.
  const int samus = PortCharacters::Loaded(PortCharacters::kGun, own);
  const int game = samus == PortCharacters::kSamusEchoes ? 1 : samus == PortCharacters::kSamusPrime3 ? 2 : 0;
  if (PortMods::sEchoesGuns.count(ancs) == 0 ||
      game == 0 || game != PortMods::sGunGame ||
      PortDreadSamus::ReplacesFirstPersonCannon(suit)) {
    return ancs;
  }
  return Cannon(ancs);
}

uint32_t PortDreadSamus::Skeleton(uint32_t bodyCmdl) {
  if (const auto own = PortMods::sBodySkeletons.find(bodyCmdl); own != PortMods::sBodySkeletons.end()) {
    return own->second;
  }
  const uint32_t cinf = DreadCinf(bodyCmdl);
  return cinf != 0 && ReplacesWithDread(bodyCmdl) && PortMods::sDreadSkeletons.count(cinf) != 0 ? cinf : 0;
}

namespace PortMods {

bool BindTexture(const void* owner, uint32_t id) {
  UnbindTexture(owner);
  const auto found = sNativeTextures.find(id);
  if (found == sNativeTextures.end()) {
    return false;
  }
  const auto registration = aurora::texture::register_file_replacement(
      aurora::texture::TexturePointerKey{owner}, FromUtf8(found->second));
  if (registration.id == 0) {
    return false;
  }
  sBoundTextures[owner] = {registration, id};
  return true;
}

void UnbindTexture(const void* owner) {
  const auto found = sBoundTextures.find(owner);
  if (found != sBoundTextures.end()) {
    aurora::texture::unregister_replacement(found->second.registration);
    sBoundTextures.erase(found);
  }
}

std::string FontPath() { return sFont; }

std::string RoomEnvPath(uint32_t mrea) {
  const auto found = sRoomEnvs.find(mrea);
  return found != sRoomEnvs.end() ? found->second : std::string();
}

std::string MaterialCubePath(uint32_t id) {
  const auto found = sMaterialCubes.find(id);
  return found != sMaterialCubes.end() ? found->second : std::string();
}

std::string BrdfLutPath() { return sBrdfLut; }

std::vector<std::string> RoomLodPaths() { return sRoomLods; }

std::vector<std::string> GalleryPaths() {
  std::vector<std::string> paths;
  paths.reserve(sGallery.size());
  for (const auto& [name, path] : sGallery) {
    paths.push_back(path);
  }
  return paths;
}

std::string HudBarsPath(uint32_t frame) {
  const auto found = sHudBars.find(frame);
  return found != sHudBars.end() ? found->second : std::string();
}

std::string ThermalLutPath() { return sThermalLut; }

std::string EnvFxPath() { return sEnvFx; }

std::string ShellPath() { return sShell; }
std::string IcyPath() { return sIcy; }

std::string RetailPlacementPath() { return sRetailPlacements; }

uint32_t RemapEffectId(uint32_t owner, uint32_t field, uint32_t id) {
  std::lock_guard<std::mutex> lock(sEffectIdsMutex);
  if (!sEffectIdsLoaded) {
    sEffectIdsLoaded = true;
    std::ifstream in(FromUtf8(sEffectIdMapPath));
    std::string line;
    while (std::getline(in, line)) {
      unsigned a = 0, b = 0, c = 0, d = 0;
      if (std::sscanf(line.c_str(), "%x %x %x %x", &a, &b, &c, &d) == 4) {
        sEffectIds[{a, b, c}] = d;
      }
    }
  }
  const auto found = sEffectIds.find({owner, field, id});
  return found != sEffectIds.end() ? found->second : id;
}

std::string RoomGeoPath(uint32_t mrea) {
  const auto found = sRoomGeos.find(mrea);
  return found != sRoomGeos.end() ? found->second : std::string();
}

bool RoomGeometryLoaded() { return !sRoomGeos.empty(); }

bool RoomEnvLoaded() { return !sRoomEnvs.empty(); }

std::string RoomEffectsPath(uint32_t mrea) {
  const auto found = sRoomEffects.find(mrea);
  return found != sRoomEffects.end() ? found->second : std::string();
}

std::string ResourceProvider(uint32_t type, uint32_t id) {
  const auto found = sResourceProviders.find({type, id});
  return found != sResourceProviders.end() ? found->second : std::string();
}

std::string RoomEffectsProvider(uint32_t mrea) {
  const auto found = sRoomEffectsProviders.find(mrea);
  return found != sRoomEffectsProviders.end() ? found->second : std::string();
}

uint64_t ResourceGeneration() { return sResourceGeneration; }

std::string RoomLiquidPath(uint32_t mrea) {
  const auto found = sRoomLiquids.find(mrea);
  return found != sRoomLiquids.end() ? found->second : std::string();
}

size_t NativeTextureCount() { return sNativeTextures.size(); }
size_t NativeTexturesBound() { return sBoundTextures.size(); }

void BeginReload() {
  // Its models go while the pool they came from is still there.
  PortRoomGeo::Reset();
  PortRoomLiquid::Reset();
  sRebind.clear();
  for (const auto& [owner, bound] : sBoundTextures) {
    aurora::texture::unregister_replacement(bound.registration);
    sRebind.emplace_back(owner, bound.id);
  }
  sBoundTextures.clear();
}

void FinishReload() {
  Initialize();
  PortRoomEnv::Reset();
  PortHdFont::Reset();
  PortHudBars::Reset();
  // A texture whose image is gone keeps its stub until the game loads it again.
  for (const auto& [owner, id] : sRebind) {
    BindTexture(owner, id);
  }
  sRebind.clear();
}

namespace {
// One of the resources Samus' suits are made of, which the imports of several games replace.
struct SuitKey {
  int suit; // PortPrime3Suits::kSuitNames
  PortCharacters::Part part;
};
struct SuitFile {
  LooseResource resource;
  std::string folder;
  size_t mod;
};
std::map<std::pair<uint32_t, uint32_t>, SuitKey> SuitKeys() {
  constexpr uint32_t kCMDL = 0x434D444C, kCSKR = 0x43534B52, kANCS = 0x414E4353;
  std::map<std::pair<uint32_t, uint32_t>, SuitKey> out;
  for (size_t b = 0; b < std::size(PortEchoesSuits::kDarkBodies); ++b) {
    const auto& body = PortEchoesSuits::kDarkBodies[b];
    const int suit = PortPrime3Suits::kBodySuits[b];
    if (body.cmdl != 0) {
      out[{kCMDL, body.cmdl}] = {suit, PortCharacters::kBody};
    }
    if (body.cskr != 0) {
      out[{kCSKR, body.cskr}] = {suit, PortCharacters::kBody};
    }
  }
  for (const auto& ball : PortDreadSamus::kBallTargets) {
    // The balls' suits are in CPlayerState's order: Power, Gravity, Varia, Phazon.
    static constexpr int kSuits[] = {0, 2, 1, 3};
    const SuitKey key{kSuits[ball.suit], PortCharacters::kBody};
    // The skins of Prime's three balls.
    const uint32_t skin = ball.cmdl == 0x4E57CE08 ? 0x257861DE : ball.cmdl == 0x223353FE ? 0x491CFC28 : 0x720D40AA;
    out[{kANCS, PortModelVariant::Id(ball.ancs, ball.suit)}] = key;
    out[{kCMDL, PortModelVariant::Id(ball.cmdl, ball.suit)}] = key;
    out[{kCMDL, PortModelVariant::Id(ball.low, ball.suit)}] = key;
    out[{kCSKR, PortModelVariant::Id(skin, ball.suit)}] = key;
  }
  for (int suit = 0; suit < PortPrime3Suits::kSuitCount; ++suit) {
    out[{kCMDL, PortArms::kLeftArms[suit].cmdl}] = {suit, PortCharacters::kLeftArm};
    out[{kCSKR, PortArms::kLeftArms[suit].cskr}] = {suit, PortCharacters::kLeftArm};
  }
  // The arm cannon: the ids are the same for Echoes' and Corruption's.
  for (const auto& gun : PortEchoesSuits::kGuns) {
    out[{kCMDL, PortEchoesSuits::Cannon(gun.cmdl)}] = {0, PortCharacters::kGun};
    out[{kCSKR, PortEchoesSuits::Cannon(gun.cskr)}] = {0, PortCharacters::kGun};
  }
  for (const uint32_t ancs : PortEchoesSuits::kBeamAncs) {
    out[{kANCS, PortEchoesSuits::Cannon(ancs)}] = {0, PortCharacters::kGun};
  }
  return out;
}
} // namespace

void Initialize() {
  ++sResourceGeneration;
  sResourceProviders.clear();
  sRoomEffectsProviders.clear();
  sStatus = {};
  sNativeTextures.clear();
  sRoomEnvs.clear();
  sMaterialCubes.clear();
  sBrdfLut.clear();
  sGallery.clear();
  sRoomLods.clear();
  sFont.clear();
  sRoomGeos.clear();
  sRoomLiquids.clear();
  sRoomEffects.clear();
  sHudBars.clear();
  sThermalLut.clear();
  sEnvFx.clear();
  sShell.clear();
  sIcy.clear();
  sRetailPlacements.clear();
  sDreadBodies.clear();
  sDreadBalls.clear();
  sDreadCannons.clear();
  sDreadLowBalls.clear();
  sDreadSkeletons.clear();
  sBodySkeletons.clear();
  sServedBodies.clear();
  sServedCharacters.clear();
  sEchoesBodies.clear();
  sDarkSamusBodies.clear();
  sEchoesGuns.clear();
  sGunGame = 0;
  PortCharacters::Load();
  PortCharacters::ClearCloaked();
  sWeapons.clear();
  sBallGlows.clear();
  sMuzzleBodies.clear();
  std::fill(std::begin(sSuitGun), std::end(sSuitGun), 0u);
  std::fill(std::begin(sHunterBalls), std::end(sHunterBalls), 0);
  sHuntersSmoothLoaded = sHuntersSmooth;
  std::fill(std::begin(sSuitWeapon), std::end(sSuitWeapon), false);
  sArmGuns.clear();
  sSeeThrough.clear();
  {
    std::lock_guard<std::mutex> lock(sEffectIdsMutex);
    sEffectIdMapPath.clear();
    sEffectIds.clear();
    sEffectIdsLoaded = false;
  }
  sStatus.folder = Folder();
  sStatus.active = PortDebug::ModsEnabled() && !sSuspended;
  // The built-in Remastered import can live outside the mods folder (Android,
  // port_remastered_storage.h): it loads as a mod either way.
  const std::vector<PortRemasteredStorage::ModFolder> scan = ScanModFolders(sStatus.folder);
  if (sStatus.folder.empty() && scan.empty()) {
    // No user folder: the generated layer has nowhere to keep its cache either.
    PortBallLooks::SetState(false, 0);
    PortSuitColours::SetServed({});
    return;
  }
  const std::vector<std::string> disabled = SplitDisabled(PortDebug::ModsDisabled());

  std::error_code ec;
  std::vector<fs::path> modDirs;
  modDirs.reserve(scan.size());
  for (const PortRemasteredStorage::ModFolder& mod : scan) {
    modDirs.push_back(FromUtf8(mod.path));
  }

  // Keyed by disc entry and by (type, id); a later mod overwrites an earlier.
  std::map<int32_t, Replacement> replaced;
  std::map<std::string, std::pair<std::string, Replacement>> addedMovies; // by lower-case disc path
  std::map<std::pair<uint32_t, uint32_t>, LooseResource> loose;
  std::map<std::pair<uint32_t, uint32_t>, size_t> looseMod;
  std::string dreadDir;  // the Dread Samus import's folder, when it is on
  // Samus' suits by the mod they are of, whichever ends up served (PortCharacters::ESamus).
  std::map<std::string, std::map<std::pair<uint32_t, uint32_t>, SuitFile>> suitFiles;
  const std::map<std::pair<uint32_t, uint32_t>, SuitKey> suitKeys = SuitKeys();
  for (const fs::path& modDir : modDirs) {
    ModInfo& info = sStatus.mods.emplace_back();
    info.name = ToUtf8(modDir.filename());
    // Off in the settings, one of the port's own still loads for what is picked of it.
    const bool on = std::find(disabled.begin(), disabled.end(), info.name) == disabled.end();
    info.enabled = sStatus.active && (on || PortCharacters::LoadsByChoice(info.name));
    // An import is told by its stamp, or by the folder name an import without one (before the
    // stamp existed) was installed under. Checked even when disabled: it is still out of date.
    {
      std::ifstream stamp(modDir / PortRemastered::kImportStampName);
      const bool stamped = stamp.is_open();
      info.import = stamped || info.name == PortRemastered::kImportModName;
      if (info.import) {
        const std::string text = port::ReadAllText(stamp);
        info.importStale = ImportStampStale(text, PortRemastered::kImportVersion);
      }
      if (info.name == PortDreadSamus::kModName) {
        std::ifstream dreadStamp(modDir / PortDreadSamus::kStampName);
        if (ImportStampStale(dreadStamp.is_open() ? port::ReadAllText(dreadStamp) : std::string(),
                             PortDreadSamus::kVersion)) {
          Message(info.name + " was imported by an older version; import the Dread Samus models again");
        }
      }
      if (info.name == PortEchoesSuits::kModName) {
        std::ifstream echoesStamp(modDir / PortEchoesSuits::kStampName);
        if (ImportStampStale(echoesStamp.is_open() ? port::ReadAllText(echoesStamp) : std::string(),
                             PortEchoesSuits::kVersion)) {
          Message(info.name + " was imported by an older version; import the Echoes suits again");
        }
      }
      if (info.name == PortPrime3Suits::kModName) {
        std::ifstream prime3Stamp(modDir / PortPrime3Suits::kStampName);
        if (ImportStampStale(prime3Stamp.is_open() ? port::ReadAllText(prime3Stamp) : std::string(),
                             PortPrime3Suits::kVersion)) {
          Message(info.name + " was imported by an older version; import the Prime 3 suits again");
        }
      }
      if (info.name == PortPrimePirates::kModName) {
        std::ifstream piratesStamp(modDir / PortPrimePirates::kStampName);
        if (ImportStampStale(piratesStamp.is_open() ? port::ReadAllText(piratesStamp) : std::string(),
                             PortPrimePirates::kVersion)) {
          Message(info.name + " was imported by an older version; import the Space Pirates again");
        }
      }
      if (info.name == PortHunters::kModName) {
        std::ifstream huntersStamp(modDir / PortHunters::kStampName);
        if (ImportStampStale(huntersStamp.is_open() ? port::ReadAllText(huntersStamp) : std::string(),
                             PortHunters::kVersion)) {
          Message(info.name + " was imported by an older version; import Metroid Prime Hunters again");
        }
      }
      if (info.name == PortOtherM::kModName) {
        std::ifstream otherStamp(modDir / PortOtherM::kStampName);
        if (ImportStampStale(otherStamp.is_open() ? port::ReadAllText(otherStamp) : std::string(),
                             PortOtherM::kVersion)) {
          Message(info.name + " was imported by an older version; import Metroid: Other M again");
        }
      }
      if (info.importStale && sStatus.staleImport.empty()) {
        sStatus.staleImport = info.name;
        Message(info.name + " was imported by an older version; re-import Remastered to get the latest fixes");
      }
    }
    if (!info.enabled) {
      continue;
    }
    if (info.name == PortDreadSamus::kModName) {
      dreadDir = ToUtf8(modDir);
    }
    const size_t modIndex = sStatus.mods.size() - 1;
    // An import's text tables are copies of the disc it was made from (kTextDiscName): on
    // another disc, or with no record of it (an older import), the disc's own tables stay.
    // Its HUD frames likewise (kHudDiscName): one built from another disc's frame names assets
    // this disc lacks, and the game aborts loading it.
    bool textFits = true;
    bool hudFits = true;
    int textLeftOut = 0;
    int hudLeftOut = 0;
    if (info.import) {
      const auto madeOn = [&](const char* folder, const char* stamp) {
        std::ifstream discStamp(modDir / folder / stamp);
        return discStamp.is_open() && port::ReadAllText(discStamp) == PortDisc::Name(PortDisc::Current());
      };
      textFits = madeOn(PortRemastered::kTextFolder, PortRemastered::kTextDiscName);
      hudFits = madeOn(PortRemastered::kHudFolder, PortRemastered::kHudDiscName);
      info.hidden = PortDebug::RemasteredHidden();
    }
    // The parts the import leaves out, before the geometry check below: with its room geometry
    // left out, an import loads without the reserved buffers.
    const auto hiddenPart = [&](const fs::path& path) {
      if (info.hidden.empty()) {
        return false;
      }
      const char* part = ImportPartOf(path.lexically_relative(modDir));
      return part != nullptr && ImportPartHidden(info.hidden, part);
    };
    int partsLeftOut = 0;
    std::vector<fs::path> files;
    for (fs::recursive_directory_iterator it(modDir, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
      const std::string name = ToUtf8(it->path().filename());
      if (!name.empty() && name[0] == '.') {
        if (it->is_directory(ec)) {
          it.disable_recursion_pending();
        }
        continue;
      }
      // The Remastered import's diagnostics (reports/*.tsv), not game files.
      if (it.depth() == 0 && name == "reports" && it->is_directory(ec)) {
        it.disable_recursion_pending();
        continue;
      }
      if (it->is_regular_file(ec)) {
        if (hiddenPart(it->path())) {
          ++partsLeftOut;
          continue;
        }
        files.push_back(it->path());
      }
    }
    if (partsLeftOut > 0) {
      Message(info.name + ": " + std::to_string(partsLeftOut) + " files left out (" + info.hidden + ")");
    }
    // Geometry buffers are reserved at process startup (main.cpp) unless MP_FRAME_BUFFERS
    // pins them at 1. Defer the WHOLE mod then, before even textures/sidecars can register:
    // a partially active Remastered import is not a usable fallback. Keep mods_disabled as
    // saved so the next process loads it. Reuse the file list (no second walk).
    const bool roomGeometry = std::any_of(files.begin(), files.end(), [](const fs::path& file) {
      uint32_t id = 0;
      return PortRoomGeo::ParseFileName(ToUtf8(file.filename()), id);
    });
    if (roomGeometry && !PortRoomGeo::BuffersReady()) {
      info.enabled = false;
      info.pendingRestart = true;
      Message(info.name + ": Restart the application to apply (room geometry buffers were not reserved at startup)");
      continue;
    }
    if (roomGeometry) {
      // A phone started without room geometry runs at the unscaled frame buffers; the
      // reserved ones are taken before the next frame, ahead of the room that draws it.
      aurora_reserve_frame_buffers();
    }
    std::sort(files.begin(), files.end());
    std::unordered_map<uint32_t, std::string> native;
    for (const fs::path& file : files) {
      const std::string name = ToUtf8(file.filename());
      const std::string relative = ToUtf8(file.lexically_relative(modDir).generic_u8string());
      const uint64_t size = fs::file_size(file, ec);
      if (ec) {
        Message(info.name + ": cannot read " + relative);
        continue;
      }
      uint32_t type = 0;
      uint32_t id = 0;
      if (ParseNativeTextureName(name, id)) {
        native[id] = ToUtf8(file);
        continue;
      }
      if (PortHdFont::ParseFileName(name)) {
        sFont = ToUtf8(file);
        continue;
      }
      if (name == "brdf.lut" && ToUtf8(file.parent_path().filename()) == "roomenv") {
        sBrdfLut = ToUtf8(file);
        continue;
      }
      if (name.size() > 4 && name.compare(name.size() - 4, 4, ".jpg") == 0 &&
          ToUtf8(file.parent_path().filename()) == "gallery") {
        sGallery[name] = ToUtf8(file);
        continue;
      }
      if (name == PortRoomGeo::kLodFileName && ToUtf8(file.parent_path().filename()) == "roomgeo") {
        sRoomLods.push_back(ToUtf8(file));
        continue;
      }
      if (PortRoomEnv::ParseFileName(name, id)) {
        sRoomEnvs[id] = ToUtf8(file);
        continue;
      }
      if (ParseMaterialCubeName(name, id)) {
        sMaterialCubes[id] = ToUtf8(file);
        continue;
      }
      if (name == "effectids.map") {
        sEffectIdMapPath = ToUtf8(file);
        continue;
      }
      if (name == "thermal.lut") {
        sThermalLut = ToUtf8(file);
        continue;
      }
      if (name == "envfx.bin") {
        sEnvFx = ToUtf8(file);
        continue;
      }
      if (name == "shell.bin") {
        sShell = ToUtf8(file);
        continue;
      }
      if (name == "icy.bin") {
        sIcy = ToUtf8(file);
        continue;
      }
      if (name == PortRetailPlacement::kFileName) {
        sRetailPlacements = ToUtf8(file);
        continue;
      }
      if (PortHudBars::ParseFileName(name, id)) {
        if (!hudFits) {
          continue;  // the bars of a frame left out below
        }
        sHudBars[id] = ToUtf8(file);
        continue;
      }
      if (PortRoomGeo::ParseFileName(name, id)) {
        sRoomGeos[id] = ToUtf8(file);
        continue;
      }
      if (PortRoomLiquid::ParseFileName(name, id)) {
        sRoomLiquids[id] = ToUtf8(file);
        continue;
      }
      if (PortRoomEffects::ParseFileName(name, id)) {
        sRoomEffects[id] = ToUtf8(file);
        sRoomEffectsProviders[id] = ToUtf8(modDir);
        continue;
      }
      if (ParseLooseName(name, type, id)) {
        if (PortRemasteredStorage::RejectObsoleteBarrierModel(scan[modIndex].builtin, type, id)) {
          Message(info.name + ": " + relative + " is an obsolete barrier model; using the disc fallback");
          continue;
        }
        if (size == 0) {
          Message(info.name + ": " + relative + " is empty; ignored");
          continue;
        }
        if (size > kMaxFileSize - 64) {
          Message(info.name + ": " + relative + " is too big; ignored");
          continue;
        }
        if (!textFits && type == 0x53545247 && // 'STRG'
            ToUtf8(file.parent_path().filename()) == PortRemastered::kTextFolder) {
          ++textLeftOut;
          continue;
        }
        if (!hudFits && type == 0x46524D45 && // 'FRME'
            ToUtf8(file.parent_path().filename()) == PortRemastered::kHudFolder) {
          ++hudLeftOut;
          continue;
        }
        if (suitKeys.count({type, id}) != 0) {
          suitFiles[info.import ? PortRemastered::kImportModName : info.name][{type, id}] =
              SuitFile{{type, id, ToUtf8(file), size, info.name}, ToUtf8(modDir), modIndex};
          if (!on || PortCharacters::LoadsByChoice(info.name)) {
            continue; // only as picked, below
          }
        }
        loose[{type, id}] = {type, id, ToUtf8(file), size, info.name};
        sResourceProviders[{type, id}] = ToUtf8(modDir);
        looseMod[{type, id}] = modIndex;
        if (type == 0x54585452) { // 'TXTR': an earlier mod's image was made for another texture
          sNativeTextures.erase(id);
        }
        continue;
      }
      const int32_t entry = DVDConvertPathToEntrynum(("/" + relative).c_str());
      DVDDir dir;
      if (entry < 0 || entry >= aurora_dvd_base_entry_count() || DVDFastOpenDir(entry, &dir)) {
        // A movie the disc lacks is added: the game opens movies by name, and
        // Trilogy's MP1 has none of the GameCube ones (the front end falls back
        // to its own only when the GameCube name is missing).
        if (EndsWith(Lower(name), ".thp") && (entry < 0 || entry >= aurora_dvd_base_entry_count()) && size > 0 &&
            size <= kMaxFileSize) {
          addedMovies[Lower("/" + relative)] = {"/" + relative, {ToUtf8(file), size, modIndex}};
          continue;
        }
        if (!IsDocument(name)) {
          Message(info.name + ": " + relative + " is not a disc file; ignored");
        }
        continue;
      }
      if (size > kMaxFileSize) {
        Message(info.name + ": " + relative + " is too big; ignored");
        continue;
      }
      replaced[entry] = {ToUtf8(file), size, modIndex};
    }
    if (textLeftOut != 0) {
      Message(info.name + ": its text was imported from another disc; this disc's text is used (" +
              std::to_string(textLeftOut) + " table(s) left out; import Remastered again with this disc for its text)");
    }
    if (hudLeftOut != 0) {
      Message(info.name + ": its HUD was imported from another disc; this disc's HUD is used (" +
              std::to_string(hudLeftOut) + " frame(s) left out; import Remastered again with this disc for its HUD)");
    }
    info.textures = int(native.size());
    for (auto& [id, path] : native) {
      sNativeTextures[id] = std::move(path);
      sResourceProviders[{0x54585452, id}] = ToUtf8(modDir);
    }
  }

  // Samus' suits as picked: her body and ball by the suit's choice, her left arm by that arm's, and the
  // one arm cannon served by the first suit that asks for one of these.
  {
    int cannon = PortCharacters::kSamus;
    for (int suit = PortPrime3Suits::kSuitCount - 1; suit >= 0; --suit) {
      const int gun = PortCharacters::Loaded(PortCharacters::kGun, suit);
      cannon = gun == PortCharacters::kSamusEchoes || gun == PortCharacters::kSamusPrime3 ? gun : cannon;
    }
    for (const auto& [key, of] : suitKeys) {
      const int samus = of.part == PortCharacters::kGun ? cannon : PortCharacters::Loaded(of.part, of.suit);
      if (!PortCharacters::IsSamus(samus)) {
        continue; // Prime's balls, unless one of its own is served below
      }
      if (samus == PortCharacters::kSamus) {
        continue; // as the other mods have it
      }
      const auto from = suitFiles.find(PortCharacters::SamusMod(samus));
      if (from == suitFiles.end()) {
        continue; // not imported
      }
      loose.erase(key);
      looseMod.erase(key);
      sResourceProviders.erase(key);
      if (const auto file = from->second.find(key); file != from->second.end()) {
        loose[key] = file->second.resource;
        looseMod[key] = file->second.mod;
        sResourceProviders[key] = file->second.folder;
      }
    }
  }

  // Zero Suit Samus of Corruption holds Other M's pistol while that is imported too, whichever came first
  // (PortPrime3Suits::WithOtherMPistol).
  if (std::any_of(sStatus.mods.begin(), sStatus.mods.end(),
                  [](const ModInfo& mod) { return mod.name == PortOtherM::kModName && mod.enabled; })) {
    std::vector<std::pair<uint32_t, uint32_t>> hers;
    for (const auto& [key, resource] : loose) {
      if (resource.mod == PortPrime3Suits::kModName && loose.count({key.first, PortPrime3Suits::PistolId(key.second)}) != 0) {
        hers.push_back(key);
      }
    }
    for (const auto& key : hers) {
      LooseResource armed = loose.find({key.first, PortPrime3Suits::PistolId(key.second)})->second;
      armed.id = key.second;
      armed.mod = PortPrime3Suits::kModName; // whose character she is
      loose[key] = std::move(armed);
      sResourceProviders[key] = std::string(sResourceProviders[{key.first, PortPrime3Suits::PistolId(key.second)}]);
    }
  }

  // The characters played (PortCharacters): the import's fit for each skeleton under the suit's bodies of
  // it, over whichever mod served those.
  static_assert(std::size(PortPrime3Suits::kBodySuits) == std::size(PortEchoesSuits::kDarkBodies));
  {
    size_t served = 0;
    bool darkSuits[PortPrime3Suits::kSuitCount] = {};
    struct Place {
      uint32_t cinf, cmdl, cskr;
      int suit, character;
    };
    std::vector<Place> places;
    for (size_t b = 0; b < std::size(PortEchoesSuits::kDarkBodies); ++b) {
      const auto& body = PortEchoesSuits::kDarkBodies[b];
      const int suit = PortPrime3Suits::kBodySuits[b];
      places.push_back({body.cinf, body.cmdl, body.cskr, suit, PortCharacters::Loaded(PortCharacters::kBody, suit)});
    }
    if (PortCharacters::Flies(PortCharacters::kBody, 0) || PortCharacters::Flies(PortCharacters::kBody, 1)) {
      for (const auto& body : PortCharacters::kFlyingBody) {
        places.push_back({body.cinf, body.cmdl, body.cskr, 0, 100 + PortPrimePirates::kFlying});
      }
    }
    for (const Place& body : places) {
      const int suit = body.suit, character = body.character;
      const int game = PortCharacters::Game(character), number = PortCharacters::Number(character);
      if (PortCharacters::IsSamus(character)) {
        continue;
      }
      const uint32_t modelId = PortCharacters::BodyId(character, body.cinf);
      const auto cmdl = loose.find({0x434D444Cu, modelId});                                       // 'CMDL'
      const auto cskr = loose.find({0x43534B52u, PortCharacters::SkinId(character, body.cinf)}); // 'CSKR'
      if (cmdl == loose.end() || cskr == loose.end() || cmdl->second.mod != PortCharacters::kGames[game].mod) {
        continue;
      }
      const LooseResource model = cmdl->second, skin = cskr->second;
      for (const auto& [from, to] : {std::pair{&model, body.cmdl}, std::pair{&skin, body.cskr}}) {
        if (to == 0) {
          continue;
        }
        LooseResource resource = *from;
        resource.id = to;
        loose[{resource.type, to}] = std::move(resource);
        if (const auto provider = sResourceProviders.find({from->type, from->id}); provider != sResourceProviders.end()) {
          sResourceProviders[{from->type, to}] = provider->second;
        }
      }
      if (body.cmdl == 0) {
        continue;
      }
      sServedBodies[body.cmdl] = modelId;
      sServedCharacters[body.cmdl] = character;
      // Its own feet, visor and hands: PortDreadSamus::Replaces, HasOwnCannon.
      sEchoesBodies.insert(body.cmdl);
      sDarkSamusBodies.insert(body.cmdl);
      const uint32_t cinf = PortPrime3Suits::SkeletonId(modelId);
      sBodySkeletons.erase(body.cmdl);
      if (loose.count({0x43494E46u, cinf}) != 0) { // 'CINF'
        sBodySkeletons[body.cmdl] = cinf;
      }
      if (game == 1 || (game == 2 && number >= PortEchoesSuits::kFirstPirate) || (game == 3 && ((number >= 2 && number <= 6) || number >= 9)) || game >= 4) {
        sMuzzleBodies.insert(body.cmdl);
      }
      if (game == 2 && number == 2) {
        sSeeThrough.insert(body.cmdl);
      }
      if (character == PortCharacters::ShadowPirate()) {
        PortCharacters::AddCloaked(body.cmdl);
      }
      darkSuits[suit] = darkSuits[suit] || (game == 2 && number < PortEchoesSuits::kFirstPirate) ||
                        (game == 3 && number == 1);
      ++served;
    }
    // A hunter's alternate form as the suit's, or the ball of Other M's Samus.
    for (const auto& t : PortDreadSamus::kBallTargets) {
      // The ball's suits are in CPlayerState's order: Power, Gravity, Varia, Phazon.
      static constexpr int kBallSuits[] = {0, 2, 1, 3};
      const int character = PortCharacters::Loaded(PortCharacters::kBody, kBallSuits[t.suit]);
      const int game = PortCharacters::Game(character), number = PortCharacters::Number(character);
      const int hunter = number == 0 ? 0 : game == 4 ? number : game == 5 ? PortOtherM::BallKey(number) : 0;
      if (hunter == 0) {
        continue;
      }
      const auto ancs = loose.find({0x414E4353u, PortHunters::BallId(t.ancs, hunter)}); // 'ANCS'
      const auto low = loose.find({0x434D444Cu, PortHunters::BallId(t.low, hunter)});   // 'CMDL'
      if (ancs == loose.end() || low == loose.end() || ancs->second.mod != PortCharacters::kGames[game].mod) {
        continue;
      }
      LooseResource ball = ancs->second, plain = low->second;
      ball.id = PortModelVariant::Id(t.ancs, t.suit);
      plain.id = PortModelVariant::Id(t.low, t.suit);
      loose[{ball.type, ball.id}] = std::move(ball);
      loose[{plain.type, plain.id}] = std::move(plain);
      sHunterBalls[t.suit] = hunter;
    }
    // The hunters' textures as asked for: each is there with its pixels and smoothed.
    if (sHuntersSmooth) {
      std::vector<std::pair<uint32_t, uint32_t>> smoothed;
      for (const auto& [key, resource] : loose) {
        if (key.first == 0x54585452u && resource.mod == PortHunters::kModName && // 'TXTR'
            loose.count({key.first, PortHunters::SmoothId(key.second)}) != 0) {
          smoothed.push_back(key);
        }
      }
      for (const auto& key : smoothed) {
        LooseResource resource = loose.find({key.first, PortHunters::SmoothId(key.second)})->second;
        resource.id = key.second;
        loose[key] = std::move(resource);
      }
    }
    // Dark Samus' Morph Ball as every suit's (CMorphBall::GetMorphBallModel's variant ANCS and low-poly
    // ball). Corruption has none for its own: hers from the Echoes import, when that was made, on or off
    // (PortEchoesSuits::kDarkBall).
    if (std::any_of(std::begin(darkSuits), std::end(darkSuits), [](bool dark) { return dark; })) {
      const fs::path echoes = FromUtf8(Folder()) / PortEchoesSuits::kModName;
      const auto take = [&](uint32_t type, uint32_t from, uint32_t to) {
        char name[16];
        std::snprintf(name, sizeof(name), "%08X.", from);
        const fs::path file = echoes / (name + FourCCString(type));
        std::error_code failed;
        const uint64_t size = fs::file_size(file, failed);
        if (failed) {
          return false;
        }
        loose[{type, to}] = LooseResource{type, to, ToUtf8(file), size, PortEchoesSuits::kModName};
        return true;
      };
      constexpr uint32_t kANCS = 0x414E4353, kCMDL = 0x434D444C, kCSKR = 0x43534B52, kTXTR = 0x54585452;
      size_t balls = 0;
      for (const auto& t : PortDreadSamus::kBallTargets) {
        // The ball's suits are in CPlayerState's order: Power, Gravity, Varia, Phazon.
        static constexpr int kBallSuits[] = {0, 2, 1, 3};
        if (!darkSuits[kBallSuits[t.suit]]) {
          continue;
        }
        const uint32_t model = PortEchoesSuits::DarkBallId(t.cmdl), low = PortEchoesSuits::DarkBallId(t.low);
        std::ifstream in(echoes / (([&] {
                           char name[16];
                           std::snprintf(name, sizeof(name), "%08X.CMDL", model);
                           return std::string(name);
                         })()),
                         std::ios::binary);
        const std::string cmdl = in ? port::ReadAllText(in) : std::string();
        // Its textures: the first section starts with their count and ids.
        const auto word = [&cmdl](size_t at) {
          return at + 4 <= cmdl.size() ? port::ReadBE32(reinterpret_cast<const uint8_t*>(cmdl.data()) + at) : 0u;
        };
        const size_t set = (44 + size_t(word(36)) * 4 + 31) & ~size_t(31);
        const uint32_t textures = word(set);
        if (cmdl.empty() || textures == 0 || textures > 64 ||
            !take(kCMDL, model, model) || !take(kCSKR, PortEchoesSuits::DarkBallSkinId(t.cmdl),
                                                PortEchoesSuits::DarkBallSkinId(t.cmdl)) ||
            !take(kANCS, PortEchoesSuits::DarkBallId(t.ancs), PortModelVariant::Id(t.ancs, t.suit)) ||
            !take(kCMDL, low, PortModelVariant::Id(t.low, t.suit))) {
          break;
        }
        for (uint32_t i = 0; i < textures; ++i) {
          take(kTXTR, word(set + 4 + size_t(i) * 4), word(set + 4 + size_t(i) * 4));
        }
        ++balls;
      }
      PortLog::Write("mods: Dark Samus's Morph Ball %s\n",
                     balls != 0 ? "is the Echoes import's" : "needs the Echoes suits imported");
    }
    if (served != 0) {
      const auto name = [](int suit) {
        return PortCharacters::Name(PortCharacters::Loaded(PortCharacters::kBody, suit));
      };
      PortLog::Write("mods: %zu character bodies served (Power %s, Varia %s, Gravity %s, Phazon %s)\n", served, name(0),
                     name(1), name(2), name(3));
    }
  }

  // The characters' arms in first person (PortArms): the left one under each suit's, and the guns
  // GunAncs picks.
  for (int suit = 0; suit <= PortPrime3Suits::kSuitCount; ++suit) {
    const auto loaded = [suit](PortCharacters::Part part) {
      return suit < PortPrime3Suits::kSuitCount                               ? PortCharacters::Loaded(part, suit)
             : PortCharacters::Flies(part, 0) || PortCharacters::Flies(part, 1) ? 100 + PortPrimePirates::kFlying
                                                                                : 0;
    };
    const uint32_t arm = suit < PortPrime3Suits::kSuitCount ? PortArms::kLeftArms[suit].cmdl : PortCharacters::kFlyingArm;
    const uint32_t armSkin = suit < PortPrime3Suits::kSuitCount ? PortArms::kLeftArms[suit].cskr : PortCharacters::kFlyingArmSkin;
    const uint32_t skeleton = PortEchoesSuits::kDarkBodies[0].cinf;
    const uint32_t body = PortCharacters::BodyId(loaded(PortCharacters::kLeftArm), skeleton);
    const uint32_t left = PortArms::LeftId(body), cinf = PortPrime3Suits::SkeletonId(left);
    const auto cmdl = loose.find({0x434D444Cu, left});                       // 'CMDL'
    const auto cskr = loose.find({0x43534B52u, PortArms::LeftSkinId(body)}); // 'CSKR'
    if (body != 0 && cmdl != loose.end() && cskr != loose.end() && loose.count({0x43494E46u, cinf}) != 0) { // 'CINF'
      LooseResource model = cmdl->second, skin = cskr->second;
      model.id = arm;
      skin.id = armSkin;
      loose[{model.type, model.id}] = std::move(model);
      loose[{skin.type, skin.id}] = std::move(skin);
      sBodySkeletons[arm] = cinf;
    }
    const int armed = loaded(PortCharacters::kGun);
    const uint32_t gun = PortCharacters::BodyId(armed, skeleton);
    if (gun != 0 && HasMaterials(loose, PortArms::GunId(PortEchoesSuits::kGuns[0].cmdl, gun))) {
      sSuitGun[suit] = gun;
      for (const uint32_t ancs : PortEchoesSuits::kBeamAncs) {
        if (loose.count({0x414E4353u, PortArms::GunId(ancs, gun)}) != 0) { // 'ANCS'
          sArmGuns.insert(PortArms::GunId(ancs, gun));
          if (armed == PortCharacters::ShadowPirate()) {
            PortCharacters::AddCloaked(PortArms::GunId(ancs, gun));
          }
        }
      }
    } else if (gun != 0) {
      sSuitWeapon[suit] = armed >= 303 && armed <= 306; // those who carry the Federation's
    }
  }

  // The generated ball looks (port_ball_looks.h): with mods on or off, under
  // every mod. A mod with a look of its own of a ball (the Remastered import)
  // keeps all of it; the other looks are still made.
  {
    const bool wanted = PortDebug::GeneratedBallLooks() && !sSuspended;
    unsigned active = 0;
    if (wanted) {
      for (const PortBallLooks::Look look : PortBallLooks::kLooks) {
        const std::vector<std::pair<uint32_t, uint32_t>> keys = PortBallLooks::ModelKeys(look);
        const bool replaced =
            std::any_of(keys.begin(), keys.end(), [&](const auto& key) { return loose.count(key) != 0; });
        if (replaced) {
          PortLog::Write("mods: a mod has its own %s; the generated one is left out\n", PortBallLooks::Name(look));
          continue;
        }
        for (PortMods::LooseResource& resource : PortBallLooks::Collect(look)) {
          loose.emplace(std::pair{resource.type, resource.id}, std::move(resource));
          active |= 1u << unsigned(look);
        }
      }
    }
    PortBallLooks::SetState(wanted, active);
  }

  // The picked suit colours (port_suit_colours.h): after the ball looks, whose
  // generated textures they recolour too, and under every mod's own.
  {
    std::array<std::string, PortSuitColours::kSuitCount> served{};
    if (!sSuspended && !PortDebug::OriginalExperience()) {
      for (int suit = 0; suit < PortSuitColours::kSuitCount; ++suit) {
        // One snapshot: the UI may change the picks meanwhile. Recorded even
        // when nothing could be made, so Apply does not stay pending.
        const PortSuitColours::Picks picks = PortSuitColours::SuitPicks(suit);
        served[suit] = PortSuitColours::PicksKey(suit, picks);
        if (suit >= PortSuitColours::kDreadFirst) {
          if (dreadDir.empty()) {
            continue;
          }
          // Only the import's own images: a later mod's stays.
          const auto source = [&](uint32_t id) {
            const auto found = sNativeTextures.find(id);
            return found != sNativeTextures.end() &&
                           ToUtf8(FromUtf8(found->second).parent_path()) == dreadDir
                       ? found->second
                       : std::string();
          };
          for (auto& [id, path] : PortSuitColours::CollectDread(suit, picks, dreadDir, source)) {
            sNativeTextures[id] = std::move(path);
          }
          continue;
        }
        std::vector<LooseResource> made = PortSuitColours::Collect(suit, picks, loose, &HasNativeTexture);
        for (LooseResource& resource : made) {
          loose[{resource.type, resource.id}] = std::move(resource);
        }
      }
    }
    PortSuitColours::SetServed(served);
  }

  // The balls that are another game's (PortHunters::OwnBall), the same with the Spider Ball.
  for (const auto& t : PortDreadSamus::kBallTargets) {
    const uint32_t ancs = PortModelVariant::Id(t.ancs, t.suit);
    const auto found = loose.find({0x414E4353u, ancs}); // 'ANCS'
    if (found == loose.end()) {
      continue;
    }
    static constexpr int kBallSuits[] = {0, 2, 1, 3};
    const std::string& mod = found->second.mod;
    const int character = PortCharacters::Loaded(PortCharacters::kBody, kBallSuits[t.suit]);
    const int hunter = PortHunters::BallOf(t.suit);
    const bool samus = PortCharacters::IsSamus(character), echoes = mod == PortEchoesSuits::kModName;
    // By CMorphBall::skBallHullGlowColors: 0 ochre, 1 sky blue, 3 blue, 4 red, 5 teal, 6 lime, 7 lavender.
    static constexpr int kHunterGlows[] = {0, 0, 7, 0, 4, 5, 4, 0};
    static constexpr int kEchoesGlows[] = {0, 4, 0, 1}, kPrime3Glows[] = {0, 1, 0, 3};
    if (hunter != 0) {
      sBallGlows[{t.suit, t.spider}] = hunter < 8 ? kHunterGlows[hunter] : 0;
    } else if (echoes) {
      sBallGlows[{t.suit, t.spider}] = samus ? kEchoesGlows[t.suit] : 3; // Dark Samus'
    } else if (mod == PortPrime3Suits::kModName) {
      sBallGlows[{t.suit, t.spider}] = kPrime3Glows[t.suit];
    }
  }

  // The bodies the Dread Samus import serves, for the game to leave out Prime's cannon on them.
  {
    std::string ids;
    for (const auto& t : PortDreadSamus::kBallTargets) {
      const auto ownership = PortDreadSamus::ResolveBallOwnership(t.suit, t.spider, [&](uint32_t type, uint32_t id) {
        const auto it = loose.find({type, id});
        return it != loose.end() && it->second.mod == PortDreadSamus::kModName;
      });
      const uint32_t model = PortDreadSamus::BallModel(t.suit, t.spider);
      if (ownership.main) sDreadBalls.insert(model);
      if (ownership.low) sDreadLowBalls.insert(model);
    }
    for (int suit = 0; suit < 4; ++suit) {
      const auto it = loose.find({0x434D444Cu, PortDreadSamus::FirstPersonCannon(suit)});  // 'CMDL'
      if (it != loose.end() && it->second.mod == PortDreadSamus::kModName) {
        sDreadCannons.insert(it->first.second);
      }
    }
    for (const auto& [key, resource] : loose) {
      if (key.first == 0x434D444C && resource.mod == PortDreadSamus::kModName) { // 'CMDL'
        if (!PortDreadSamus::IsBody(key.second)) continue;
        sDreadBodies.insert(key.second);
        char text[12];
        std::snprintf(text, sizeof(text), " %08X", key.second);
        ids += text;
      }
    }
    for (const auto& [key, resource] : loose) {
      if (key.first == 0x43494E46 && resource.mod == PortDreadSamus::kModName) { // 'CINF'
        sDreadSkeletons.insert(key.second);
      }
    }
    if (!sDreadBodies.empty()) {
      PortLog::Write("mods: %s serves %zu Samus body model(s):%s\n", PortDreadSamus::kModName, sDreadBodies.size(),
                     ids.c_str());
    }
    // The Prime 3 suits are the same bodies and cannon variants as the Echoes ones, from another game.
    for (const char* const suits : {PortEchoesSuits::kModName, PortPrime3Suits::kModName}) {
      ids.clear();
      const size_t bodiesBefore = sEchoesBodies.size(), gunsBefore = sEchoesGuns.size();
      for (const auto& [key, resource] : loose) {
        if (key.first == 0x434D444C && resource.mod == suits && PortEchoesSuits::IsBody(key.second)) {
          sEchoesBodies.insert(key.second);
          const uint32_t cinf = PortPrime3Suits::SkeletonId(key.second);
          if (std::string_view(suits) == PortPrime3Suits::kModName && loose.count({0x43494E46u, cinf}) != 0) { // 'CINF'
            sBodySkeletons.emplace(key.second, cinf); // a character's is already there
          }
          char text[12];
          std::snprintf(text, sizeof(text), " %08X", key.second);
          ids += text;
        }
      }
      if (sEchoesBodies.size() > bodiesBefore) {
        PortLog::Write("mods: %s serves %zu Samus body model(s):%s\n", suits, sEchoesBodies.size() - bodiesBefore,
                       ids.c_str());
      }
      // A beam's cannon variant: its ANCS and both models it names, all the mod's.
      const auto echoes = [&](uint32_t type, uint32_t id) {
        const auto it = loose.find({type, id});
        return it != loose.end() && it->second.mod == suits;
      };
      bool gunModels = true;
      for (const auto& gun : PortEchoesSuits::kGuns) {
        gunModels = gunModels && echoes(0x434D444Cu, PortEchoesSuits::Cannon(gun.cmdl));  // 'CMDL'
      }
      for (const uint32_t ancs : PortEchoesSuits::kBeamAncs) {
        if (gunModels && echoes(0x414E4353u, PortEchoesSuits::Cannon(ancs))) sEchoesGuns.insert(ancs);  // 'ANCS'
      }
      if (std::string_view(suits) == PortPrime3Suits::kModName &&
          HasMaterials(loose, PortPrime3Suits::Weapon(PortEchoesSuits::kGuns[0].cmdl))) {
        for (const uint32_t ancs : PortEchoesSuits::kBeamAncs) {
          if (echoes(0x414E4353u, PortPrime3Suits::Weapon(ancs))) sWeapons.insert(ancs);  // 'ANCS'
        }
      }
      if (sEchoesGuns.size() > gunsBefore) {
        sGunGame = std::string_view(suits) == PortPrime3Suits::kModName ? 2 : 1;
        PortLog::Write("mods: %s serves the arm cannon of %zu beam(s)\n", suits, sEchoesGuns.size() - gunsBefore);
      }
    }
  }

  // Which loose resources each PAK takes. Ids no PAK holds are added to
  // NoARAM.pak, which the game keeps loaded from boot.
  std::set<std::pair<uint32_t, uint32_t>> used;
  std::map<int32_t, std::shared_ptr<VirtualFile>> patched;
  std::vector<std::shared_ptr<VirtualFile>> extra;
  if (!loose.empty()) {
    struct Pending {
      int32_t entry;
      std::string path;
      std::string hostPath;
      std::vector<uint8_t> header{};
      uint64_t size = 0;
      PakTable table{};
      std::vector<const LooseResource*> take{};
    };
    std::vector<Pending> pending;
    std::set<uint32_t> knownIds;
    int32_t homeEntry = -1;
    for (const auto& [entry, path] : DiscPaks()) {
      if (entry >= aurora_dvd_base_entry_count()) {
        continue; // a PortMods<n>.pak from before a reload
      }
      const auto whole = replaced.find(entry);
      Pending pak{entry, path, whole != replaced.end() ? whole->second.hostPath : std::string()};
      if (!ReadPakHeader(pak.hostPath, entry, pak.header, pak.size, pak.table)) {
        Message("cannot read the table of " + path + (pak.hostPath.empty() ? "" : " (from a mod)"));
        continue;
      }
      std::set<std::pair<uint32_t, uint32_t>> taken;
      for (const PakResource& resource : pak.table.resources) {
        knownIds.insert(resource.id);
        const auto found = loose.find({resource.type, resource.id});
        if (found != loose.end() && taken.insert(found->first).second) {
          pak.take.push_back(&found->second);
          used.insert(found->first);
        }
      }
      if (Lower(path) == "/noaram.pak") {
        homeEntry = entry;
      } else if (pak.take.empty()) {
        continue;
      }
      pending.push_back(std::move(pak));
    }
    // Resources are found by id alone, so an added id must not repeat under
    // another type: a model would get the texture's bytes.
    std::vector<const LooseResource*> added;
    std::set<uint32_t> addedIds;
    for (const auto& [key, resource] : loose) {
      if (used.count(key) != 0) {
        continue;
      }
      const std::string name = ToUtf8(FromUtf8(resource.hostPath).filename());
      if (knownIds.count(key.second) != 0 || !addedIds.insert(key.second).second) {
        Message(resource.mod + ": " + name + " reuses an id another type holds; ignored");
      } else if (homeEntry < 0) {
        Message(resource.mod + ": " + name + " is in no PAK and NoARAM.pak is missing; ignored");
      } else {
        added.push_back(&resource);
        used.insert(key);
      }
    }
    // NoARAM.pak takes what fits under kMaxFileSize, PortMods<n>.pak the rest.
    std::vector<std::vector<const LooseResource*>> groups(1);
    for (const Pending& pak : pending) {
      if (pak.entry == homeEntry) {
        uint64_t homeSize = (pak.size + 31) & ~uint64_t(31);
        for (const LooseResource* resource : pak.take) {
          homeSize += (resource->hostSize + 31) & ~uint64_t(31);
        }
        groups = SplitAdded(added, homeSize);
      }
    }
    for (Pending& pak : pending) {
      const bool home = pak.entry == homeEntry;
      if (pak.take.empty() && (!home || groups[0].empty())) {
        continue;
      }
      auto file = std::make_shared<VirtualFile>(PatchPak(pak.header, pak.table, pak.size, pak.take, pak.hostPath,
                                                         home ? groups[0] : std::vector<const LooseResource*>{}));
      if (file->size == 0 || file->size > kMaxFileSize) {
        Message("cannot patch " + pak.path + " (" + std::to_string(file->size >> 20) + " MiB)");
        continue;
      }
      file->discPath = pak.path;
      file->sourceEntry = pak.entry;
      patched[pak.entry] = std::move(file);
    }
    for (size_t i = 1; i < groups.size(); ++i) {
      auto file = std::make_shared<VirtualFile>(NewPak(groups[i]));
      file->discPath = "/" + ExtraPakName(int(extra.size())) + ".pak";
      PortLog::Write("mods: %zu added resource(s) in %s (%llu MiB)\n", groups[i].size(), file->discPath.c_str(),
                     static_cast<unsigned long long>(file->size >> 20));
      extra.push_back(std::move(file));
    }
    for (const auto& [key, resource] : loose) {
      const auto mod = looseMod.find(key);
      if (used.count(key) != 0 && mod != looseMod.end()) {
        ++sStatus.mods[mod->second].resources;
      }
    }
  }

  if (!sNativeTextures.empty()) {
    PortLog::Write("mods: %d native texture(s)\n", int(sNativeTextures.size()));
  }

  // Aurora holds pointers into the previous set until the new one is registered.
  const std::vector<std::shared_ptr<const VirtualFile>> previous = std::move(sFiles);
  sFiles.clear();
  sOverlayNames.clear();
  for (const auto& [entry, replacement] : replaced) {
    ++sStatus.mods[replacement.mod].files;
    if (patched.count(entry) != 0) {
      continue;
    }
    auto file = std::make_shared<VirtualFile>();
    file->discPath = DiscPathFor(entry);
    file->sourceEntry = entry;
    file->size = replacement.size;
    Segment whole;
    whole.kind = Segment::kHost;
    whole.length = replacement.size;
    whole.hostPath = replacement.hostPath;
    whole.hostSize = replacement.size;
    if (whole.length > 0) {
      file->segments.push_back(whole);
    }
    sFiles.push_back(std::move(file));
  }
  for (const auto& [key, movie] : addedMovies) {
    const Replacement& replacement = movie.second;
    ++sStatus.mods[replacement.mod].files;
    auto file = std::make_shared<VirtualFile>();
    file->discPath = movie.first;
    file->size = replacement.size;
    Segment whole;
    whole.kind = Segment::kHost;
    whole.length = replacement.size;
    whole.hostPath = replacement.hostPath;
    whole.hostSize = replacement.size;
    file->segments.push_back(whole);
    sFiles.push_back(std::move(file));
  }
  for (auto& [entry, file] : patched) {
    sFiles.push_back(std::move(file));
  }
  // The game reopens every PAK it had at a reload, so a PortMods<n>.pak no longer
  // needed stays, empty.
  while (int(extra.size()) < sExtraPaks) {
    auto file = std::make_shared<VirtualFile>(NewPak({}));
    file->discPath = "/" + ExtraPakName(int(extra.size())) + ".pak";
    extra.push_back(std::move(file));
  }
  sExtraPaks = int(extra.size());
  for (auto& file : extra) {
    sFiles.push_back(std::move(file));
  }
  if (sFiles.empty()) {
    if (sOverlaysRegistered) {
      aurora_dvd_overlay_files(nullptr, 0, nullptr);
      sOverlaysRegistered = false;
    }
    if (!sStatus.mods.empty()) {
      PortLog::Write("mods: nothing to apply from %s\n", sStatus.folder.c_str());
    }
    return;
  }

  std::vector<AuroraOverlayFile> overlays;
  overlays.reserve(sFiles.size());
  for (const auto& file : sFiles) {
    overlays.push_back({file->discPath.c_str(), const_cast<std::shared_ptr<const VirtualFile>*>(&file),
                        size_t(file->size)});
  }
  static const AuroraOverlayCallbacks callbacks{OverlayOpen, OverlayClose, OverlayRead, OverlaySeek};
  aurora_dvd_overlay_callbacks(&callbacks);
  std::vector<s32> entries(overlays.size(), -1);
  aurora_dvd_overlay_files(overlays.data(), overlays.size(), entries.data());
  sOverlaysRegistered = true;
  for (size_t i = 0; i < overlays.size(); ++i) {
    if (entries[i] < 0) {
      Message("Aurora refused " + sFiles[i]->discPath);
    } else {
      ++sStatus.overlays;
    }
  }
  for (const ModInfo& mod : sStatus.mods) {
    if (mod.enabled) {
      PortLog::Write("mods: %s: %d file(s), %d resource(s), %d native texture(s)\n", mod.name.c_str(), mod.files,
                     mod.resources, mod.textures);
    }
  }
  PortLog::Write("mods: %d disc file(s) served from %s\n", sStatus.overlays, sStatus.folder.c_str());
}

} // namespace PortMods
