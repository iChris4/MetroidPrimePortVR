// F1 overlay: the Achievements page. State and helpers shared with the other parts are in
// debug_ui_internal.h.

#include "debug_ui_internal.h"

#include "port_achievements.h"
#include "port_retroach.h"

#include <cstddef>
#include <string>

namespace PortDebug {

namespace {
void Warning(const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ThemeWarnColor());
  ImGui::TextWrapped("%s", text);
  ImGui::PopStyleColor();
}

// Logging in to RetroAchievements. The password leaves the box as soon as it's handed over.
void DrawLogin(PortRetroAch::Client& client) {
  static char sUser[64];
  static char sPassword[128];
  const PortRetroAch::Status& status = client.GetStatus();
  if (status.status == PortRetroAch::kStatus_LoggedOut) {
    ImGui::InputTextWithHint("RetroAchievements name", "your retroachievements.org name", sUser, sizeof(sUser));
    bool login = ImGui::InputTextWithHint("RetroAchievements password", "sent once, never kept", sPassword,
                                          sizeof(sPassword),
                                          ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::BeginDisabled(sUser[0] == 0 || sPassword[0] == 0);
    login = ImGui::Button("Log in to RetroAchievements") || login;
    ImGui::EndDisabled();
    if (login && sUser[0] != 0 && sPassword[0] != 0) {
      client.Login(sUser, sPassword);
      volatile char* at = sPassword;
      for (size_t i = 0; i < sizeof(sPassword); ++i) {
        at[i] = 0;
      }
    }
    ItemHelp("Your retroachievements.org account, for the GameCube game's achievements, in Casual mode. "
             "Only a login token is kept, in retroachievements.txt in the user folder: don't share that file.");
  } else {
    switch (status.status) {
    case PortRetroAch::kStatus_Working:
      ImGui::TextUnformatted("RetroAchievements: logging in...");
      break;
    case PortRetroAch::kStatus_Offline:
      ImGui::Text("RetroAchievements: %s, can't be reached now, trying again", status.user.c_str());
      break;
    default:
      ImGui::TextColored(ThemeGoodColor(), "RetroAchievements: %s, Casual mode", status.user.c_str());
      break;
    }
    if (ImGui::Button("Log out of RetroAchievements")) {
      client.Logout();
      return;
    }
  }
  if (!client.GetStatus().message.empty()) {
    Warning(client.GetStatus().message.c_str());
  }
}

void DrawRow(const PortRetroAch::Row& row) {
  DrawAchievementBadge(row.badge, row.unlocked, ImGui::GetTextLineHeightWithSpacing() * 2.f);
  ImGui::SameLine();
  ImGui::BeginGroup();
  if (row.unlocked) {
    ImGui::TextColored(ThemeGoodColor(), "%s", row.title.c_str());
  } else {
    ImGui::TextUnformatted(row.title.c_str());
  }
  ImGui::SameLine();
  if (row.progress.empty() || row.unlocked) {
    ImGui::TextDisabled("%u points", row.points);
  } else {
    ImGui::TextDisabled("%u points, %s", row.points, row.progress.c_str());
  }
  if (row.unsupported) {
    ImGui::SameLine();
    ImGui::TextDisabled("(not supported)");
  }
  ImGui::TextWrapped("%s", row.description.c_str());
  ImGui::EndGroup();
}

void DrawList(const PortRetroAch::Client& client) {
  const PortRetroAch::Status& status = client.GetStatus();
  if (!status.game || status.total == 0) {
    return;
  }
  const std::string progress = std::to_string(status.unlocked) + " / " + std::to_string(status.total) + ", " +
                               std::to_string(status.points) + " / " + std::to_string(status.allPoints) + " points";
  ImGui::Spacing();
  ImGui::ProgressBar(static_cast< float >(status.unlocked) / static_cast< float >(status.total), ImVec2(-1.f, 0.f),
                     progress.c_str());
  int order = sAchievementOrder;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
  if (ImGui::Combo("List by", &order, "Kind\0Locked and unlocked\0")) {
    SetAchievementOrder(order);
  }
  int show = sAchievementShow;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
  if (ImGui::Combo("Show achievements", &show, "All\0Locked\0Unlocked\0")) {
    SetAchievementShow(show);
  }

  const bool byState = sAchievementOrder == kAchievementOrder_State;
  static const char* const kKinds[PortRetroAch::kGroup_Count] = {"Bosses and story", "Challenges", "Upgrades",
                                                                 "Exploration",      "Hard mode",  "Other"};
  static const char* const kStates[] = {"Locked", "Unlocked"};
  const auto groupOf = [byState](const PortRetroAch::Row& row) {
    return byState ? (row.unlocked ? 1 : 0) : static_cast< int >(PortRetroAch::GroupOf(row));
  };
  const auto shown = [](const PortRetroAch::Row& row) {
    return sAchievementShow == kAchievementShow_All || row.unlocked == (sAchievementShow == kAchievementShow_Unlocked);
  };
  for (int group = 0; group < (byState ? 2 : static_cast< int >(PortRetroAch::kGroup_Count)); ++group) {
    int unlocked = 0;
    int total = 0;
    int rows = 0;
    for (const PortRetroAch::Row& row : client.List()) {
      if (groupOf(row) == group) {
        ++total;
        unlocked += row.unlocked ? 1 : 0;
        rows += shown(row) ? 1 : 0;
      }
    }
    if (rows == 0) {
      continue;
    }
    // The count is left out of the id, so a header stays as it was left.
    const std::string name = byState ? kStates[group] : kKinds[group];
    const std::string title = name + "  " +
                              (byState ? std::to_string(total) : std::to_string(unlocked) + " / " + std::to_string(total)) +
                              "###achievements-" + name;
    if (!ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
      continue;
    }
    for (const bool done : {false, true}) { // the ones still to earn first
      for (const PortRetroAch::Row& row : client.List()) {
        if (row.unlocked == done && groupOf(row) == group && shown(row)) {
          DrawRow(row);
        }
      }
    }
  }
}
} // namespace

void DrawAchievementsTab() {
  const bool locked = BeginOriginalLocked();
  ImGui::SeparatorText("Achievements");
  bool achievements = sAchievements;
  if (ImGui::Checkbox("Achievements (experimental)", &achievements)) {
    SetAchievements(achievements);
  }
  ItemHelp("RetroAchievements' set for the GameCube game, in Casual mode. Needs an account there. Cheats stop "
           "them until a game is loaded; off in randomizer and Archipelago games.");
  SameLineAfterHelp();
  if (ImGui::Button("Test notice")) {
    PortAchievements::ShowSample();
  }
  bool encore = sAchievementEncore;
  if (ImGui::Checkbox("Encore mode", &encore)) {
    SetAchievementEncore(encore);
  }
  ItemHelp("Lets you earn again, with the notice, the achievements your account already has: once each "
           "time the game is started. Nothing you have is lost.");
  bool spectator = sAchievementSpectator;
  if (ImGui::Checkbox("Spectator mode", &spectator)) {
    SetAchievementSpectator(spectator);
  }
  ItemHelp("Sends nothing to RetroAchievements while it's on. What you earn meanwhile isn't kept.");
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
  int reminder = sAchievementReminder;
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.f);
  if (ImGui::Combo("Challenges and progress", &reminder, "Off\0Notice\0Notice and reminder\0")) {
    SetAchievementReminder(reminder);
    PreviewAchievementChallenge();
  }
  ItemHelp("A notice when an achievement you could lose can be earned (a boss fight, say) and when a counted one "
           "moves. The reminder keeps what to do on screen while the challenge lasts. Same place and size as "
           "the notice.");
  if (sAchievements && sAchievementSpectator) {
    Warning("Spectator mode is on: what you earn isn't sent to your account, or kept.");
  }
  if (sAchievements) {
    if (*PortAchievements::Unsupported() != 0) {
      Warning(PortAchievements::Unsupported());
    }
    if (PortAchievements::CheatUsed()) {
      Warning("Cheats were used, or the difficulty is easier than normal: nothing is earned until they're off "
              "and a game is loaded.");
    }
    if (PortRetroAch::Client* client = PortAchievements::Client()) {
      DrawLogin(*client);
      DrawList(*client);
    }
  }
  EndOriginalLocked(locked);
}

} // namespace PortDebug
