// Exercise the production Initialize scan with a real mod directory. Only the
// renderer/disc/settings and generated resources are stubbed; no game data needed.
#include "port_mods.h"
#include "port_ball_looks.h"
#include "port_characters_mod.h"
#include "port_dread_samus_mod.h"
#include "port_echoes_suits_mod.h"
#include "port_hunters_mod.h"
#include "port_prime3_suits_mod.h"
#include "port_suit_colours.h"
#include "port_debug.h"
#include "port_disc.h"
#include "port_remastered_import.h"
#include "port_room_geo.h"
#include "port_room_env.h"
#include "port_room_liquid.h"
#include "port_room_effects.h"
#include "port_hd_font.h"
#include "port_hud_bars.h"
#include <aurora/dvd.h>
#include <aurora/texture.hpp>
#include <dolphin/dvd.h>
#include <SDL3/SDL_stdinc.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace {
bool ready = false;
bool modsOn = true;
std::string disabled;
std::string hidden;
int overlays = 0;
int discRegistrations = 0;
int frameBufferReserves = 0;
void Check(bool ok, const char* what) {
  if (!ok) { std::fprintf(stderr, "%s\n", what); std::exit(1); }
}
}
namespace PortDebug {
bool ModsEnabled() { return modsOn; }
std::string ModsDisabled() { return disabled; }
std::string RemasteredHidden() { return hidden; }
bool GeneratedBallLooks() { return false; }
bool OriginalExperience() { return true; }
}
namespace PortRemastered { std::string InstalledModFolder() { return {}; } }
namespace PortDisc {
Version Current() { return Version::Usa100; }
const char* Name(Version) { return "USA 1.00"; }
}
namespace PortRoomGeo { bool BuffersReady() { return ready; } void Reset() {} }
namespace PortRoomEnv { bool ParseFileName(const std::string&, uint32_t&) { return false; } void Reset() {} }
namespace PortRoomLiquid { bool ParseFileName(const std::string&, uint32_t&) { return false; } void Reset() {} }
namespace PortRoomEffects { bool ParseFileName(const std::string&, uint32_t&) { return false; } }
namespace PortHdFont { bool ParseFileName(const std::string&) { return false; } void Reset() {} }
namespace PortHudBars { bool ParseFileName(const std::string&, uint32_t&) { return false; } void Reset() {} }
namespace PortBallLooks {
const char* Name(Look) { return "unused"; }
std::vector<std::pair<uint32_t, uint32_t>> ModelKeys(Look) { return {}; }
std::vector<PortMods::LooseResource> Collect(Look) { return {}; }
void SetState(bool, unsigned) {}
}
namespace PortSuitColours {
Picks SuitPicks(int) { return {}; }
std::string PicksKey(int, const Picks&) { return {}; }
void SetServed(const std::array<std::string, kSuitCount>&) {}
std::vector<PortMods::LooseResource> Collect(int, const Picks&,
    const std::map<std::pair<uint32_t, uint32_t>, PortMods::LooseResource>&, bool (*)(uint32_t)) { return {}; }
std::vector<std::pair<uint32_t, std::string>> CollectDread(int, const Picks&, const std::string&,
    const std::function<std::string(uint32_t)>&) { return {}; }
}
namespace aurora::texture {
ReplacementRegistration register_file_replacement(ReplacementKey, const std::filesystem::path&, ReplacementOptions) { return {}; }
void unregister_replacement(const ReplacementRegistration&) {}
}
extern "C" {
void aurora_reserve_frame_buffers() { ++frameBufferReserves; }
void* aurora_dvd_base_open(s32) { return nullptr; }
void aurora_dvd_base_close(void*) {}
int64_t aurora_dvd_base_seek(void*, int64_t, int32_t) { return -1; }
int64_t aurora_dvd_base_read(void*, uint8_t*, size_t) { return -1; }
s32 aurora_dvd_base_entry_count() { return 1; }
void aurora_dvd_overlay_callbacks(const AuroraOverlayCallbacks*) {}
void aurora_dvd_overlay_files(const AuroraOverlayFile*, size_t count, s32* entries) {
  overlays = int(count);
  discRegistrations += int(count);
  for (size_t i = 0; i < count; ++i) entries[i] = 0;
}
s32 DVDConvertPathToEntrynum(const char* path) { return std::string(path) == "/Metroid1.pak" ? 0 : -1; }
BOOL DVDConvertEntrynumToPath(s32, char* path, u32) { std::snprintf(path, 512, "/Metroid1.pak"); return true; }
BOOL DVDFastOpenDir(s32, DVDDir*) { return false; }
BOOL DVDOpenDir(const char*, DVDDir*) { return false; }
int DVDReadDir(DVDDir*, DVDDirEntry*) { return false; }
int DVDCloseDir(DVDDir*) { return true; }
}

