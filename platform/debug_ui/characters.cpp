// F1 overlay: Mods > Select a character. State and helpers shared with the other parts are in
// debug_ui_internal.h.

#include "debug_ui_internal.h"

#include "port_beam_colours.h"
#include "port_characters_mod.h"
#include "port_hunters_mod.h"
#include "port_mods.h"
#include "port_prime_pirates_mod.h"
#include "port_prime3_suits_mod.h"
#include "port_savestate.h"

#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace PortDebug {
// Whether an import of the port's own is older than this build. port_mods marks an import made by the
// Remastered importer on its ModInfo; the others keep their own stamps instead (port_dread_samus_mod.h,
// port_echoes_suits_mod.h), which the loader reports among the status messages.
bool ModImportStale(const PortMods::Status& status, const char* modName) {
  return std::any_of(status.messages.begin(), status.messages.end(), [modName](const std::string& message) {
    return message.find(modName) != std::string::npos &&
           message.find("imported by an older version") != std::string::npos;
  });
}

namespace {
using namespace PortCharacters;

// The game's own names, over its characters in the list.
const char* GameName(int game) {
  static constexpr const char* kNames[] = {"Samus",       "Prime",   "Prime 2: Echoes", "Prime 3: Corruption",
                                           "Prime Hunters", "Other M"};
  return kNames[game];
}

std::string FullName(Part part, int character) {
  if (IsSet(character)) {
    return std::string(Name(character)) + " (" + GameName(Game(character)) + ")";
  }
  return part == kBody ? Name(character) : ArmName(part, SameArm(part, character));
}

// In its group of the list: without the game, which stands above.
std::string ListName(Part part, int character) {
  std::string name = part == kBody || IsSet(character) ? Name(character) : ArmName(part, SameArm(part, character));
  if (character > kSamusPrime && IsSamus(character)) { // "Samus (Dread)"
    name = name.substr(name.find('(') + 1);
    name.pop_back();
  } else if (const size_t at = name.find(" (Other M)"); at != std::string::npos) {
    name.resize(at);
  }
  return name;
}

// Past the longest name of the list, where the notes start.
float NoteColumn(Part part) {
  float width = 0.f;
  const auto count = [&](int character) {
    if (Known(character)) {
      width = std::max(width, ImGui::CalcTextSize(ListName(part, character).c_str()).x);
    }
  };
  for (int samus = 0; samus < kSamusCount; ++samus) {
    count(samus);
  }
  for (int game = 1; game < kGameCount; ++game) {
    count(game * 100 + kFederation);
    for (int number = 0; number <= Count(game); ++number) {
      count(game * 100 + number);
    }
  }
  return width + ImGui::GetFontSize() * 2.f;
}

// What there is to know of it: the suits a Samus has, or who a set puts in each.
std::string Note(int character) {
  static constexpr const char* kSuits[kSamusCount] = {
      "the game's own suits",   "",                              "Varia, Dark and Light",
      "Varia, PED, corrupted", "one suit",                       "Power and Varia",
      "Power, Varia, Gravity, Metroid", "Remastered's, over any mod"};
  if (IsSamus(character)) {
    return kSuits[character];
  }
  switch (character) {
  case 100: return "Space Pirate, Shadow Pirate; Flying Pirate with the Space Jump; Aqua Pirate, Phazon Trooper";
  case 102: return TrooperLights() ? "its lights follow the beam" : "";
  case 201:
  case 202: return "her Morph Ball, blue Power Beam";
  case 301: return "blue Power Beam; her Morph Ball needs Prime 2's";
  case 302: return "a pistol, Other M's if that is imported";
  default: break;
  }
  std::string note, last;
  for (int suit = 0; IsSet(character) && suit < PortPrime3Suits::kSuitCount; ++suit) {
    std::string name = ListName(kBody, OfSuit(character, suit));
    if (name != last) {
      note += (note.empty() ? "" : ", ") + name;
      last = name;
    }
  }
  return note;
}

void Heading(const char* text) {
  ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
  ImGui::TextUnformatted(text);
  ImGui::PopStyleColor();
  ImGui::Separator();
}

// The list for one part of one suit, or of every suit: Samus by game, then each game's characters. A
// game that is not imported is a line that says so.
void DrawCharacterCombo(const char* label, Part part, int suit, const PortMods::Status& status) {
  const float em = ImGui::GetFontSize();
  const int now = Get(part, suit);
  // One that follows another shows what that comes to, dimmed.
  const bool follows = suit != kEverySuit && (now == kSame || now == kOwn);
  const std::string preview = now == kOwn && !follows ? "The character's own"
                              : follows ? FullName(part, Wanted(part, suit))
                                        : FullName(part, now);
  ImGui::SetNextWindowSizeConstraints(ImVec2(em * 30.f, 0.f), ImVec2(em * 70.f, em * 32.f));
  if (follows) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  }
  const bool open = ImGui::BeginCombo(label, preview.c_str(), ImGuiComboFlags_HeightLargest);
  if (follows) {
    ImGui::PopStyleColor();
  }
  if (!open) {
    return;
  }
  const float column = NoteColumn(part);
  const auto pick = [&](int character, const std::string& name, const std::string& note) {
    const bool chosen = character == now || (part != kBody && now >= 0 && !IsSet(now) && character == SameArm(part, now));
    if (ImGui::Selectable((name + "##" + std::to_string(character)).c_str(), chosen)) {
      Set(part, suit, character);
      MarkDirty();
    }
    if (chosen) {
      ImGui::SetItemDefaultFocus();
    }
    if (!note.empty()) {
      ImGui::SameLine(column);
      ImGui::TextDisabled("%s", note.c_str());
    }
  };
  const auto there = [&](const std::string& modName) {
    return !ModImportStale(status, modName.c_str()) &&
           std::any_of(status.mods.begin(), status.mods.end(),
                       [&](const PortMods::ModInfo& m) { return m.name == modName && m.enabled; });
  };
  if (suit != kEverySuit) {
    pick(kSame, "Same as every suit", "");
  }
  if (part != kBody) {
    pick(kOwn, "The character's own", "whoever is played");
  }
  Heading(GameName(0));
  std::string missing;
  for (int samus = kSamus; samus < kSamusCount; ++samus) {
    if (samus == kSamusPrime) {
      continue;
    }
    if (*SamusMod(samus) == '\0' || there(SamusMod(samus))) {
      pick(samus, ListName(part, samus), part == kBody ? Note(samus) : "");
    } else {
      missing += (missing.empty() ? "" : ", ") + ListName(part, samus);
    }
  }
  if (!missing.empty()) {
    ImGui::TextDisabled("Not imported: %s", missing.c_str());
  }
  for (int game = 1; game < kGameCount; ++game) {
    Heading(GameName(game));
    if (!there(kGames[game].mod)) {
      ImGui::TextDisabled("Not imported");
      continue;
    }
    if (suit == kEverySuit) {
      pick(game * 100, ListName(part, game * 100), Note(game * 100));
      if (Known(game * 100 + kFederation)) {
        pick(game * 100 + kFederation, ListName(part, game * 100 + kFederation), Note(game * 100 + kFederation));
      }
    }
    for (int number = 1; number <= Count(game); ++number) {
      const int character = game * 100 + number;
      // Hunters' and Other M's Samus are in her group, and arms that are the same are listed once.
      const bool samus = character == 403 || character == 501 || character == 502;
      if (game == 1 && PortPrimePirates::SameTrooper(number)) {
        continue;
      }
      if (!samus && (part == kBody || SameArm(part, character) == character)) {
        pick(character, ListName(part, character), part == kBody ? Note(character) : "");
      }
    }
  }
  ImGui::EndCombo();
}

