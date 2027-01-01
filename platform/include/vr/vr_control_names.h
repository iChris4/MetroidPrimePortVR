// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the VR controllers' controls in words, for the game's own messages: they show the
// GameCube pad's buttons, which the headset's controllers do not have. vr_scan_tutorial.h and
// vr_hint_text.h write the messages.
//
// No game or OpenXR types here: tests/port_vr_scan_tutorial.cpp and tests/port_vr_hint_text.cpp
// check it.

#pragma once

#include <array>
#include <string>
#include <string_view>

#include "vr/vr_jump_control.h"
#include "vr/vr_prompt_icons.h"
#include "vr/vr_settings.h"

namespace PortVr::ControlNames {

// The button names to use, in the numbering of the custom layout's choice (custom_label_profile):
// 0 Touch, 1 Index, 2 Vive wands, 3 PSVR2, 4 Steam Frame, 5 generic OpenXR, 6 WMR / Reverb. The
// default layout reads it from the runtime's interaction profile; PSVR2 through SteamVR shows as
// Touch there.
inline int LabelFamily(std::string_view profile) noexcept {
    const auto is = [&](std::string_view name) { return profile.find(name) != std::string_view::npos; };
    if (is("valve/index_controller")) return 1;
    if (is("htc/vive_controller")) return 2;
    if (is("valve/frame_controller")) return 4;
    if (is("khr/simple_controller")) return 5;
    if (is("microsoft/motion_controller")) return 6;
    return 0;
}

// The wands and the WMR controllers have no A / X button.
inline bool HasPrimary(int labels) noexcept { return labels != 2 && labels != 6; }

inline std::wstring Side(bool right) { return right ? L"right" : L"left"; }

inline std::wstring StickName(bool right, int labels) {
    return L"the " + Side(right) + (labels == 2 ? L" trackpad" : L" stick");
}

// A control's place on its hand, by the numbers of vr_controller_layout.h (1 to 16 the left hand's,
// 17 to 32 the right's); 0 for none and for the Steam Frame's extra buttons.
inline int PartOf(int binding) noexcept { return binding >= 1 && binding <= 32 ? (binding - 1) % 16 + 1 : 0; }

// A stick pushed one way: "push", not "press".
inline bool IsStickPush(int binding) noexcept { return PartOf(binding) >= 8 && PartOf(binding) <= 11; }

// A stick pressed down: "click".
inline bool IsStickClick(int binding) noexcept { return PartOf(binding) == 5; }

inline std::wstring ControlName(int binding, int labels) {
    if (binding == 33 || binding == 34) return binding == 33 ? L"the right X button" : L"the right Y button";
    if (binding == 35 || binding == 36) return binding == 35 ? L"left button 3" : L"left button 4";
    if (binding < 1 || binding > 32) return {};
    const bool right = binding > 16;
    const int part = PartOf(binding);
    const std::wstring side = L"the " + Side(right) + L" ";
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
    const std::wstring stick = StickName(right, labels);
    switch (part) {
    case 3: return side + L"trigger";
    case 4: return side + L"grip";
    case 5: return stick;
    case 6: return side + L"menu button";
    case 7: return side + L"touchpad";
    case 8: return stick + L" up";
    case 9: return stick + L" down";
    case 10: return stick + L" left";
    case 11: return stick + L" right";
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
    const int part = PartOf(binding);
    return binding != 0 && (labels == 4 || part < 12 || part > 15);
}

// The GameCube D-pad's and C-stick's four ways, which the visors and the beams keep in VR.
enum class Toward { Up, Right, Down, Left };

inline std::wstring Name(Toward toward) {
    constexpr std::array<const wchar_t*, 4> kNames{L"up", L"right", L"down", L"left"};
    return kNames[static_cast<size_t>(toward)];
}

// The controls the messages speak of, by the numbers of vr_controller_layout.h; 0 has none.
struct Controls {
    int labels = 0;
    // On foot.
    int lock = 0; // and scan, and grapple
    int shoot = 0;
    int missile = 0;
    int morph = 0;
    int jump = 0;
    int jump_too = 0; // a second control that jumps as well
    int beam = 0;     // held while the cannon points at a beam
    int map = 0;
    int pause = 0;
    bool move_right = false; // the stick that walks is the right one
    bool flick = false;      // the off hand's flick dashes in a lock-on
    bool off_right = false;  // the hand without the cannon is the right one
    // The visors.
    bool at_head = false;               // the visor gesture works at the head
    bool selector_right = false;
    bool gesture_right = false;         // with the right hand
    int gesture_hold = 0;               // a custom layout's control to hold for it instead
    std::array<int, 4> visors{};        // a custom layout's controls for the visors, by Toward
    int panel = 0;                      // the quick panel; its icons are touched with the off hand
    // Morph Ball.
    int bomb = 0;
    int unmorph = 0;
    int boost = 0;
    int power_bomb = 0;
    int spider = 0;
    // The menus, the map and the pause screen.
    int confirm = 0;
    int back = 0;  // the map's way out too
    int mark = 0;  // the GameCube pad's X there
    int start = 0;
    bool title = false;    // in the title menu, where the right stick's click is the GameCube pad's Z
    bool exit = false;     // its Exit Game is on screen, where the way back is that Z, held
    bool pictures = false; // a button that has its name on it is shown, not named
};

// platform/vr/vr_pad.cpp's two layouts. `family` is LabelFamily of the cannon hand's controller.
inline Controls ControlsFor(const PortVrSettings& s, int family = 0) noexcept {
    Controls c;
    const int weapon = s.use_right_hand ? 16 : 0;
    const int off = 16 - weapon;
    c.off_right = !s.use_right_hand;
    c.flick = s.dodge_flick;
    if (!s.custom_layout_enabled) {
        c.labels = family;
        c.lock = off + 3;
        c.shoot = weapon + 3;
        c.missile = !s.grip_inputs_enabled ? 0 : weapon + (family == 1 && s.grip_inputs_use_trackpad ? 7 : 4);
        c.morph = off + 1;
        const int stick_up = s.directional_movement_use_right_stick ? 8 : 24; // the stick that looks
        const bool button = JumpControl::UsesButton(s.jump_control) && HasPrimary(family);
        const bool stick = JumpControl::UsesStick(s.jump_control);
        c.jump = button ? weapon + 1 : stick_up;
        c.jump_too = button && stick ? stick_up : 0;
        c.beam = weapon + 2;
        c.pause = off + 2;
        c.move_right = s.directional_movement_use_right_stick;
        c.at_head = s.xr_dpad_enabled;
        c.selector_right = c.gesture_right = c.off_right;
        (StickClickOpensMap(s) ? c.map : c.panel) = 21; // the right stick's click
        c.bomb = weapon + 1;
        c.unmorph = off + 1;
        c.boost = 18;
        c.power_bomb = c.missile;
        c.spider = weapon + 3;
        c.confirm = 17; // the menus' four are the same whatever the hand
        c.back = 18;
        c.mark = 1;
        c.start = 2;
        return c;
    }
    c.labels = s.custom_label_profile;
    c.lock = s.custom_lock;
    c.shoot = s.custom_shoot;
    c.missile = s.custom_missile;
    c.morph = s.custom_morph;
    c.jump = s.custom_jump != 0 ? s.custom_jump : s.custom_jump_extra;
    c.jump_too = s.custom_jump != 0 ? s.custom_jump_extra : 0;
    c.beam = s.custom_beam;
    c.map = s.custom_map;
    c.pause = s.custom_pause;
    c.move_right = s.custom_move_hand == 1;
    c.at_head = s.xr_dpad_enabled && s.custom_visor_mode == 0;
    c.selector_right = s.custom_visor_hand == 1;
    c.gesture_right = s.custom_gesture_hand ? s.custom_gesture_hand == 2 : c.selector_right;
    c.gesture_hold = s.custom_visor_mode == 1 ? s.custom_visor_hold : 0;
    c.visors = {s.custom_visor_up, s.custom_visor_right, s.custom_visor_down, s.custom_visor_left};
    c.panel = s.custom_height;
    c.bomb = s.custom_bomb;
    c.unmorph = s.custom_unmorph;
    c.boost = s.custom_boost;
    c.power_bomb = s.custom_power_bomb;
    c.spider = s.custom_spider;
    c.confirm = s.custom_confirm;
    c.back = s.custom_back;
    c.mark = s.custom_map_mark;
    c.start = s.custom_menu_pause;
    return c;
}

// What a message calls a control: its name, or the picture of a button that has its name on it.
// Nothing when the player does not have it.
inline std::wstring NameOf(const Controls& c, int binding) {
    if (!OnController(binding, c.labels)) return {};
    if (c.pictures && PromptIcons::ShowsItsName(binding, c.labels)) return PromptIcons::TextTag(binding, c.labels);
    return ControlName(binding, c.labels);
}

// The picture that goes with a control's name; empty when there is none, or when NameOf is the
// picture already. A stick pushed one way stays in words.
inline std::wstring PictureBeside(const Controls& c, int binding) {
    if (!c.pictures || IsStickPush(binding) || !OnController(binding, c.labels) ||
        PromptIcons::ShowsItsName(binding, c.labels) || PromptIcons::IconOf(binding, c.labels).empty()) {
        return {};
    }
    return PromptIcons::TextTag(binding, c.labels);
}

// A control's name with its picture after it: "the right trigger (R)".
inline std::wstring NameAndPicture(const Controls& c, int binding) {
    const std::wstring picture = PictureBeside(c, binding);
    return picture.empty() ? NameOf(c, binding) : NameOf(c, binding) + L" " + picture;
}

// How to put a visor up, as an instruction: "press the left grip". `icon` is what to touch on the
// quick panel. Empty when no control does it.
inline std::wstring PickVisor(const Controls& c, Toward toward, std::wstring_view icon) {
    const std::wstring stick = L"push " + StickName(c.selector_right, c.labels) + L" " + Name(toward);
    if (const std::wstring direct = NameAndPicture(c, c.visors[static_cast<size_t>(toward)]); !direct.empty()) {
        return L"press " + direct;
    }
    if (c.gesture_hold != 0) return L"hold " + NameAndPicture(c, c.gesture_hold) + L" and " + stick;
    if (c.at_head && c.gesture_right != c.selector_right)
        return std::wstring(L"raise the ") + (c.gesture_right ? L"right" : L"left") + L" controller beside your head and " + stick;
    if (c.at_head) return stick + L" beside your head";
    if (c.panel != 0) {
        return L"click " + ControlName(c.panel, c.labels) + L" and touch " + std::wstring(icon) + L" with your " +
               Side(c.off_right) + L" hand";
    }
    return {};
}

inline std::wstring Sentence(std::wstring text) {
    if (!text.empty() && text[0] >= L'a' && text[0] <= L'z') text[0] = static_cast<wchar_t>(text[0] - L'a' + L'A');
    return text;
}

} // namespace PortVr::ControlNames
