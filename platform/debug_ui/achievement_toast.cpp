// F1 overlay: the achievement notice and the badges in the Achievements list. State and
// helpers shared with the other parts are in debug_ui_internal.h.

#include "debug_ui_internal.h"

#include "port_achievement_card.h"
#include "port_achievements.h"
#include "port_retroach.h"
#include "port_utf8_path.h"
#include "vr/openxr_integration.h"

#include <aurora/imgui.h>
#include <png.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace PortDebug {
namespace {

// Decoded once each and kept: 64 x 64.
std::map< std::string, ImTextureID > sBadges;

PortAchievements::Notice sNotice; // the one on screen
double sSince = -1.0;             // when it appeared, below 0 for none

bool DecodePng(const std::vector< uint8_t >& file, uint32_t& width, uint32_t& height, std::vector< uint8_t >& rgba) {
  png_image image = {};
  image.version = PNG_IMAGE_VERSION;
  if (file.empty() || !png_image_begin_read_from_memory(&image, file.data(), file.size())) {
    return false;
  }
  if (image.width == 0 || image.height == 0 || image.width > 1024 || image.height > 1024) {
    png_image_free(&image);
    return false;
  }
  image.format = PNG_FORMAT_RGBA;
  rgba.resize(PNG_IMAGE_SIZE(image));
  width = image.width;
  height = image.height;
  return png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr) != 0;
}

// The set's picture for an achievement, 0 until it's downloaded.
ImTextureID Badge(const std::string& badge) {
  const auto known = sBadges.find(badge);
  if (known != sBadges.end()) {
    return known->second;
  }
  PortRetroAch::Client* client = PortAchievements::Client();
  const std::string path = client != nullptr ? client->BadgeFile(badge) : std::string();
  if (path.empty()) {
    return 0;
  }
  // One a frame: the list asks for all of them at once.
  static int sFrame = -1;
  if (sFrame == ImGui::GetFrameCount()) {
    return 0;
  }
  sFrame = ImGui::GetFrameCount();
  std::ifstream in(PortUtf8::FromUtf8(path), std::ios::binary);
  const std::vector< uint8_t > file((std::istreambuf_iterator< char >(in)), std::istreambuf_iterator< char >());
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector< uint8_t > rgba;
  ImTextureID texture = 0;
  if (DecodePng(file, width, height, rgba)) {
    texture = aurora_imgui_add_texture(width, height, rgba.data());
  }
  sBadges[badge] = texture;
  return texture;
}

} // namespace

void DrawAchievementBadge(const std::string& badge, bool earned, float size) {
  const ImTextureID texture = Badge(badge);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImDrawList* list = ImGui::GetWindowDrawList();
  const float alpha = earned ? 1.f : 0.3f;
  if (texture != 0) {
    list->AddImage(texture, at, ImVec2(at.x + size, at.y + size), ImVec2(0.f, 0.f), ImVec2(1.f, 1.f),
                   PortAchievementCard::Fade(255, 255, 255, 255, alpha));
  } else {
    PortAchievementCard::DrawTrophy(list, at, size, alpha);
  }
  ImGui::Dummy(ImVec2(size, size));
}

namespace {
double ShownFor(const PortRetroAch::Event& event) {
  switch (event.kind) {
  case PortRetroAch::kEvent_Challenge:
    return 8.0;
  case PortRetroAch::kEvent_ChallengeOver:
    return 4.5;
  case PortRetroAch::kEvent_Progress:
    return 3.5;
  default:
    return 7.0;
  }
}

void Accent(PortAchievementCard::Card& card, int r, int g, int b) {
  card.accent[0] = r;
  card.accent[1] = g;
  card.accent[2] = b;
}

double sReminderSample = -1.0; // until when a sample reminder shows

void Preview(PortRetroAch::EEvent kind) {
  const double now = ImGui::GetTime();
  if (sSince >= 0.0 && !sNotice.sample && now - sSince <= ShownFor(sNotice.event)) {
    return;
  }
  sNotice = PortAchievements::Sample(kind);
  sSince = now;
}

// The challenges under way, smaller than the notice, stacked from `place`'s edge.
void DrawReminders(PortAchievementCard::Place place) {
  if (sAchievementReminder != kAchievementReminder_Stay) {
    return;
  }
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  place.scale *= 0.7f;
  int drawn = 0;
  const auto draw = [&](const std::string& title, const std::string& description, const std::string& badge) {
    // Not before or beside the notice that says the same.
    if (drawn == 3 || (sSince >= 0.0 && sNotice.event.kind == PortRetroAch::kEvent_Challenge &&
                       sNotice.event.title == title) ||
        PortAchievements::ChallengeWaiting(title)) {
      return;
    }
    ++drawn;
    PortAchievementCard::Card card;
    card.header = "Challenge under way";
    card.title = title.c_str();
    card.description = description.c_str();
    card.badge = Badge(badge);
    card.alpha = 0.8f;
    Accent(card, 110, 190, 255);
    place.clear = PortAchievementCard::Draw(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size, card, place, 1.f);
  };
  const PortRetroAch::Client* client = PortAchievements::Client();
  if (client != nullptr && PortDebug::Achievements()) {
    for (const PortRetroAch::Row& row : client->Challenges()) {
      draw(row.title, row.description, row.badge);
    }
  }
  if (ImGui::GetTime() < sReminderSample) {
    const PortRetroAch::Event event = PortAchievements::Sample(PortRetroAch::kEvent_Challenge).event;
    draw(event.title, event.description, event.badge);
  }
}
} // namespace

