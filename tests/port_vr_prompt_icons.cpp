// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the headset's controls in place of the game's button prompts
// (platform/include/vr/vr_prompt_icons.h and vr_hint_text.h's MenuControl). Given the folder of
// the icons, it also checks that every picture they name is there.

#include "vr/vr_hint_text.h"
#include "vr/vr_prompt_icons.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>

namespace {

using namespace PortVr::HintText;
using PortVr::PortVrSettings;
namespace Icons = PortVr::PromptIcons;

void Check(bool condition, const std::string& what) {
  if (!condition) {
    std::fprintf(stderr, "vr prompt icons regression failed: %s\n", what.c_str());
    std::abort();
  }
}

void Is(const std::string& got, const char* icon, const char* what) {
  Check(got == icon, std::string(what) + ": " + got);
}

// The icon the game shows for one of its prompts in a menu.
std::string Menu(const PortVrSettings& s, Button button, std::optional<Toward> toward = {}, int family = 0) {
  const Controls c = ControlsFor(s, family);
  const int control = MenuControl({button, toward}, c);
  return OnController(control, c.labels) ? Icons::IconOf(control, c.labels) : std::string();
}

} // namespace

int main(int argc, char** argv) {
  PortVrSettings s;
  s.use_right_hand = true;

  // The menus, the map and the pause screen, right-handed.
  Is(Menu(s, Button::A), "quest_a", "confirm");
  Is(Menu(s, Button::B), "quest_b", "back");
  Is(Menu(s, Button::X), "quest_x", "the map's X");
  Is(Menu(s, Button::Start), "quest_y", "Start");
  Is(Menu(s, Button::Y), "quest_grip_r", "the legend");
  Is(Menu(s, Button::Z), "quest_b", "the map's exit, which has no button of its own");
  Controls title = ControlsFor(s, 0);
  title.title = true;
  Check(MenuControl({Button::Z, {}}, title) == 21, "the title menu's Z, the right stick's click");
  title.exit = true;
  Check(MenuControl({Button::Z, {}}, title) == 18, "but Exit Game's is B");
  Is(Menu(s, Button::L), "quest_trigger_l", "L");
  Is(Menu(s, Button::R), "quest_trigger_r", "R");
  Is(Menu(s, Button::Stick), "quest_stick_l", "the stick");
  Is(Menu(s, Button::Stick, Toward::Up), "quest_stick_l_up", "the stick up");
  Is(Menu(s, Button::Stick, Toward::Right), "quest_stick_l_right", "the stick right");
  Is(Menu(s, Button::CStick, Toward::Down), "quest_stick_r_down", "the C-stick down");
  Is(Menu(s, Button::CStick, Toward::Left), "quest_stick_r_left", "the C-stick left");
  Is(Menu(s, Button::DPad, Toward::Up), "", "no D-pad in the menus");
  Is(Menu(s, Button::None), "", "no prompt");

  // Left-handed, the triggers and the grip change hands and the buttons stay.
  PortVrSettings left = s;
  left.use_right_hand = false;
  Is(Menu(left, Button::A), "quest_a", "confirm, left-handed");
  Is(Menu(left, Button::Start), "quest_y", "Start, left-handed");
  Is(Menu(left, Button::Y), "quest_grip_l", "the legend, left-handed");
  Is(Menu(left, Button::L), "quest_trigger_r", "L, left-handed");
  Is(Menu(left, Button::R), "quest_trigger_l", "R, left-handed");

  // Without the grips nothing sends the game's Y: its own art stays.
  PortVrSettings no_grips = s;
  no_grips.grip_inputs_enabled = false;
  Is(Menu(no_grips, Button::Y), "", "no legend button");

  // A layout of the player's own.
  PortVrSettings custom = s;
  custom.custom_layout_enabled = true;
  custom.custom_confirm = 19;
  custom.custom_back = 1;
  custom.custom_menu_pause = 21;
  custom.custom_map = 5;
  custom.custom_label_profile = 0;
  Is(Menu(custom, Button::A), "quest_trigger_r", "confirm on the trigger");
  Is(Menu(custom, Button::B), "quest_x", "back on X");
  Is(Menu(custom, Button::Start), "quest_stick_r_press", "Start on the stick's click");
  Is(Menu(custom, Button::Z), "quest_stick_l_press", "a map button of its own");
  custom.custom_map = 0;
  Is(Menu(custom, Button::Z), "quest_x", "and without one, the way back");

  // Other controllers.
  Is(Menu(s, Button::A, {}, 1), "quest_a", "the Index's right A");
  Is(Menu(s, Button::X, {}, 1), "", "the Index's left A looks like the right one");
  Is(Menu(s, Button::A, {}, 2), "", "the wands have no A");
  Is(Menu(s, Button::R, {}, 2), "quest_trigger_r", "but a trigger");
  custom.custom_confirm = 17;
  custom.custom_label_profile = 3;
  Is(Menu(custom, Button::A), "playstation_south", "the PSVR2's Cross");
  Is(Menu(custom, Button::B), "playstation_west", "the PSVR2's Square");
  Is(Menu(custom, Button::L), "playstation_lt", "the PSVR2's L2");
  Is(Menu(custom, Button::Y), "playstation_rightshoulder", "the PSVR2's R1");
  Is(Menu(custom, Button::CStick, Toward::Up), "playstation_stick_r_up", "the PSVR2's right stick");

  // The ids a message names its pictures by.
  Check(Icons::TextTag(17, 0) == L"&image=SI,0.70,0.68,DEAE0011;", "the tag");
  Check(Icons::IsTextId(0xDEAE0011) && !Icons::IsTextId(0xDEAE4D90) && !Icons::IsTextId(0xDEAF0011) &&
            !Icons::IsTextId(0xFFFFFFFF),
        "only the pictures' ids"); // DEAE4D90 is a texture of Prime 1's
  for (int labels = 0; labels <= 6; ++labels) {
    for (int binding = 0; binding <= Icons::kRightStick; ++binding) {
      Check(Icons::IconOfText(Icons::TextId(binding, labels)) == Icons::IconOf(binding, labels),
            "an id names its picture");
    }
  }
  Check(Icons::IconOfText(0x05AF9CAA).empty(), "a texture of the game's is no picture of ours");

  // Every picture is there, at the sizes the game's own art has.
  if (argc > 1) {
    std::set<std::string> icons;
    for (int labels = 0; labels <= 6; ++labels) {
      for (int binding = 1; binding <= Icons::kRightStick; ++binding) icons.insert(Icons::IconOf(binding, labels));
    }
    icons.erase("");
    for (const std::string& icon : icons) {
      for (const char* size : {"", "_64x32"}) {
        const std::filesystem::path file = std::filesystem::path(argv[1]) / (icon + size + ".dds");
        Check(std::filesystem::is_regular_file(file), "no " + file.string());
      }
    }
    std::printf("%zu icons\n", icons.size());
  }
  return 0;
}
