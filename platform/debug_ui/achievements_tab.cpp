// F1 overlay: the Achievements page. State and helpers shared with the other parts are in
// debug_ui_internal.h.

#include "debug_ui_internal.h"

#include "port_achievements.h"
#include "port_retroach.h"

#include <cstddef>
#include <string>

namespace PortDebug {

namespace {
// Logging in to RetroAchievements. The password leaves the box as soon as it's handed over.
void DrawRetroAchievements() {
  static char sUser[64];
  static char sPassword[128];
  const PortRetroAch::Status status = PortRetroAch::GetStatus();
  if (status.status == PortRetroAch::kStatus_LoggedOut) {
    ImGui::InputTextWithHint("RetroAchievements name", "your retroachievements.org name", sUser, sizeof(sUser));
    bool login = ImGui::InputTextWithHint("RetroAchievements password", "sent once, never kept", sPassword,
                                          sizeof(sPassword),
                                          ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::BeginDisabled(sUser[0] == 0 || sPassword[0] == 0);
    login = ImGui::Button("Log in to RetroAchievements") || login;
    ImGui::EndDisabled();
    if (login && sUser[0] != 0 && sPassword[0] != 0) {
      PortRetroAch::Login(sUser, sPassword);
      volatile char* at = sPassword;
      for (size_t i = 0; i < sizeof(sPassword); ++i) {
        at[i] = 0;
      }
    }
    ItemHelp("Shows the achievements your account already has. Nothing earned here is sent to it. Only a login token is kept, in retroachievements.txt in "
             "the user folder: don't share that file.");
    if (!status.message.empty()) {
      ImGui::TextWrapped("%s", status.message.c_str());
    }
    return;
  }
  switch (status.status) {
  case PortRetroAch::kStatus_Working:
    ImGui::TextUnformatted("RetroAchievements: logging in...");
    break;
  case PortRetroAch::kStatus_Offline:
    ImGui::Text("RetroAchievements: %s, can't be reached now, trying again later", status.user.c_str());
    break;
  default:
    ImGui::TextColored(ThemeGoodColor(), "RetroAchievements: %s, Casual mode", status.user.c_str());
    ImGui::Text("On your account: %d.", status.onAccount);
    if (!PortRetroAch::kSendAwards) {
      ImGui::TextWrapped("Read only: what you earn here isn't sent to it.");
    } else if (status.waiting > 0) {
      ImGui::Text("Waiting to be sent: %d.", status.waiting);
    }
    break;
  }
  if (!status.message.empty()) {
    ImGui::TextWrapped("%s", status.message.c_str());
  }
  if (ImGui::Button("Log out of RetroAchievements")) {
    PortRetroAch::Logout();
  }
}

enum EGroup { kGroup_Story, kGroup_Upgrades, kGroup_Challenges, kGroup_Exploration, kGroup_Hard, kGroup_Count };
const char* const kGroupNames[kGroup_Count] = {"Story", "Upgrades", "Challenges", "Exploration", "Hard mode"};

EGroup GroupOf(const PortAchievements::Achievement& a) {
  using namespace PortAchievements;
  switch (a.kind) {
  case kKind_Item:
  case kKind_Artifacts:
    return kGroup_Upgrades;
  case kKind_ItemHard:
  case kKind_EventHard:
    return kGroup_Hard;
  case kKind_After:
  case kKind_Before:
    return kGroup_Challenges;
  case kKind_Percent:
    return kGroup_Exploration;
  case kKind_Event:
    break;
  }
  switch (a.item) {
  case kEvent_Queen:
  case kEvent_Escape:
  case kEvent_HiveTotem:
  case kEvent_Ridley:
  case kEvent_Prime:
    return kGroup_Story;
  default:
    return a.item >= kEvent_MapFrigate ? kGroup_Exploration : kGroup_Challenges;
  }
}

void DrawRow(const PortAchievements::Achievement& a, bool earned) {
  // Logged in, the set's own names.
  PortRetroAch::Session::Names names;
  const bool known = PortRetroAch::SetNames(a.set, names) && !names.title.empty();
  const char* name = known ? names.title.c_str() : a.name;
  DrawAchievementBadge(a.set, earned, ImGui::GetTextLineHeightWithSpacing() * 2.f);
  ImGui::SameLine();
  ImGui::BeginGroup();
  if (earned) {
    ImGui::TextColored(ThemeGoodColor(), "%s", name);
  } else {
    ImGui::TextUnformatted(name);
  }
  if (known && names.points > 0) {
    ImGui::SameLine();
    ImGui::TextDisabled("%u points", names.points);
  }
  ImGui::TextWrapped("%s", known ? names.description.c_str() : a.description);
  ImGui::EndGroup();
}
} // namespace

void DrawAchievementsTab() {
  const bool locked = BeginOriginalLocked();
  ImGui::SeparatorText("Achievements");
  bool achievements = sAchievements;
  if (ImGui::Checkbox("Achievements (experimental)", &achievements)) {
    SetAchievements(achievements);
  }
  ItemHelp("Items, bosses, maps, rooms and scans, with a notice for each. What a save "
           "already holds doesn't count. Cheats stop them until a game is loaded; off in randomizer and Archipelago games. "
           "Kept on this PC (achievements.txt), and sent nowhere.");
  SameLineAfterHelp();
  if (ImGui::Button("Test notice")) {
    PortAchievements::ShowSample();
  }
  bool encore = sAchievementEncore;
  if (ImGui::Checkbox("Encore mode", &encore)) {
    SetAchievementEncore(encore);
  }
  ItemHelp("Shows the notice again for achievements you already have, here or on your "
           "RetroAchievements account, once for each game loaded. Nothing you have is lost.");
  if (PortRetroAch::kSendAwards) {
    bool spectator = sAchievementSpectator;
    if (ImGui::Checkbox("Spectator mode", &spectator)) {
      SetAchievementSpectator(spectator);
    }
    ItemHelp("Sends no achievements to RetroAchievements while it's on. They're still earned here, "
             "and go when it's turned off.");
  }
  int place = sAchievementPlace;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
  if (ImGui::Combo("Notice position", &place, "Bottom left\0Bottom center\0Bottom right\0Top left\0Top center\0Top right\0")) {
    SetAchievementPlace(place);
    PreviewAchievementToast();
  }
  int size = sAchievementSize;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
  if (ImGui::Combo("Notice size", &size, "Small\0Medium\0Large\0")) {
    SetAchievementSize(size);
    PreviewAchievementToast();
  }
  ItemHelp("Changing either shows a sample. In the headset the notice is a line of text at the bottom left.");
  if (sAchievements && PortAchievements::CheatUsed()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ThemeWarnColor());
    ImGui::TextWrapped("Cheats were used, or the difficulty is easier than normal: nothing more is earned until "
                       "they're off and a game is loaded.");
    ImGui::PopStyleColor();
  }
  if (sAchievements) {
    DrawRetroAchievements();
  }

