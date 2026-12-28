// Achievements: the glue between CScriptPickup, achievements.txt and the on-screen notice.
#include "port_achievements.h"

#include "Kyoto/CResFactory.hpp"
#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/TToken.hpp"
#include "Kyoto/Text/CDrawStringOptions.hpp"
#include "Kyoto/Text/CRasterFont.hpp"
#include "Kyoto/Text/CTextColor.hpp"
#include "Kyoto/Text/CTextRenderBuffer.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "port_apclient.h"
#include "port_debug.h"
#include "port_log.h"
#include "port_paths.h"
#include "port_randomizer.h"
#include "port_retroach.h"
#include "port_utf8_path.h"

#include <chrono>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace PortAchievements {
namespace {

static_assert(int(kItem_IceBeam) == int(CPlayerState::kIT_IceBeam));
static_assert(int(kItem_WaveBeam) == int(CPlayerState::kIT_WaveBeam));
static_assert(int(kItem_PlasmaBeam) == int(CPlayerState::kIT_PlasmaBeam));
static_assert(int(kItem_MorphBallBombs) == int(CPlayerState::kIT_MorphBallBombs));
static_assert(int(kItem_PowerBombs) == int(CPlayerState::kIT_PowerBombs));
static_assert(int(kItem_Flamethrower) == int(CPlayerState::kIT_Flamethrower));
static_assert(int(kItem_ThermalVisor) == int(CPlayerState::kIT_ThermalVisor));
static_assert(int(kItem_ChargeBeam) == int(CPlayerState::kIT_ChargeBeam));
static_assert(int(kItem_SuperMissile) == int(CPlayerState::kIT_SuperMissile));
static_assert(int(kItem_GrappleBeam) == int(CPlayerState::kIT_GrappleBeam));
static_assert(int(kItem_XRayVisor) == int(CPlayerState::kIT_XRayVisor));
static_assert(int(kItem_IceSpreader) == int(CPlayerState::kIT_IceSpreader));
static_assert(int(kItem_SpaceJumpBoots) == int(CPlayerState::kIT_SpaceJumpBoots));
static_assert(int(kItem_MorphBall) == int(CPlayerState::kIT_MorphBall));
static_assert(int(kItem_BoostBall) == int(CPlayerState::kIT_BoostBall));
static_assert(int(kItem_SpiderBall) == int(CPlayerState::kIT_SpiderBall));
static_assert(int(kItem_GravitySuit) == int(CPlayerState::kIT_GravitySuit));
static_assert(int(kItem_VariaSuit) == int(CPlayerState::kIT_VariaSuit));
static_assert(int(kItem_PhazonSuit) == int(CPlayerState::kIT_PhazonSuit));
static_assert(int(kItem_Wavebuster) == int(CPlayerState::kIT_Wavebuster));
static_assert(int(kItem_Nature) == int(CPlayerState::kIT_Nature));

using Clock = std::chrono::steady_clock;

// Text size relative to the font's native 14 px, on the 448-line frame buffer.
const float kScale = 1.25f;
const float kMargin = 10.f;
const std::chrono::seconds kShownFor(8);

Tracker sTracker;
bool sLoaded = false;
std::deque< std::string > sNotices; // the front one is on screen
Clock::time_point sShownSince;
TCachedToken< CRasterFont >* sFont = nullptr;
CTextRenderBuffer* sBuffer = nullptr;

std::filesystem::path FilePath() {
  const std::string& folder = PortPaths::UserFolder();
  return folder.empty() ? std::filesystem::path() : PortUtf8::FromUtf8(folder + "achievements.txt");
}

void EnsureLoaded() {
  if (sLoaded) {
    return;
  }
  sLoaded = true;
  std::ifstream in(FilePath(), std::ios::binary);
  if (in) {
    sTracker.Load(std::string(std::istreambuf_iterator< char >(in), std::istreambuf_iterator< char >()));
  }
}

// Written beside and renamed over, so a crash can't leave half a file.
void Save() {
  const std::filesystem::path path = FilePath();
  if (path.empty()) {
    return;
  }
  std::filesystem::path part = path;
  part += ".part";
  bool ok = false;
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out << sTracker.Save();
    out.close();
    ok = !out.fail();
  }
  std::error_code ec;
  if (ok) {
    std::filesystem::rename(part, path, ec);
  }
  if (!ok || ec) {
    PortLog::Write("[achievements] couldn't write achievements.txt\n");
  }
}

void Notify(const std::string& text) {
  if (sNotices.empty()) {
    sShownSince = Clock::now();
  }
  sNotices.push_back(text);
}

void DropBuffer() {
  delete sBuffer;
  sBuffer = nullptr;
}

