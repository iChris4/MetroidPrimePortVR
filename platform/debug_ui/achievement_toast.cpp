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

void PreviewAchievementToast() {
  const double now = ImGui::GetTime();
  if (sSince >= 0.0 && !sNotice.sample && now - sSince <= PortAchievementCard::kShownFor) {
    return;
  }
  sNotice = PortAchievements::Sample();
  sSince = now;
}

// The challenges under way and the progress just made, on the other side of the screen's bottom.
static void DrawIndicators() {
  const PortRetroAch::Client* client = PortAchievements::Client();
  if (client == nullptr || !PortDebug::Achievements()) {
    return;
  }
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImDrawList* list = ImGui::GetForegroundDrawList();
  const float text = ImGui::GetFontSize();
  const float size = text * 2.2f;
  const bool left = sAchievementPlace == kAchievementPlace_BottomRight;
  float x = left ? viewport->Pos.x + text : viewport->Pos.x + viewport->Size.x - text - size;
  const float y = viewport->Pos.y + viewport->Size.y - text - size;
  const auto icon = [&](const std::string& badge, const std::string& label) {
    const float width = label.empty() ? 0.f : ImGui::CalcTextSize(label.c_str()).x + text * 0.8f;
    const ImVec2 at(left ? x : x - width, y);
    if (width > 0.f) {
      list->AddRectFilled(at, ImVec2(at.x + size + width, at.y + size), IM_COL32(20, 25, 36, 220), text * 0.3f);
      list->AddText(ImVec2(at.x + size + text * 0.4f, at.y + (size - text) * 0.5f), IM_COL32_WHITE, label.c_str());
    }
    if (const ImTextureID texture = Badge(badge)) {
      list->AddImage(texture, at, ImVec2(at.x + size, at.y + size));
    } else {
      PortAchievementCard::DrawTrophy(list, at, size, 1.f);
    }
    x += (left ? 1.f : -1.f) * (size + width + text * 0.4f);
  };
  if (const PortRetroAch::Row* progress = client->Progress()) {
    icon(progress->badge, progress->progress);
  }
  for (const PortRetroAch::Row& row : client->Challenges()) {
    icon(row.badge, std::string());
  }
}

void DrawAchievementToast() {
  // In the headset PortAchievements::Draw shows it in the game's picture instead.
  if (PortVr::OpenXRIsRunning()) {
    return;
  }
  DrawIndicators();
  const double now = ImGui::GetTime();
  if (sSince < 0.0 || now - sSince > PortAchievementCard::kShownFor) {
    sSince = -1.0;
    if (!PortAchievements::TakeNotice(sNotice)) {
      return;
    }
    sSince = now;
  }
  const PortRetroAch::Event& event = sNotice.event;
  const std::string points = event.points > 0 ? std::to_string(event.points) + " points" : std::string();
  PortAchievementCard::Card card;
  card.header = sNotice.sample              ? "Test notice"
                : sNotice.event.spectator ? "Achievement (spectator, not sent)"
                                          : "Achievement unlocked";
  card.title = event.title.c_str();
  card.description = event.description.c_str();
  card.points = points.c_str();
  card.badge = Badge(event.badge);
  PortAchievementCard::Place place;
  place.x = static_cast< float >(sAchievementPlace % 3) * 0.5f;
  place.top = sAchievementPlace >= kAchievementPlace_TopLeft;
  place.scale = sAchievementSize == kAchievementSize_Small ? 0.75f : sAchievementSize == kAchievementSize_Large ? 1.4f : 1.f;
  place.down = sAchievementPlace == kAchievementPlace_TopCenter ? TopToastStackBottom() : 0.f;
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  PortAchievementCard::Draw(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size, card, place, now - sSince);
}

} // namespace PortDebug
