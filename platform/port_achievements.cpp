// Achievements: see port_achievements.h.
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
#include "MetroidPrime/CMemoryCard.hpp"
#include "MetroidPrime/CWorldSaveGameInfo.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "port_apclient.h"
#include "port_debug.h"
#include "port_disc_verify.h"
#include "port_guest_memory.h"
#include "port_log.h"
#include "port_paths.h"
#include "port_randomizer.h"
#include "vr/openxr_integration.h"

#include <algorithm>
#include <array>
#include <string>
#include <chrono>
#include <deque>
#include <memory>

namespace PortAchievements {
namespace {

using Clock = std::chrono::steady_clock;

// Text size relative to the font's native 14 px, on the 448-line frame buffer.
const float kScale = 1.25f;
const float kMargin = 10.f;
const std::chrono::seconds kShownFor(8);

bool sCheated = false; // since the game was loaded
std::unique_ptr< PortGuestMemory::Ram > sRam;
std::unique_ptr< PortRetroAch::Client > sClient;
PortGuestMemory::Snapshot sSnapshot;
uint16_t sLastBoss = 0xffff;
bool sUnknown = false; // a condition read something Ram doesn't have
std::deque< Notice > sNotices; // in the headset the front one is on screen
Clock::time_point sShownSince;
TCachedToken< CRasterFont >* sFont = nullptr;
CTextRenderBuffer* sBuffer = nullptr;

void Notify(const Notice& notice) {
  if (sNotices.empty()) {
    sShownSince = Clock::now();
  }
  // Counts move often: only the last one waits.
  if (notice.event.kind == PortRetroAch::kEvent_Progress && !PortVr::OpenXRIsRunning()) {
    std::erase_if(sNotices, [](const Notice& other) { return other.event.kind == PortRetroAch::kEvent_Progress; });
  }
  // What's earned goes ahead of the rest, behind the one on screen in the headset.
  auto at = sNotices.end();
  if (notice.event.kind == PortRetroAch::kEvent_Unlocked) {
    at = std::find_if(sNotices.begin() + (PortVr::OpenXRIsRunning() && !sNotices.empty() ? 1 : 0), sNotices.end(),
                      [](const Notice& other) { return other.event.kind != PortRetroAch::kEvent_Unlocked; });
  }
  sNotices.insert(at, notice);
}

// The headset's line.
std::string Line(const PortRetroAch::Event& event) {
  switch (event.kind) {
  case PortRetroAch::kEvent_Challenge:
    return "Challenge: " + event.title;
  case PortRetroAch::kEvent_ChallengeOver:
    return "Challenge over: " + event.title;
  case PortRetroAch::kEvent_Progress:
    return event.title + ": " + event.progress;
  default:
    return "Achievement: " + event.title;
  }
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
  std::wstring wide; // the font has ASCII; UTF-8's other bytes are left out
  for (const char c : text) {
    if (c >= ' ' && c <= '~') {
      wide += static_cast< wchar_t >(c);
    }
  }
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

// A shuffled game hands items out in another order, and Original experience adds nothing. Nor does
// a game cheated in.
bool Active() {
  return PortDebug::Achievements() && !PortRandomizer::Enabled() && !PortAp::RandomizedGame() && !CheatUsed();
}

} // namespace

void OnGameLoaded() {
  sCheated = false;
  if (sClient != nullptr) {
    sClient->Reset(); // what the game holds changed at once
  }
}

void NoteCheat() {
  if (!sCheated && PortDebug::Achievements()) {
    PortLog::Write("[achievements] a cheat was used: none until a game is loaded\n");
  }
  sCheated = true;
}

bool CheatUsed() {
  if (!sCheated && PortDebug::CheatsOn()) {
    NoteCheat();
  }
  return sCheated;
}

PortRetroAch::Client* Client() { return sClient.get(); }

const char* Unsupported() {
  if (sRam != nullptr && !sRam->Supported()) {
    return "Only the USA discs 0-00 and 0-02 are supported so far.";
  }
  return sUnknown ? "RetroAchievements changed the set, and this version can't follow it. Update the game." : "";
}

void Tick() {
  if (!PortDebug::Achievements() || PortPaths::UserFolder().empty()) {
    return; // nothing is evaluated or sent
  }
  if (sClient == nullptr) {
    std::array< uint8_t, 8 > id = {};
    const std::string error = PortDiscVerify::ReadDiscHeader(PortDiscVerify::ImagePath(), id.data());
    if (!error.empty()) {
      PortLog::Write("[achievements] %s\n", error.c_str());
    }
    sRam = std::make_unique< PortGuestMemory::Ram >();
    sRam->SetDisc(id);
    sClient = std::make_unique< PortRetroAch::Client >(PortRetroAch::MakeHost(
        [](uint32_t address, uint8_t* out, uint32_t size) { return sRam->Read(address, out, size); },
        PortPaths::UserFolder()));
  }
  sClient->SetModes(PortDebug::AchievementEncore(), PortDebug::AchievementSpectator());
  const bool active = Active() && sRam->Supported() && !sUnknown;
  if (active && sClient->GetStatus().game) {
    PortGuestMemory::Capture(sSnapshot, sLastBoss);
    sLastBoss = sSnapshot.boss;
    sRam->Write(sSnapshot);
    static bool sTold = false;
    if (!sTold && sSnapshot.running && gpMemoryCard != nullptr) {
      // The conditions for the Research log go by the scans' order: told, to compare.
      sTold = true;
      std::string research;
      const rstl::vector< CMemoryCard::ScanState >& scans = gpMemoryCard->GetScanStates();
      for (int i = 0; i < scans.size(); ++i) {
        if (scans[i].second == CWorldSaveGameInfo::kSC_Research) {
          research += " " + std::to_string(i);
        }
      }
      PortLog::Write("[achievements] %zu worlds, %zu scans, research%s\n", sSnapshot.worlds.size(),
                     sSnapshot.state.scans.size(), research.c_str());
    }
  }
  sClient->Frame(active);
  if (!sUnknown && sRam->Unknown() != 0) {
    sUnknown = true;
    PortLog::Write("[achievements] the set reads %06x, which isn't known here\n", sRam->Unknown());
  }
  PortRetroAch::Event event;
  while (sClient->TakeEvent(event)) {
    if (event.kind == PortRetroAch::kEvent_Unlocked || PortDebug::AchievementReminders()) {
      Notify({event, false});
    }
  }
}

Notice Sample(PortRetroAch::EEvent kind) {
  Notice notice;
  notice.sample = true;
  notice.event.title = "Title of the achievement";
  notice.event.description = "What it is earned for.";
  notice.event.points = 5;
  if (sClient != nullptr) {
    for (const PortRetroAch::Row& row : sClient->List()) {
      notice.event.title = row.title;
      notice.event.description = row.description;
      notice.event.points = row.points;
      notice.event.badge = row.badge;
      if (kind == PortRetroAch::kEvent_Unlocked || row.missable) {
        break;
      }
    }
  }
  notice.event.kind = kind;
  return notice;
}

void ShowSample() { Notify(Sample(PortRetroAch::kEvent_Unlocked)); }

bool ChallengeWaiting(const std::string& title) {
  return std::any_of(sNotices.begin(), sNotices.end(), [&title](const Notice& notice) {
    return notice.event.kind == PortRetroAch::kEvent_Challenge && notice.event.title == title;
  });
}

bool TakeNotice(Notice& out, const Notice* shown) {
  if (sNotices.empty()) {
    return false;
  }
  if (shown != nullptr) {
    const PortRetroAch::Event& now = shown->event;
    const PortRetroAch::Event& next = sNotices.front().event;
    const bool sooner = next.kind == PortRetroAch::kEvent_Unlocked && now.kind != PortRetroAch::kEvent_Unlocked;
    const bool on = next.kind == PortRetroAch::kEvent_Progress && now.kind == next.kind;
    if (!sooner && !on) {
      return false;
    }
  }
  out = sNotices.front();
  sNotices.pop_front();
  DropBuffer();
  return true;
}

void Draw() {
  if (!PortVr::OpenXRIsRunning() || sNotices.empty() || gpSimplePool == nullptr || gpRender == nullptr ||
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
    Build(font, Line(sNotices.front().event));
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
