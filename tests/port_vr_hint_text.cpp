// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the game's hints in the VR controls' words (platform/include/vr/vr_hint_text.h). The
// sentences are made up: the game's own come from the player's disc.

#include "vr/vr_hint_table.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace PortVr::HintText;
using PortVr::PortVrSettings;
using PortVr::JumpControl::Mode;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr hint text regression failed: %s\n", what);
    std::abort();
  }
}

// The button pictures, by made-up texture ids.
Picture PictureFor(uint32_t texture) {
  switch (texture) {
  case 0xA0: return {Button::A, {}};
  case 0xB0: return {Button::B, {}};
  case 0xC0: return {Button::X, {}};
  case 0xD0: return {Button::Y, {}};
  case 0x10: return {Button::L, {}};
  case 0x20: return {Button::R, {}};
  case 0x30: return {Button::Stick, {}};
  case 0x31: return {Button::Stick, Toward::Left};
  case 0x40: return {Button::CStick, {}};
  case 0x41: return {Button::CStick, Toward::Left};
  case 0x50: return {Button::DPad, {}};
  case 0x51: return {Button::DPad, Toward::Down};
  default: return {};
  }
}

const std::wstring kA = L"&image=SI,0.70,0.68,000000A0;";
const std::wstring kB = L"&image=SI,0.70,0.68,000000B0;";
const std::wstring kX = L"&image=SI,0.70,1.0,000000C0;";
const std::wstring kY = L"&image=SI,1.0,0.68,000000D0;";
const std::wstring kL = L"&image=SA,3.0,1.0,1.0,00000010,00000010;";
const std::wstring kR = L"&image=A,3.0,00000020,00000020;";
const std::wstring kStick = L"&image=SA,7.0,0.6,1.0,00000030,00000031,00000030;";
const std::wstring kBeam = L"&image=SA,3.0,0.6,1.0,00000040,00000041;";
const std::wstring kBeamLit = L"&image=SA,3.0,0.6,1.0,00000041,00000040;"; // the pushed frame first
const std::wstring kVisor = L"&image=SA,3.0,0.6,0.85,00000050,00000051;";
const std::wstring kVisors = L"&image=SI,0.6,0.85,00000050;";
const std::wstring kIcon = L"&image=SI,0.70,0.68,000000FF;"; // no button

std::wstring Say(const std::wstring& text, About about, const PortVrSettings& settings, int family = 0) {
  return Rewrite(text, about, ControlsFor(settings, family), PictureFor);
}

void Says(const std::wstring& text, About about, const PortVrSettings& settings, const wchar_t* words,
          const char* what, int family = 0) {
  const std::wstring got = Say(text, about, settings, family);
  if (got != words) {
    std::fprintf(stderr, "vr hint text regression failed: %s: \"%ls\"\n", what, got.c_str());
    std::abort();
  }
}

} // namespace