void PreviewAchievementToast() { Preview(PortRetroAch::kEvent_Unlocked); }

void PreviewAchievementChallenge() {
  sReminderSample = -1.0;
  if (sAchievementReminder == kAchievementReminder_Off) {
    return;
  }
  Preview(PortRetroAch::kEvent_Challenge);
  sReminderSample = ImGui::GetTime() + 14.0;
}

void DrawAchievementToast() {
  // In the headset PortAchievements::Draw shows it in the game's picture instead.
  if (PortVr::OpenXRIsRunning()) {
    return;
  }
  PortAchievementCard::Place place;
  place.x = static_cast< float >(sAchievementPlace % 3) * 0.5f;
  place.top = sAchievementPlace >= kAchievementPlace_TopLeft;
  place.scale = sAchievementSize == kAchievementSize_Small ? 0.75f : sAchievementSize == kAchievementSize_Large ? 1.4f : 1.f;
  place.clear = sAchievementPlace == kAchievementPlace_TopCenter ? TopToastStackBottom() : 0.f;

  const double now = ImGui::GetTime();
  if (sSince >= 0.0 && now - sSince > ShownFor(sNotice.event)) {
    sSince = -1.0;
  }
  if (sSince < 0.0) {
    if (PortAchievements::TakeNotice(sNotice)) {
      sSince = now;
    }
  } else {
    const PortRetroAch::Event before = sNotice.event;
    if (PortAchievements::TakeNotice(sNotice, &sNotice)) {
      // A count that moves on stays where it is, and gets its time again.
      const bool same = sNotice.event.kind == PortRetroAch::kEvent_Progress && before.kind == sNotice.event.kind;
      sSince = same ? now - std::min(now - sSince, 0.35) : now;
    }
  }
  if (sSince >= 0.0) {
    const PortRetroAch::Event& event = sNotice.event;
    PortAchievementCard::Place at = place;
    PortAchievementCard::Card card;
    std::string corner = event.points > 0 ? std::to_string(event.points) + " points" : std::string();
    switch (event.kind) {
    case PortRetroAch::kEvent_Challenge:
      card.header = sNotice.sample ? "Test challenge" : "Challenge: you can earn this now";
      Accent(card, 110, 190, 255);
      break;
    case PortRetroAch::kEvent_ChallengeOver:
      card.header = "Challenge over, not earned";
      Accent(card, 230, 120, 100);
      break;
    case PortRetroAch::kEvent_Progress:
      card.header = "Progress";
      corner = event.progress;
      card.done = event.done;
      card.alpha = 0.9f;
      at.scale *= 0.7f; // it comes with every new room, item and scan
      Accent(card, 120, 220, 150);
      break;
    default:
      card.header = sNotice.sample    ? "Test notice"
                    : event.spectator ? "Achievement (spectator, not sent)"
                                      : "Achievement unlocked";
      break;
    }
    card.title = event.title.c_str();
    card.description = event.description.c_str();
    card.points = corner.c_str();
    card.badge = Badge(event.badge);
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    place.clear = PortAchievementCard::Draw(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size, card, at,
                                            PortAchievementCard::Slide(now - sSince, ShownFor(event)));
  }
  DrawReminders(place);
}

} // namespace PortDebug
