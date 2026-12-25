// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the scan tutorial in the VR controls' words
// (platform/include/vr/vr_scan_tutorial.h).

#include "vr/vr_scan_tutorial.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace PortVr::ScanTutorial;
using PortVr::PortVrSettings;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr scan tutorial regression failed: %s\n", what);
    std::abort();
  }
}

void Says(Message message, const PortVrSettings& settings, const Now& now, const wchar_t* words, const char* what) {
  const std::wstring text = Text(message, ControlsFor(settings), now);
  if (text != words) {
    std::fprintf(stderr, "vr scan tutorial regression failed: %s: \"%ls\"\n", what, text.c_str());
    std::abort();
  }
}

} // namespace

int main() {
  // Which messages.
  for (const uint32_t id : {0x6BA6A287u, 0x75577B26u, 0x74F5DDD1u, 0xCB65253Du, 0x3E1F6F37u}) {
    Check(MessageFor(id) != Message::None, "the five messages that name a button in Prime 1");
  }
  Check(MessageFor(0xE6615475) == Message::PickScanVisor && MessageFor(0x3038B768) == Message::HoldToScan &&
            MessageFor(0xFB6464CD) == Message::ReturnToCombat,
        "and the three in Echoes");
  Check(MessageFor(0x3F4EDB33u) == Message::None && MessageFor(0) == Message::None, "the others stay the game's");

  // English only, whatever stands for the button.
  Check(InEnglish(Message::PickScanVisor, L"&just=center;Press &image=1; to switch to the Scan Visor."), "English");
  Check(!InEnglish(Message::PickScanVisor, L"Appuyez sur &image=1; pour activer le viseur Scan."), "not English");
  Check(!InEnglish(Message::HoldToScan, L"") && !InEnglish(Message::None, L"to scan a target"), "nothing to replace");

  const Now combat{true, false, true};
  const Now scan{false, false, true};
  const Now held{false, true, true};
  const Now kept{false, false, false}; // the cannon stays out in the Scan Visor

  // The near-head gesture: the quick scan.
  PortVrSettings s;
  s.use_right_hand = true;
  s.xr_dpad_enabled = true;
  Says(Message::PickScanVisor, s, combat, L"Raise the left controller beside your head and hold its trigger to scan.",
       "the quick scan");
  Says(Message::HoldToScan, s, held, L"Keep holding the left trigger to scan a target.", "while it is held");
  Says(Message::HoldToScan, s, scan, L"Hold the left trigger to scan a target.", "the Scan Visor from its stick");
  Says(Message::ReturnToCombat, s, held, L"Let go of the left trigger to return to the Combat Visor.", "letting go");
  Says(Message::ReturnToCombat, s, scan, L"Press the right trigger to return to the Combat Visor.", "a shot");
  Says(Message::ReturnToCombat, s, kept,
       L"Push the left stick up beside your head for the Combat Visor.",
       "a shot that stays in the Scan Visor");
  Says(Message::ActivateObjects, s, combat,
       L"Scan certain objects to activate them: hold the left trigger at your head.",
       "certain objects");
  Says(Message::GatherData, s, combat,
       L"Scan to gather data in this area: hold the left trigger at your head.",
       "this area");
  Check(Pointless(Message::ReturnToCombat, combat), "already back in the Combat Visor");
  Check(!Pointless(Message::ReturnToCombat, held) && !Pointless(Message::PickScanVisor, combat), "still to say");
  Now scanned = combat;
  scanned.scanned = true;
  Check(Pointless(Message::PickScanVisor, scanned) && !Pointless(Message::GatherData, scanned), "just scanned");

  // The cannon in the left hand: every hand the other way.
  s.use_right_hand = false;
  Says(Message::PickScanVisor, s, combat, L"Raise the right controller beside your head and hold its trigger to scan.",
       "left-handed quick scan");
  Says(Message::ReturnToCombat, s, scan, L"Press the left trigger to return to the Combat Visor.", "left-handed shot");

  // Without the gesture: the quick panel, always on the right stick, touched with the free hand.
  s.xr_dpad_enabled = false;
  Says(Message::PickScanVisor, s, combat,
       L"Click the right stick and touch the Scan Visor icon with your right hand.",
       "left-handed quick panel");
  s.use_right_hand = true;
  Says(Message::PickScanVisor, s, combat,
       L"Click the right stick and touch the Scan Visor icon with your left hand.",
       "the quick panel");
  Says(Message::ReturnToCombat, s, kept,
       L"Click the right stick and touch the Combat Visor icon with your left hand.",
       "and back with it");
  Says(Message::ActivateObjects, s, combat,
       L"Use the Scan Visor (click the right stick) to activate certain objects.", "a reminder of the panel");
  Says(Message::GatherData, s, combat,
       L"Use the Scan Visor (click the right stick) to gather data in this area.", "and in another room");

  // A custom layout: its own controls. Its D-pad bindings are there from the start, and only the
  // Steam Frame has them.
  s.custom_layout_enabled = true;
  s.custom_label_profile = 0;
  s.xr_dpad_enabled = true;
  s.custom_visor_mode = 0;
  s.custom_visor_hand = 0;
  s.custom_lock = 4;
  s.custom_shoot = 20;
  Says(Message::PickScanVisor, s, combat, L"Raise the left controller beside your head and hold the left grip to scan.",
       "the custom lock");
  Says(Message::ReturnToCombat, s, scan, L"Press the right grip to return to the Combat Visor.", "the custom shot");
  s.xr_dpad_enabled = false;
  s.custom_visor_left = 14;
  s.custom_height = 5;
  Says(Message::PickScanVisor, s, combat,
       L"Click the left stick and touch the Scan Visor icon with your left hand.",
       "no D-pad on a Touch controller");
  s.custom_label_profile = 4;
  Says(Message::PickScanVisor, s, combat, L"Press left on the left D-pad for the Scan Visor.", "but on a Frame");
  s.custom_label_profile = 0;
  s.custom_visor_left = 2;
  Says(Message::PickScanVisor, s, combat, L"Press Y for the Scan Visor.", "a button of its own");
  s.custom_visor_left = 0;
  s.custom_visor_mode = 1;
  s.custom_visor_hold = 4;
  Says(Message::PickScanVisor, s, combat,
       L"Hold the left grip and push the left stick left for the Scan Visor.", "the hold selector");
  s.custom_visor_mode = 2;
  s.custom_visor_hold = 0;
  s.custom_height = 0;
  Check(Text(Message::PickScanVisor, ControlsFor(s), combat).empty(), "no control, no words");
  // With the prompt icons there, the control's picture follows its name.
  PortVrSettings p;
  p.use_right_hand = true;
  p.xr_dpad_enabled = true;
  Controls shown = ControlsFor(p);
  shown.pictures = true;
  const std::wstring left = L"&image=SI,0.70,0.68,DEAE0003;";
  const std::wstring right = L"&image=SI,0.70,0.68,DEAE0013;";
  Check(Text(Message::PickScanVisor, shown, combat) ==
            L"Raise the left controller beside your head and hold its trigger " + left + L" to scan.",
        "the trigger's picture");
  Check(Text(Message::HoldToScan, shown, scan) == L"Hold the left trigger " + left + L" to scan a target.",
        "and beside its full name");
  Check(Text(Message::ReturnToCombat, shown, scan) ==
            L"Press the right trigger " + right + L" to return to the Combat Visor.",
        "the shot's");
  shown.lock = 1;
  Check(Text(Message::HoldToScan, shown, scan) == L"Hold &image=SI,0.70,0.68,DEAE0001; to scan a target.",
        "a button that shows its name needs no word");
  shown.labels = 2;
  shown.lock = 3;
  shown.shoot = 7;
  Check(Text(Message::ReturnToCombat, shown, scan) == L"Press the left touchpad to return to the Combat Visor.",
        "no picture, just the name");

  s.custom_lock = 0;
  Check(Text(Message::HoldToScan, ControlsFor(s), scan).empty(), "no lock, no words");
  return 0;
}