int main() {
  PortVrSettings s;
  s.use_right_hand = true;
  s.xr_dpad_enabled = true;

  // Each button, on foot and in Morph Ball.
  Says(L"&just=center;Press " + kA + L" to fire.", About::Foot, s, L"&just=center;Press the right trigger to fire.",
       "A on foot; the layout tag stays");
  Says(L"Press " + kA + L" to drop it.", About::Ball, s, L"Press A to drop it.", "A in Morph Ball");
  Says(L"Hold " + kB + L" to go fast, then release " + kB + L".", About::Ball, s,
       L"Hold B to go fast, then release B.", "B in Morph Ball");
  Says(L"Press " + kX + L" to curl up. Press " + kX + L" again to leave.", About::Ball, s,
       L"Press X to curl up. Press X again to leave.", "X, in and out");
  Says(L"Launch it with " + kY + L".", About::Foot, s, L"Launch it with the right grip.", "Y on foot");
  Says(L"Press " + kY + L" to drop the big one.", About::Ball, s, L"Press the right grip to drop the big one.",
       "Y in Morph Ball");
  Says(L"Press and hold " + kL + L" to lock on. Release " + kL + L" to stop.", About::Foot, s,
       L"Press and hold the left trigger to lock on. Release the left trigger to stop.", "L");
  Says(L"Press and hold " + kR + L" to cling.", About::Ball, s, L"Press and hold the right trigger to cling.", "R");
  Says(L"Use " + kStick + L" while holding " + kL + L" to circle.", About::Foot, s,
       L"Use the left stick while holding the left trigger to circle.", "the stick");
  Says(L"Use the " + kStick + L" to swing.", About::Foot, s, L"Use the left stick to swing.", "one article is enough");
  Says(L"Use the Control Stick to roll.", About::Ball, s, L"Use the left stick to roll.", "the stick in words");
  Says(L"Press START to read it.", About::Foot, s, L"Press Y to read it.", "Start in words");
  Says(L"Pull " + kIcon + L" with " + kL + L".", About::Foot, s, (L"Pull " + kIcon + L" with the left trigger.").c_str(),
       "a picture that is no button stays");

  // With the headset's icons at hand, a button that has its name on it is shown, on foot and in
  // the messages with words of their own. A trigger or a grip is named with its picture after it,
  // and shown alone from the second time on. The sticks stay in words.
  const auto shows = [&](const std::wstring& text, About about, const PortVrSettings& settings, int family,
                         const std::wstring& words, const char* what, bool english = true) {
    Controls c = ControlsFor(settings, family);
    c.pictures = true;
    const std::wstring got = Rewrite(text, about, c, PictureFor, english);
    if (got != words) {
      std::fprintf(stderr, "vr hint text regression failed: %s: \"%ls\"\n", what, got.c_str());
      std::abort();
    }
  };
  const auto pic = [](int control) { return PortVr::PromptIcons::TextTag(control, 0); };
  shows(L"Press " + kX + L" to curl up. Press " + kX + L" again to leave.", About::Ball, s, 0,
        L"Press " + pic(1) + L" to curl up. Press " + pic(1) + L" again to leave.", "the X button, shown");
  shows(L"Drop it " + kA + L" there with the others.", About::Ball, s, 0, L"Drop it " + pic(17) + L" there with the others.",
        "a picture needs no brackets");
  shows(L"Press " + kA + L" to fire.", About::Foot, s, 0, L"Press the right trigger " + pic(19) + L" to fire.",
        "the trigger, named and shown");
  shows(L"Hold " + kL + L" to lock on, and " + kY + L" to fire. Release " + kL + L" to stop.", About::Foot, s, 0,
        L"Hold the left trigger " + pic(3) + L" to lock on, and the right grip " + pic(20) + L" to fire. Release " +
            pic(3) + L" to stop.",
        "the second time, shown alone");
  shows(L"Use the Beam " + kA + L" to open doors.", About::Foot, s, 0, L"Use the Beam " + pic(19) + L" to open doors.",
        "without a verb, the picture in the picture's place");
  shows(kR + L" to cling.", About::Ball, s, 0, L"Hold the right trigger " + pic(19) + L" to cling.",
        "first in the message");
  shows(L"Use " + kStick + L" to swing.", About::Foot, s, 0, L"Use the left stick to swing.", "the stick, in words");
  shows(L"Press " + kBeam + L" to switch to it.", About::Foot, s, 0,
        L"Hold " + pic(18) + L" and point the cannon left to switch to it.", "a beam, with its button shown");
  shows(L"Press START to read it.", About::Foot, s, 0, L"Press " + pic(2) + L" to read it.", "Start, shown");
  shows(L"Press " + kX + L" to curl up.", About::Ball, s, 1, L"Press the left A button to curl up.",
        "the Index's two As need the hand");

  // Another language keeps its words and has every control shown.
  shows(L"Appuyez sur " + kA + L" pour tirer.", About::Foot, s, 0, L"Appuyez sur " + pic(19) + L" pour tirer.",
        "the trigger in French", false);
  shows(L"Maintenez " + kL + L" et poussez " + kStick + L" pour tourner, " + kIcon + L".", About::Foot, s, 0,
        L"Maintenez " + pic(3) + L" et poussez " + pic(10) + L" pour tourner, " + kIcon + L".",
        "a trigger, a stick and a picture that is no button", false);
  shows(kX + L" vous met en boule, " + kX + L" vous en sort.", About::Ball, s, 0,
        pic(1) + L" vous met en boule, " + pic(1) + L" vous en sort.", "in and out", false);
  shows(L"Appuyez sur " + kBeam + L" ou " + kVisor + L", puis sur START.", About::Foot, s, 0,
        L"Appuyez sur " + pic(18) + L" ou " + pic(9) + L", puis sur " + pic(2) + L".",
        "a beam's button, a visor's stick and Start", false);
  shows(L"Rien.", About::Foot, s, 0, L"", "nothing to show", false);
  Check(Rewrite(L"Appuyez sur " + kA + L" pour tirer.", About::Foot, ControlsFor(s), PictureFor, false).empty(),
        "without the icons another language is left alone");

  // A picture without a verb in front.
  Says(L"Use the Beam " + kA + L" to open doors.", About::Foot, s, L"Use the Beam (right trigger) to open doors.",
       "in brackets");
  Says(kR + L" to cling.", About::Ball, s, L"Hold the right trigger to cling.", "first in the message");

  // The beams and the visors have no button of their own.
  Says(L"Press " + kBeam + L" to switch to it.", About::Foot, s, L"Hold B and point the cannon left to switch to it.",
       "a beam");
  Says(L"Now press " + kBeamLit + L" to switch.", About::Foot, s, L"Now hold B and point the cannon left to switch.",
       "a beam, in the middle of a sentence");
  Says(L"Press " + kVisor + L" to see it. Use " + kVisors + L" to pick another.", About::Foot, s,
       L"Push the left stick down beside your head to see it. Push the left stick beside your head to pick another.",
       "the visors at the head");
  PortVrSettings panel = s;
  panel.xr_dpad_enabled = false;
  Says(L"Press " + kVisor + L" to see it. Use " + kVisors + L" to pick another.", About::Foot, panel,
       L"Click the right stick and touch its icon with your left hand to see it. Click the right stick to pick another.",
       "the visors on the quick panel");

  // Jumping: on the button, the stick or both, as the JUMP setting has it.
  const std::wstring jump = L"Tap " + kB + L" to jump, then press " + kB + L" again.";
  s.jump_control = Mode::Both;
  Says(L"Tap " + kB + L" to jump.", About::Jump, s, L"Tap A or push the right stick up to jump.", "both, spelled out");
  Says(jump, About::Foot, s, L"Tap A to jump, then press A again.", "both, briefly");
  s.jump_control = Mode::Stick;
  Says(jump, About::Jump, s, L"Push the right stick up to jump, then push the right stick up again.", "the stick");
  Says(L"Press and hold " + kB + L" to rise. Release " + kB + L" to sink.", About::Foot, s,
       L"Push and hold the right stick up to rise. Release the right stick to sink.", "the stick held");
  s.jump_control = Mode::Button;
  Says(L"Tap " + kB + L" to jump.", About::Jump, s, L"Tap A to jump.", "the button");
  s.jump_control = Mode::Both;
  Says(L"Tap " + kB + L" to jump.", About::Jump, s, L"Push the right trackpad up to jump.", "wands have no A", 2);

  // The hints with words of their own.
  Says(L"&just=center;Use " + kStick + L" while pressing " + kR + L" to look.", About::HighAim, s,
       L"&just=center;Point the cannon up to shoot high targets.", "aiming high");
  Says(L"Hold " + kR + L" to look.", About::LookAround, s,
       L"Turn your head to look around, and aim by pointing the cannon.", "looking around");
  const std::wstring dash = L"Use " + kStick + L" and tap " + kB + L" to dash.";
  s.dodge_flick = true;
  Says(dash, About::Dash, s, L"Locked on, push the left stick to a side and flick that hand to dash.", "the flick");
  s.dodge_flick = false;
  Says(dash, About::Dash, s, L"Use the left stick and tap A to dash.", "no flick");
  const std::wstring map = L"Press Z to open the map.";
  Says(map, About::Map, s,
       L"Click the right stick and touch the Map icon with your left hand to access the map. Press B to resume "
       L"play.",
       "the map on the quick panel");

  // The cannon in the left hand.
  PortVrSettings left = s;
  left.use_right_hand = false;
  left.dodge_flick = true;
  Says(L"Press " + kA + L" to fire.", About::Foot, left, L"Press the left trigger to fire.", "left-handed A");
  Says(L"Press " + kBeam + L" to switch.", About::Foot, left, L"Hold Y and point the cannon left to switch.",
       "left-handed beam");
  Says(dash, About::Dash, left, L"Locked on, push the left stick to a side and flick your right hand to dash.",
       "left-handed flick");
  Says(L"Press START to read it.", About::Foot, left, L"Press B to read it.", "left-handed Start");

  // A custom layout: its own controls, and the map on one of them.
  PortVrSettings custom = s;
  custom.custom_layout_enabled = true;
  custom.custom_shoot = 20;
  custom.custom_map = 5;
  custom.custom_label_profile = 3;
  custom.custom_visor_mode = 1;
  custom.custom_visor_hold = 4;
  Says(L"Press " + kA + L" to fire.", About::Foot, custom, L"Press the right grip to fire.", "custom A");
  Says(map, About::Map, custom,
       L"Press the left stick to access the map. Press Circle to resume play.", "custom map");
  Says(L"Press " + kVisor + L" to see it.", About::Foot, custom,
       L"Hold the left grip and push the left stick down to see it.", "custom visors");
  custom.custom_missile = 0;
  Check(Say(L"Launch it with " + kY + L".", About::Foot, custom).empty(), "no control: the game's text");
  Says(L"Hold " + kA + L", then press " + kY + L" to fire.", About::Foot, custom,
       (L"Hold the right grip, then press " + kY + L" to fire.").c_str(), "the picture that has none stays");

  // What stays the game's.
  Check(Say(L"Nothing to press here, to be sure.", About::Foot, s).empty(), "no picture");
  Check(Say(L"Appuyez sur " + kA + L" pour tirer.", About::Foot, s).empty(), "not English");
  Check(Say(L"Aim " + kIcon + L" to win.", About::Foot, s).empty(), "no button");
  Check(Say(L"Press &image=SI,1.0", About::Foot, s).empty(), "a broken tag");

  // The table.
  Check(Find(0x657E3425, 0) != nullptr && Find(0x657E3425, 0)->about == About::Jump, "the jump hint");
  Check(Find(0x480FE92F, 1) != nullptr && Find(0x480FE92F, 0) == nullptr, "the map box's second page only");
  Check(HasEntries(0x480FE92F) && !HasEntries(0x480FE930), "which tables to ask about");
  Check(!HasEntries(0x6BA6A287), "the scan tutorial is vr_scan_tutorial.h's");
  Check(Find(0, 0) == nullptr && !HasEntries(0) && !HasEntries(0xFFFFFFFF), "the rest is not in it");

  std::puts("vr hint text: ok");
  return 0;
}