// Who is played, and whose arms the first person has: every game's characters in one list.
void DrawCharacters(const PortMods::Status& status) {
  ImGui::TextWrapped("Whose suits Samus wears, or who is played in her place, with any other's arms, from the games "
                     "imported above.");
  const float width = std::min(ImGui::GetFontSize() * 26.f, ImGui::GetContentRegionAvail().x * 0.7f);
  ImGui::SeparatorText("For every suit");
  ImGui::PushItemWidth(width);
  DrawCharacterCombo("Character", kBody, kEverySuit, status);
  ItemHelp("The body in place of every suit's, in third person, cutscenes and the pause screen. The Morph Ball is "
           "Prime's, but Dark Samus rolls as hers once the Echoes suits are imported. Samus of a game wears its "
           "suits and always rolls in its balls; where that game has no such suit, Prime's. Prime 1 (Normal) is "
           "the game as it is, with Remastered's suits if that mod is on.");
  DrawCharacterCombo("Left arm", kLeftArm, kEverySuit, status);
  ItemHelp("In first person, for the scan and the grapple.");
  DrawCharacterCombo("Weapon arm", kGun, kEverySuit, status);
  ItemHelp("The first-person gun: Samus' arm cannon as each game has it, a pirate's forearm with the weapon it "
           "carries, the Federation's weapon for the troopers, Gandrayda and Dane, a sidearm for Zero Suit Samus. Its "
           "lights take the beam's colour.");
  ImGui::PopItemWidth();

  // What that comes to in each suit; any can have one of its own.
  ImGui::SeparatorText("Suit by suit");
  if (ImGui::BeginTable("##suits", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn("Suit", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Character", ImGuiTableColumnFlags_WidthStretch, 1.2f);
    ImGui::TableSetupColumn("Left arm", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Weapon arm", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
    for (int suit = 0; suit < PortPrime3Suits::kSuitCount; ++suit) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(PortPrime3Suits::kSuitNames[suit]);
      for (const Part part : {kBody, kLeftArm, kGun}) {
        ImGui::TableNextColumn();
        ImGui::PushID(suit * kPartCount + part);
        ImGui::SetNextItemWidth(-1.f);
        DrawCharacterCombo("##suit", part, suit, status);
        ImGui::PopID();
      }
    }
    ImGui::EndTable();
  }
  const bool mixed = [] {
    for (int suit = 0; suit < PortPrime3Suits::kSuitCount; ++suit) {
      for (const Part part : {kBody, kLeftArm, kGun}) {
        if (Get(part, suit) != kSame) {
          return true;
        }
      }
    }
    return false;
  }();
  ImGui::TextDisabled("Dimmed: as chosen for every suit.");
  if (mixed) {
    ImGui::SameLine();
    if (ImGui::SmallButton("All as every suit")) {
      for (int suit = 0; suit < PortPrime3Suits::kSuitCount; ++suit) {
        for (const Part part : {kBody, kLeftArm, kGun}) {
          Set(part, suit, kSame);
        }
      }
      MarkDirty();
    }
  }

  ImGui::SeparatorText("Extras");
  int colours = PortBeamColours::GameColours();
  ImGui::SetNextItemWidth(width);
  if (ImGui::Combo("Shots and doors", &colours, "Normal\0Prime 2\0Prime 3\0")) {
    PortBeamColours::SetGameColours(colours);
    MarkDirty();
  }
  ItemHelp("The colours of the beams and of the doors they open, in the rooms and on the map, whatever the cannon. "
           "Prime 2: Ice is purple, Wave grey and Plasma gold. Prime 3: a deeper blue, green and orange. A colour "
           "picked in Video > Display > Beam colours comes first.");
  bool cloak = Cloak();
  if (ImGui::Checkbox("The Shadow Pirate cloaks now and then", &cloak)) {
    SetCloak(cloak);
    MarkDirty();
  }
  ItemHelp("It flickers and fades from sight for a moment, as in the game, and so does its gun arm. Enemies see it "
           "all the same.");
  bool lights = TrooperLights();
  if (ImGui::Checkbox("The troopers' lights follow the beam", &lights)) {
    SetTrooperLights(lights);
    MarkDirty();
  }
  ItemHelp("The enemy troopers' lights take the colour chosen for the beam that hurts them, in Video > Display > Beam "
           "colours or in Shots and doors; the trooper you play as, that of the beam you hold. Off, each keeps its own.");
  bool smooth = PortHunters::Smooth();
  if (ImGui::Checkbox("Smooth the hunters' textures", &smooth)) {
    PortHunters::SetSmooth(smooth);
    MarkDirty();
  }
  ItemHelp("Off shows the Nintendo DS' pixels as they are; on, the same pictures without them.");
  if (!Applied() || !PortHunters::SmoothApplied()) {
    ImGui::Spacing();
    if (ImGui::Button("Reload mods to apply##characters")) {
      PortSaveState::RequestModReload();
    }
    ImGui::SameLine();
    ImGui::TextColored(ThemeWarnColor(), "Changed. The gun, from the next beam selected.");
  }
}
} // namespace

// Under the imports it picks from.
void DrawCharacterMenu() {
  if (StartSection("Mods", "Select a character")) {
    ImGui::SetScrollHereY(0.f);
  }
  ImGui::SeparatorText("Select a character");
  DrawCharacters(PortMods::CurrentStatus());
}
} // namespace PortDebug
