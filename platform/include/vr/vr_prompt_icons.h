// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the pictures of the headset's controls, for the prompts the game shows as GameCube
// buttons: a dark round button with its letter, the thumbsticks, the triggers and the grips
// (tools/quest_icons.py draws them). Each is a file of textures/bindings, here by its name there.
//
// Controls go by the numbers of vr_controller_layout.h, and `labels` is ControlNames' button names.
// No game or OpenXR types here: tests/port_vr_prompt_icons.cpp checks it.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace PortVr::PromptIcons {

// The sticks as a whole, past the numbers of the layout, whose own (5 and 21) are their clicks.
inline constexpr int kLeftStick = 40;
inline constexpr int kRightStick = 41;

// The picture of a control, or nothing: a trackpad has none, nor have buttons that share a letter
// with the other hand's (the Index's A and B) or carry none (the wands').
inline std::string IconOf(int binding, int labels) {
    const bool sense = labels == 3; // PSVR2: the PlayStation set
    if (binding == kLeftStick || binding == kRightStick) {
        return std::string(sense ? "playstation" : "quest") + (binding == kRightStick ? "_stick_r" : "_stick_l");
    }
    if (binding == 33 || binding == 34) return labels == 4 ? (binding == 33 ? "quest_x" : "quest_y") : "";
    if (binding < 1 || binding > 32) return {};
    const bool right = binding > 16;
    const int part = (binding - 1) % 16 + 1;
    const auto handed = [&](const char* left_icon, const char* right_icon) {
        return std::string(right ? right_icon : left_icon);
    };
    switch (part) {
    case 1:
        if (sense) return handed("playstation_west", "playstation_south");
        if (labels == 0) return handed("quest_x", "quest_a");
        if (labels == 4) return handed("steamdeck_dpad_down", "quest_a");
        return labels == 1 ? handed("", "quest_a") : "";
    case 2:
        if (sense) return handed("playstation_north", "playstation_east");
        if (labels == 0) return handed("quest_y", "quest_b");
        if (labels == 4) return handed("steamdeck_dpad_up", "quest_b");
        return labels == 1 ? handed("", "quest_b") : "";
    case 3: return sense ? handed("playstation_lt", "playstation_rt") : handed("quest_trigger_l", "quest_trigger_r");
    case 4:
        return sense ? handed("playstation_leftshoulder", "playstation_rightshoulder")
                     : handed("quest_grip_l", "quest_grip_r");
    case 5:
        return sense ? handed("playstation_leftstick", "playstation_rightstick")
                     : handed("quest_stick_l_press", "quest_stick_r_press");
    case 6: return sense ? handed("playstation_back", "playstation_start") : "quest_menu";
    case 8: case 9: case 10: case 11: {
        constexpr std::array<const char*, 4> kWays{"_up", "_down", "_left", "_right"};
        return IconOf(right ? kRightStick : kLeftStick, labels) + kWays[static_cast<size_t>(part - 8)];
    }
    case 12: return labels == 4 ? "steamdeck_dpad_up" : "";
    case 13: return labels == 4 ? "steamdeck_dpad_down" : "";
    case 14: return labels == 4 ? "steamdeck_dpad_left" : "";
    case 15: return labels == 4 ? "steamdeck_dpad_right" : "";
    case 16: return labels == 4 ? handed("steamdeck_leftshoulder", "steamdeck_rightshoulder") : "";
    default: return {};
    }
}

// A button that shows its own name, so that its picture says as much as the word.
inline bool ShowsItsName(int binding, int labels) {
    const int part = binding >= 1 && binding <= 32 ? (binding - 1) % 16 + 1 : 0;
    const bool face = part == 1 || part == 2 || binding == 33 || binding == 34;
    return face && (labels == 0 || labels == 3 || (labels == 4 && binding > 16)) && !IconOf(binding, labels).empty();
}

// A picture of a control in a message's text, as a texture id of its own (no disc has them):
// CTextParser makes a clear texture for it, which PortPrompts puts the picture on.
inline constexpr uint32_t kTextBase = 0xDEAE0000;
inline bool IsTextId(uint32_t id) noexcept { return (id & 0xFFFFF000u) == kTextBase; }
inline uint32_t TextId(int binding, int labels) noexcept {
    return kTextBase | static_cast<uint32_t>(labels & 15) << 8 | static_cast<uint32_t>(binding & 255);
}
inline std::string IconOfText(uint32_t id) {
    return IsTextId(id) ? IconOf(static_cast<int>(id & 255), static_cast<int>(id >> 8 & 15)) : std::string();
}

// Its tag, cropped as the game crops its own round buttons.
inline std::wstring TextTag(int binding, int labels) {
    std::wstring tag = L"&image=SI,0.70,0.68,";
    const uint32_t id = TextId(binding, labels);
    for (int shift = 28; shift >= 0; shift -= 4) tag += L"0123456789ABCDEF"[id >> shift & 15];
    return tag + L";";
}

} // namespace PortVr::PromptIcons
