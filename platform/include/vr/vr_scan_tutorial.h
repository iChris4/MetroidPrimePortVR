// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the frigate's scan tutorial in the VR controls' words. The game's own messages show
// the GameCube pad's D-pad, L and A, which the headset's controllers do not have: a player there
// scans with the off hand's trigger at the head (vr_quick_scan.h), or picks the Scan Visor on the
// quick panel (vr_wrist_visor.h) or with a custom layout's own controls.
//
// Which message it is comes from its string table's id. The wording here is the port's; the game
// keeps its own text where this has none, and in every language but English.
//
// No game or OpenXR types here: tests/port_vr_scan_tutorial.cpp checks it.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "vr/vr_settings.h"

namespace PortVr::ScanTutorial {

enum class Message {
    None,
    PickScanVisor,   // how to switch to the Scan Visor
    HoldToScan,      // how to scan a target with it
    ActivateObjects, // that it works some objects
    GatherData,      // that it tells about a room
    ReturnToCombat,  // how to get back to the Combat Visor
};

inline Message MessageFor(uint32_t string_table) noexcept {
    switch (string_table) {
    case 0x6BA6A287: return Message::PickScanVisor;
    case 0x75577B26: return Message::HoldToScan;
    case 0x74F5DDD1: return Message::ActivateObjects;
    case 0xCB65253D: return Message::GatherData;
    case 0x3E1F6F37: return Message::ReturnToCombat;
    default: return Message::None;
    }
}

// The message in English, told by its last words: a disc or a text mod in another language keeps
// what it says.
inline bool InEnglish(Message message, std::wstring_view text) noexcept {
    const auto has = [&](std::wstring_view words) { return text.find(words) != std::wstring_view::npos; };
    switch (message) {
    case Message::PickScanVisor: return has(L"to switch to the Scan Visor");
    case Message::HoldToScan: return has(L"to scan a target");
    case Message::ActivateObjects: return has(L"Use the Scan Visor") && has(L"to activate");
    case Message::GatherData: return has(L"Use the Scan Visor") && has(L"to gather data");
    case Message::ReturnToCombat: return has(L"to return to the Combat Visor");
    case Message::None: break;
    }
    return false;
}

// What the game is doing when the message comes up.
struct Now {
    bool combat = false;       // the Combat Visor is up, or on its way
    bool quick_scan = false;   // the off hand's trigger holds the Scan Visor (vr_quick_scan.h)
    bool shot_leaves = true;   // a shot puts the Combat Visor back (off with the Scan Visor's
                               // cannon kept out, PortDebug::ScanShoot)
    bool scanned = false;      // a scan's text was up in the last kScannedSeconds
};

// The tutorial asks for the Scan Visor again half a second after the Combat Visor is back, unless
// the pillar's scan has moved it on, which takes it two seconds. With the quick scan the Combat
// Visor is back the moment the scan is read, so it would ask right after a scan that worked.
inline constexpr double kScannedSeconds = 1.5;

// A control of a custom layout (vr_controller_layout.h numbers them), as the message names it.
// `labels` is the layout's choice of button names, custom_label_profile.
inline std::wstring ControlName(int binding, int labels) {
    if (binding == 33 || binding == 34) return binding == 33 ? L"the right X button" : L"the right Y button";
    if (binding == 35 || binding == 36) return binding == 35 ? L"left button 3" : L"left button 4";
    if (binding < 1 || binding > 32) return {};
    const bool right = binding > 16;
    const int part = (binding - 1) % 16 + 1;
    const std::wstring side = right ? L"the right " : L"the left ";
    if (part <= 2) {
        const bool primary = part == 1;
        switch (labels) {
        case 0: return primary ? (right ? L"A" : L"X") : (right ? L"B" : L"Y");
        case 1: return side + (primary ? L"A button" : L"B button");
        case 3: return primary ? (right ? L"Cross" : L"Square") : (right ? L"Circle" : L"Triangle");
        case 4:
            if (right) return primary ? L"A" : L"B";
            return primary ? L"down on the left D-pad" : L"up on the left D-pad";
        default: return side + (primary ? L"lower button" : L"upper button");
        }
    }
    const std::wstring stick = labels == 2 ? L"trackpad" : L"stick";
    switch (part) {
    case 3: return side + L"trigger";
    case 4: return side + L"grip";
    case 5: return side + stick;
    case 6: return side + L"menu button";
    case 7: return side + L"touchpad";
    case 8: return side + stick + L" up";
    case 9: return side + stick + L" down";
    case 10: return side + stick + L" left";
    case 11: return side + stick + L" right";
    case 12: return L"up on " + side + L"D-pad";
    case 13: return L"down on " + side + L"D-pad";
    case 14: return L"left on " + side + L"D-pad";
    case 15: return L"right on " + side + L"D-pad";
    default: return side + L"shoulder button";
    }
}

// Whether the player has that control. The custom layout starts with the visors on a D-pad, which
// only the Steam Frame's controllers have.
inline bool OnController(int binding, int labels) noexcept {
    const int part = binding >= 1 && binding <= 32 ? (binding - 1) % 16 + 1 : 0;
    return binding != 0 && (labels == 4 || part < 12 || part > 15);
}

// The controls that matter here, by the numbers of vr_controller_layout.h; 0 has none.
struct Controls {
    bool at_head = false;  // the visor gesture works at the head
    bool gesture_right = false; // with the right hand
    int gesture_hold = 0;  // a custom layout's control to hold for it instead
    int scan = 0;          // a custom layout's control for the Scan Visor itself
    int combat = 0;        // and for the Combat Visor
    int panel = 0;         // the quick panel
    bool panel_right = false; // its icons are touched with the right hand
    int lock = 0;
    int shoot = 0;
    int labels = 5;
};

inline Controls ControlsFor(const PortVrSettings& s) noexcept {
    Controls c;
    const int weapon = s.use_right_hand ? 16 : 0;
    const int off = 16 - weapon;
    c.panel_right = !s.use_right_hand;
    if (!s.custom_layout_enabled) {
        c.at_head = s.xr_dpad_enabled;
        c.gesture_right = !s.use_right_hand;
        c.panel = 21;
        c.lock = off + 3;
        c.shoot = weapon + 3;
        return c;
    }
    c.at_head = s.xr_dpad_enabled && s.custom_visor_mode == 0;
    c.gesture_right = s.custom_visor_hand == 1;
    c.gesture_hold = s.custom_visor_mode == 1 ? s.custom_visor_hold : 0;
    c.scan = s.custom_visor_left;
    c.combat = s.custom_visor_up;
    c.panel = s.custom_height;
    c.lock = s.custom_lock;
    c.shoot = s.custom_shoot;
    c.labels = s.custom_label_profile;
    return c;
}

// The scan starts with the trigger alone, at the head (vr_quick_scan.h).
inline bool QuickScan(const Controls& c) noexcept { return c.at_head && c.lock != 0; }

inline std::wstring Side(bool right) { return right ? L"right" : L"left"; }

// How to put a visor up without the quick scan, as an instruction: "press the left grip". Empty
// when no control does.
inline std::wstring PickVisor(const Controls& c, bool scan) {
    const std::wstring stick = L"push the " + Side(c.gesture_right) + L" stick " + (scan ? L"left" : L"up");
    if (const int direct = scan ? c.scan : c.combat; OnController(direct, c.labels)) {
        return L"press " + ControlName(direct, c.labels);
    }
    if (c.gesture_hold != 0) return L"hold " + ControlName(c.gesture_hold, c.labels) + L" and " + stick;
    if (c.at_head) return stick + L" beside your head";
    if (c.panel != 0) {
        return L"click " + ControlName(c.panel, c.labels) + L" and touch the " + (scan ? L"Scan" : L"Combat") +
               L" Visor icon with your " + Side(c.panel_right) + L" hand";
    }
    return {};
}

// The quick panel's instruction names the visor itself.
inline bool NamesVisor(const Controls& c, bool scan) noexcept {
    return !OnController(scan ? c.scan : c.combat, c.labels) && c.gesture_hold == 0 && !c.at_head;
}

// The same for the Scan Visor in the few words a reminder has room for.
inline std::wstring PickScanBriefly(const Controls& c) {
    if (OnController(c.scan, c.labels) || c.gesture_hold != 0 || c.at_head) return PickVisor(c, true);
    return c.panel != 0 ? L"click " + ControlName(c.panel, c.labels) : std::wstring();
}

inline std::wstring Sentence(std::wstring text) {
    if (!text.empty() && text[0] >= L'a' && text[0] <= L'z') text[0] = static_cast<wchar_t>(text[0] - L'a' + L'A');
    return text;
}

// Told to return to the Combat Visor with it already up, as letting go of the quick scan leaves it,
// or how to scan right after a scan.
inline bool Pointless(Message message, const Now& now) noexcept {
    return (message == Message::ReturnToCombat && now.combat) || (message == Message::PickScanVisor && now.scanned);
}

// The message in these controls' words, without the game's layout tags; empty where there are no
// words for it, and the game's own text stays. The HUD has room for three lines of some 25 letters;
// a fourth reaches into the energy bar.
inline std::wstring Text(Message message, const Controls& c, const Now& now) {
    const bool quick = QuickScan(c);
    const std::wstring lock = ControlName(c.lock, c.labels);
    // The gesture hand's trigger is the one that locks: "its trigger" in the same breath.
    const bool same_hand = c.lock == (c.gesture_right ? 19 : 3);
    switch (message) {
    case Message::PickScanVisor: {
        if (quick) {
            return L"Raise the " + Side(c.gesture_right) + L" controller beside your head and hold " +
                   (same_hand ? L"its trigger" : lock) + L" to scan.";
        }
        const std::wstring pick = PickVisor(c, true);
        return pick.empty() ? pick : Sentence(pick) + (NamesVisor(c, true) ? L"." : L" for the Scan Visor.");
    }
    case Message::HoldToScan:
        if (lock.empty()) return {};
        return (now.quick_scan ? L"Keep holding " : L"Hold ") + lock + L" to scan a target.";
    case Message::ActivateObjects:
    case Message::GatherData: {
        const bool objects = message == Message::ActivateObjects;
        if (quick) {
            return (objects ? L"Scan certain objects to activate them: hold " : L"Scan to gather data in this area: hold ") +
                   lock + L" beside your head.";
        }
        const std::wstring pick = PickScanBriefly(c);
        if (pick.empty()) return {};
        return L"Use the Scan Visor (" + pick + L") to " +
               (objects ? L"activate certain objects." : L"gather data in this area.");
    }
    case Message::ReturnToCombat: {
        const std::wstring back = L" to return to the Combat Visor.";
        if (now.quick_scan) return L"Let go of " + lock + back;
        if (now.shot_leaves && c.shoot != 0) return L"Press " + ControlName(c.shoot, c.labels) + back;
        const std::wstring pick = PickVisor(c, false);
        return pick.empty() ? pick : Sentence(pick) + (NamesVisor(c, false) ? L"." : L" for the Combat Visor.");
    }
    case Message::None: break;
    }
    return {};
}

} // namespace PortVr::ScanTutorial