void Build(CRasterFont& font, const std::string& text) {
  CDrawStringOptions options;
  options.SetTextDirection(kTD_Horizontal);
  options.SetPaletteEntry(0, CTextColor(255, 220, 120, 255).GetRGBA());
  options.SetPaletteEntry(1, CTextColor(0, 0, 0, 204).GetRGBA());
  options.SetPaletteEntry(2, CTextColor(255, 220, 120, 255).GetRGBA());
  const std::wstring wide(text.begin(), text.end()); // ASCII only
  DropBuffer();
  sBuffer = rs_new CTextRenderBuffer(CTextRenderBuffer::kM_AllocTally);
  for (int pass = 0; pass < 2; ++pass) {
    if (pass == 1) {
      sBuffer->SetMode(CTextRenderBuffer::kM_BufferFill);
    }
    sBuffer->AddFontChange(*sFont);
    int xOut;
    int yOut;
    font.DrawString(options, 0, font.GetBaseLine(), xOut, yOut, sBuffer, wide.c_str(),
                    static_cast< int >(wide.size()));
  }
}

} // namespace

Counts Count(const CPlayerState& state, int item) {
  Counts counts;
  counts.held = state.HasPowerUp(static_cast< CPlayerState::EItemType >(item));
  for (int i = CPlayerState::kIT_Truth; i <= CPlayerState::kIT_Newborn; ++i) {
    counts.artifacts += state.HasPowerUp(static_cast< CPlayerState::EItemType >(i)) ? 1 : 0;
  }
  counts.percent = state.CalculateItemCollectionRate();
  return counts;
}

void OnPickup(const CPlayerState& state, int item, const Counts& before) {
  // A shuffled game hands items out in another order, and Original experience adds nothing.
  if (!PortDebug::Achievements() || PortRandomizer::Enabled() || PortAp::RandomizedGame()) {
    return;
  }
  EnsureLoaded();
  const bool hard = gpGameState != nullptr && gpGameState->GetHardMode();
  const std::vector< size_t > earned =
      sTracker.Pickup(item, before, Count(state, item), hard, static_cast< int64_t >(std::time(nullptr)),
                      [&state](int other) {
                        return state.HasPowerUp(static_cast< CPlayerState::EItemType >(other));
                      });
  for (const size_t row : earned) {
    PortLog::Write("[achievements] earned %s\n", kList[row].id);
    Notify(std::string("Achievement: ") + kList[row].name);
  }
  if (!earned.empty()) {
    Save();
  }
}

void Tick() {
  static Clock::time_point sNext;
  const Clock::time_point now = Clock::now();
  if (now < sNext || !PortDebug::Achievements() || PortPaths::UserFolder().empty()) {
    return;
  }
  sNext = now + std::chrono::milliseconds(500);
  EnsureLoaded();
  std::vector< PortRetroAch::Earned > earned;
  for (size_t i = 0; i < kList.size(); ++i) {
    if (sTracker.Earned(i)) {
      earned.push_back({kList[i].set, sTracker.When(i)});
    }
  }
  const CStateManager* mgr = PortDebug::StateManager();
  const bool playing = mgr != nullptr && mgr->GetPlayerState() != nullptr && !PortRandomizer::Enabled() &&
                       !PortAp::RandomizedGame();
  std::string presence;
  if (playing) {
    presence = "Playing, " + std::to_string(mgr->GetPlayerState()->CalculateItemCollectionRate()) +
               "% of the items";
  }
  PortRetroAch::Update(PortPaths::UserFolder() + "retroachievements.txt", earned, playing, presence);
}

bool Earned(size_t row) {
  EnsureLoaded();
  return sTracker.Earned(row);
}

void ShowSample() { Notify("Achievement: Test"); }

void Draw() {
  if (sNotices.empty() || gpSimplePool == nullptr || gpRender == nullptr ||
      gpResourceFactory == nullptr) {
    return;
  }
  if (Clock::now() - sShownSince >= kShownFor) {
    sNotices.pop_front();
    sShownSince = Clock::now();
    DropBuffer();
    if (sNotices.empty()) {
      return;
    }
  }
  if (sFont == nullptr) {
    const SObjectTag* tag = gpResourceFactory->GetResourceIdByName("FONT_Deface14B");
    if (tag == nullptr) {
      return;
    }
    sFont = rs_new TCachedToken< CRasterFont >(gpSimplePool->GetObj(*tag));
    sFont->Lock();
  }
  if (!sFont->TryCache()) {
    return;
  }
  CRasterFont& font = *sFont->GetObject();
  if (!font.IsFinishedLoading()) {
    return;
  }
  if (sBuffer == nullptr) {
    Build(font, sNotices.front());
  }
  // Bottom left; the in-game time has the bottom right.
  const float height = static_cast< float >(font.GetMonoHeight());
  gpRender->SetViewportOrtho(false, -4096.f, 4096.f);
  gpRender->SetModelMatrix(CTransform4f::Translate(kMargin, 0.f, kMargin + height * kScale) *
                           CTransform4f::Scale(CVector3f(kScale, 1.f, -kScale)));
  CGraphics::SetCullMode(kCM_None);
  gpRender->SetDepthReadWrite(false, false);
  sBuffer->Render(CColor::White(), 0.f);
}

} // namespace PortAchievements