  int earned[kGroup_Count] = {};
  int total[kGroup_Count] = {};
  int allEarned = 0;
  for (size_t i = 0; i < PortAchievements::kList.size(); ++i) {
    const EGroup group = GroupOf(PortAchievements::kList[i]);
    const int one = PortAchievements::Earned(i) ? 1 : 0;
    ++total[group];
    earned[group] += one;
    allEarned += one;
  }
  const int all = static_cast< int >(PortAchievements::kList.size());
  const std::string progress = std::to_string(allEarned) + " / " + std::to_string(all);
  ImGui::Spacing();
  ImGui::ProgressBar(static_cast< float >(allEarned) / static_cast< float >(all), ImVec2(-1.f, 0.f), progress.c_str());
  for (int group = 0; group < kGroup_Count; ++group) {
    const std::string title = std::string(kGroupNames[group]) + "  " + std::to_string(earned[group]) + " / " +
                              std::to_string(total[group]);
    ImGui::SeparatorText(title.c_str());
    for (size_t i = 0; i < PortAchievements::kList.size(); ++i) {
      if (GroupOf(PortAchievements::kList[i]) == group) {
        DrawRow(PortAchievements::kList[i], PortAchievements::Earned(i));
      }
    }
  }
  EndOriginalLocked(locked);
}

} // namespace PortDebug