int main() {
  namespace fs = std::filesystem;
  // A test-specific fixture within the build tree; no external game files.
  const fs::path root = fs::current_path() / "restart-fixture";
  const fs::path mod = root / "remastered-models";
  fs::create_directories(mod / "nested");
  // PortMods reads MP_MODS with std::getenv, which on Windows sees only the CRT's
  // copy of the environment, not one SDL_setenv_unsafe sets.
#ifdef _WIN32
  _putenv_s("MP_MODS", root.string().c_str());
#else
  setenv("MP_MODS", root.string().c_str(), 1);
#endif
  const auto put = [&](const char* name) { std::ofstream(mod / name) << "fixture"; };
  put("nested/12345678.RoOmGeO"); // actual production parser: any case, any subdirectory
  put("00000001.dds"); // sorts before geometry: must not leak out of deferred mod
  put("00000002.CMDL");
  put("Metroid1.pak");
  put("envfx.bin");
  put("thermal.lut");
  put("shell.bin");
  put("effectids.map");
  const auto scan = [&] { PortMods::Initialize(); Check(disabled.empty(), "scan changed saved enabled intent"); };
  scan();
  const auto& deferred = PortMods::CurrentStatus();
  Check(deferred.mods.size() == 1, "fixture not discovered");
  Check(!deferred.mods[0].enabled && deferred.mods[0].pendingRestart, "geometry not deferred");
  Check(deferred.mods[0].files == 0 && deferred.mods[0].resources == 0 && deferred.mods[0].textures == 0,
        "deferred mod reported active resources");
  Check(!PortMods::RoomGeometryLoaded() && PortMods::NativeTextureCount() == 0 &&
        PortMods::ResourceProvider(0x434d444c, 2).empty() && PortMods::EnvFxPath().empty() &&
        PortMods::ThermalLutPath().empty() && PortMods::ShellPath().empty() &&
        overlays == 0 && discRegistrations == 0, "deferred mod registered resources");
  Check(std::any_of(deferred.messages.begin(), deferred.messages.end(), [](const std::string& message) {
    return message.find("Restart the application to apply") != std::string::npos;
  }), "missing restart diagnostic");
  scan(); // a world/mod reload cannot turn this into a partially active mod
  Check(PortMods::CurrentStatus().mods[0].pendingRestart && discRegistrations == 0, "reload bypassed deferral");
  Check(frameBufferReserves == 0, "deferred mod asked for the frame buffers");
  hidden = "hud, geometry"; // left out, the geometry needs no restart; the rest loads
  scan();
  Check(PortMods::CurrentStatus().mods[0].enabled && !PortMods::CurrentStatus().mods[0].pendingRestart &&
        !PortMods::RoomGeometryLoaded() && frameBufferReserves == 0 &&
        !PortMods::ResourceProvider(0x434d444c, 2).empty() && PortMods::NativeTextureCount() == 1,
        "hidden geometry still deferred the mod");
  hidden = "models,effects,hud";
  ready = true;
  scan();
  Check(PortMods::RoomGeometryLoaded() && PortMods::ResourceProvider(0x434d444c, 2).empty() &&
        PortMods::NativeTextureCount() == 1 && !PortMods::EnvFxPath().empty(),
        "hidden models loaded, or textures or root HUD files left out");
  hidden.clear();
  frameBufferReserves = 0;
  ready = true;
  scan();
  Check(PortMods::CurrentStatus().mods[0].enabled && !PortMods::CurrentStatus().mods[0].pendingRestart,
        "ready geometry mod did not load");
  Check(frameBufferReserves == 1, "geometry mod did not ask for the frame buffers");
  Check(PortMods::RoomGeometryLoaded() && PortMods::NativeTextureCount() == 1 && overlays == 1 &&
        !PortMods::ResourceProvider(0x434d444c, 2).empty() && !PortMods::EnvFxPath().empty(),
        "ready geometry mod missing resources");
  disabled = "remastered-models";
  ready = false;
  Check(PortMods::HasRoomGeometry(), "startup must still find disabled geometry");
  PortMods::Initialize();
  Check(disabled == "remastered-models" && !PortMods::CurrentStatus().mods[0].enabled &&
        !PortMods::CurrentStatus().mods[0].pendingRestart, "disabled intent not preserved");
  disabled.clear();
  fs::remove(mod / "nested/12345678.RoOmGeO");
  fs::create_directories(mod / ".hidden");
  fs::create_directories(mod / "reports");
  put(".hidden/12345678.roomgeo");
  put("reports/12345678.roomgeo");
  put("not-an-id.roomgeo"); // a matching extension alone is not room geometry
  scan();
  Check(PortMods::CurrentStatus().mods[0].enabled && !PortMods::CurrentStatus().mods[0].pendingRestart &&
        !PortMods::RoomGeometryLoaded() && PortMods::NativeTextureCount() == 1 && overlays == 1,
        "nongeometry mod requires restart");
  fs::rename(mod, root / "dread-samus");
  scan();
  Check(PortMods::CurrentStatus().mods[0].enabled && !PortMods::CurrentStatus().mods[0].pendingRestart &&
        PortMods::NativeTextureCount() == 1 && overlays == 1, "Dread mod requires restart");
  modsOn = false;
  scan();
  Check(!PortMods::CurrentStatus().mods[0].enabled && !PortMods::CurrentStatus().mods[0].pendingRestart &&
        PortMods::NativeTextureCount() == 0 && overlays == 0, "global mods-off not preserved");
  modsOn = true;

  // Samus' suits by game: every import's are there, and what is picked decides.
  fs::remove_all(root / "dread-samus");
  const uint32_t body = PortEchoesSuits::kDarkBodies[0].cmdl;
  const int suit = PortPrime3Suits::kBodySuits[0];
  const uint32_t gun = PortEchoesSuits::Cannon(PortEchoesSuits::kGuns[0].cmdl);
  for (const char* const name : {"dread-samus", "echoes-suits", "prime3-suits"}) {
    fs::create_directories(root / name);
    for (const uint32_t id : {body, gun}) {
      if (id == gun && std::string(name) == "dread-samus") {
        continue;
      }
      char file[16];
      std::snprintf(file, sizeof(file), "%08X.CMDL", id);
      std::ofstream(root / name / file) << "fixture";
    }
  }
  const auto from = [&](uint32_t id) {
    return fs::path(PortMods::ResourceProvider(0x434d444c, id)).filename().string();
  };
  using namespace PortCharacters;
  PortMods::Initialize();
  Check(from(body).empty() && from(gun).empty(), "a suit nobody picked was served");
  disabled = "dread-samus/prime3-suits";
  PortMods::Initialize();
  Check(from(body).empty() && from(gun).empty(), "a suit nobody picked was served");
  Set(kBody, kEverySuit, kSamusPrime3);
  PortMods::Initialize();
  Check(from(body) == "prime3-suits" && from(gun) == "prime3-suits", "Prime 3's Samus was not served");
  Set(kGun, kEverySuit, kSamusEchoes);
  PortMods::Initialize();
  Check(from(body) == "prime3-suits" && from(gun) == "echoes-suits", "one game's Samus with another's cannon");
  Set(kBody, kEverySuit, kSamusDread);
  PortMods::Initialize();
  Check(from(body) == "dread-samus", "Dread's Samus was not served while its mod is off");
  Set(kBody, kEverySuit, kSamusPrime);
  Set(kGun, kEverySuit, kOwn);
  PortMods::Initialize();
  Check(from(body).empty(), "Prime's own Samus was replaced"); // GunAncs leaves the cannon out
  // The balls that are another game's, with the Spider Ball too.
  {
    const auto& ball = PortDreadSamus::kBallTargets[2]; // Varia's, 2 for the ball
    const auto& spider = PortDreadSamus::kBallTargets[6];
    for (const char* const name : {"echoes-suits", "prime3-suits"}) {
      for (const uint32_t id : {ball.ancs, spider.ancs}) {
        char file[16];
        std::snprintf(file, sizeof(file), "%08X.ANCS", PortModelVariant::Id(id, 2));
        std::ofstream(root / name / file) << "fixture";
      }
    }
    Check(!PortHunters::OwnBall(2, false) && !PortHunters::OwnBall(2, true), "Prime's balls taken for another's");
    Set(kBody, kEverySuit, kSamusPrime3);
    PortMods::Initialize();
    Check(PortHunters::OwnBall(2, false) && PortHunters::OwnBall(2, true), "Prime 3's balls");
    Set(kBody, kEverySuit, kSamusEchoes);
    PortMods::Initialize();
    Check(PortHunters::OwnBall(2, false) && PortHunters::OwnBall(2, true), "Echoes' Varia balls");
    // Not Samus: Prime's, whatever the mods that are on have.
    char file[16];
    std::snprintf(file, sizeof(file), "%08X.ANCS", PortModelVariant::Id(ball.ancs, 2));
    std::ofstream(root / "dread-samus" / file) << "fixture";
    disabled.clear();
    const auto served = [&] {
      PortMods::Initialize();
      return fs::path(PortMods::ResourceProvider(0x414e4353, PortModelVariant::Id(ball.ancs, 2))).filename().string();
    };
    Set(kBody, kEverySuit, kSamusDread);
    Check(served() == "dread-samus", "Dread's ball");
    Set(kBody, kEverySuit, kSamus);
    Check(served().empty(), "Dread's ball with nothing picked");
    Set(kBody, kEverySuit, 102);
    Check(served().empty(), "a pirate in Dread's ball");
  }
  // Zero Suit Samus' pistol is Other M's while that is there; the blue Power Beam goes with the weapon.
  {
    const uint32_t hers = PortPrime3Suits::CharacterId(PortPrime3Suits::kZeroSuit, PortEchoesSuits::kDarkBodies[0].cinf);
    const auto file = [&](const char* name, uint32_t id) {
      char text[16];
      std::snprintf(text, sizeof(text), "%08X.CMDL", id);
      fs::create_directories(root / name);
      std::ofstream(root / name / text) << "fixture";
    };
    file("prime3-suits", hers);
    file("other-m", PortPrime3Suits::PistolId(hers));
    PortMods::Initialize();
    Check(from(hers) == "other-m",
          "Other M's pistol was not served");
    fs::remove_all(root / "other-m");
    PortMods::Initialize();
    Check(from(hers) == "prime3-suits", "Other M's pistol without Other M");
    SetArmed(301);
    Check(BluePowerBeam(), "Dark Samus' beam");
    SetArmed(102);
    Check(!BluePowerBeam(), "a trooper's beam");
  }
  // The sets: one for each suit.
  const auto set = [](int which, int a, int b, int c, int d) {
    Set(kBody, kEverySuit, which);
    return Wanted(kBody, 0) == a && Wanted(kBody, 1) == b && Wanted(kBody, 2) == c && Wanted(kBody, 3) == d;
  };
  Check(set(100, 101, 106, 108, 109), "a pirate for each suit");
  Load();
  Check(!SpaceJumpChanged(0), "the boots changed by themselves");
  SetSpaceJump(true);
  Check(set(100, 107, 107, 108, 109), "a pirate for each suit, with the Space Jump Boots");
  Check(SpaceJumpChanged(0) && SpaceJumpChanged(1) && !SpaceJumpChanged(2) && !SpaceJumpChanged(3), "whose boots changed");
  Load();
  Check(!SpaceJumpChanged(0), "the boots after a reload");
  SetSpaceJump(false);
  Check(set(400, 401, 404, 407, 405), "a hunter for each suit");
  Check(set(399, 304, 304, 305, 305) && set(599, 505, 505, 506, 506), "a Federation soldier for each suit");
  Set(kBody, kEverySuit, kSamusHunters);
  Check(Wanted(kBody, suit) == 403 && Wanted(kGun, suit) == 403, "Hunters' Samus");
  Set(kBody, kEverySuit, kSamusOtherM);
  Check(Wanted(kBody, 0) == 501 && Wanted(kBody, 1) == 502, "Other M's Samus");
  Check(SameArm(kGun, 105) == 102 && SameArm(kGun, 306) == 304 && SameArm(kLeftArm, 303) == 303 &&
        SameArm(kLeftArm, 504) == 504 && SameArm(kGun, 312) == 310, "arms that are the same");
  fs::remove_all(root); // only this test's fixture
  return 0;
}
