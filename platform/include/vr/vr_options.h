// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: what the pause menu's VR Options screen offers (src/MetroidPrime/CPortVrOptionsScreen).
// It is the VR menu's everyday settings (vr/vr_menu.h) with a name and a sentence each, in the
// game's own menu: five pages as the Options screen has, each ending in Restore Defaults. The fine
// calibrations, in millimetres and degrees, stay in the VR menu.
//
// The VR menu decides the numbers: each option names its row there, whose text, steps and limits
// are the ones used here, so the two always say the same.
//
// Every option is a position from 0 to Last(): a switch has two, a choice one per name, a number one
// per step of its row.
//
// No game types here: tests/port_vr_options.cpp checks every option against the VR menu.

#pragma once

#include "vr/vr_menu.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace PortVr::VrOptions {

enum class Kind : uint8_t { Choice, Number, Action };
enum class Do : uint8_t { Nothing, CalibrateHeight, Recenter };
enum class Shown : uint8_t { Always, Quest, Pc };

struct Option {
    const char* title; // two lines of about eleven letters in the list
    const char* help;  // "{A}" is the A button
    const char* row; // the VR menu's row, or how it starts
    Kind kind = Kind::Number;
    std::array<const char*, 5> names{};                              // a choice's, by position
    int (*get)(const PortVrSettings&) = nullptr;                     // a choice's position
    void (*set)(PortVrSettings&, int) = nullptr;                     // the same, put in place
    void (*reset)(PortVrSettings&, const PortVrSettings&) = nullptr; // from the defaults
    const char* unit = "";                                           // after a number
    bool settles = false; // the headset restarts something for it: applied once the player stops
    Shown shown = Shown::Always;
    Do action = Do::Nothing;
};

#define VR_OPTION_SWITCH(title, help, row, field)                                                                 \
    Option {                                                                                                      \
        title, help, row, Kind::Choice, {"Off", "On"},                                                            \
            [](const PortVrSettings& v) { return v.field ? 1 : 0; },                                              \
            [](PortVrSettings& v, int at) { v.field = at != 0; },                                                 \
            [](PortVrSettings& v, const PortVrSettings& d) { v.field = d.field; }                                 \
    }
#define VR_OPTION_ENUM(title, help, row, field, type, ...)                                                        \
    Option {                                                                                                      \
        title, help, row, Kind::Choice, {__VA_ARGS__},                                                            \
            [](const PortVrSettings& v) { return static_cast<int>(v.field); },                                    \
            [](PortVrSettings& v, int at) { v.field = static_cast<type>(at); },                                   \
            [](PortVrSettings& v, const PortVrSettings& d) { v.field = d.field; }                                 \
    }
#define VR_OPTION_NUMBER(title, help, row, field, ...)                                                            \
    Option {                                                                                                      \
        title, help, row, Kind::Number, {}, nullptr, nullptr,                                                     \
            [](PortVrSettings& v, const PortVrSettings& d) { v.field = d.field; } __VA_OPT__(, ) __VA_ARGS__      \
    }

inline constexpr Option kMovement[] = {
    Option{"Walking Direction", "Forward on the stick goes where the controller points, or where you look.",
           "MOVEMENT DIRECTION", Kind::Choice, {"Hand", "Head"},
           [](const PortVrSettings& v) { return v.directional_movement_use_hmd_direction ? 1 : 0; },
           [](PortVrSettings& v, int at) { v.directional_movement_use_hmd_direction = at != 0; },
           [](PortVrSettings& v, const PortVrSettings& d) {
               v.directional_movement_use_hmd_direction = d.directional_movement_use_hmd_direction;
           }},
    VR_OPTION_NUMBER("Walking Speed", "How fast Samus walks.", "MOVEMENT SPEED", directional_movement_speed),
    VR_OPTION_SWITCH("Snap Turn", "The right stick turns you in steps instead of smoothly.", "SNAP TURN",
                     snap_turn_enabled),
    VR_OPTION_NUMBER("Snap Turn Angle", "How far one step of Snap Turn goes.", "SNAP TURN ANGLE", snap_turn_degrees,
                     " degrees"),
    VR_OPTION_NUMBER("Turning Speed", "How fast you turn without Snap Turn.", "LOOK YAW SENSITIVITY",
                     look_yaw_sensitivity),
    VR_OPTION_SWITCH("Room Scale", "Your own steps in the room move Samus too.", "ROOM SCALE", room_scale),
    VR_OPTION_ENUM("Jump", "The right stick pushed up, the A button, or both.", "JUMP", jump_control,
                   JumpControl::Mode, "Stick", "A", "Both"),
    VR_OPTION_ENUM("Morph Ball Jump", "A flick of the cannon's controller, the jump on foot, or both.",
                   "MORPH BALL JUMP", ball_jump, BallJump::Mode, "None", "Flick", "Button", "Both"),
    VR_OPTION_SWITCH("Dodge Flick", "Locked on, a flick of the free hand dodges to the side the stick is pushed.",
                     "LOCK-ON DODGE FLICK", dodge_flick),
    VR_OPTION_NUMBER("Stick Deadzone", "How far the stick has to go before Samus walks.", "MOVEMENT DEADZONE",
                     directional_movement_deadzone),
};

inline constexpr Option kControls[] = {
    VR_OPTION_ENUM("Cannon Hand", "The hand that holds the arm cannon.", "RIGHT HAND", use_right_hand, bool, "Left",
                   "Right"),
    VR_OPTION_SWITCH("Visor Gesture", "The free hand beside your head: its trigger scans, its stick picks a visor.",
                     "NEAR-HEAD VISOR GESTURE", xr_dpad_enabled),
    VR_OPTION_ENUM("Right Stick Click", "Opens the map, or the quick panel. The map needs the Visor Gesture on.",
                   "RIGHT STICK CLICK", right_stick_click, StickClick::Mode, "Map", "Quick Panel"),
    VR_OPTION_NUMBER("Gesture Reach", "How near your head the free hand has to be.", "HEAD RADIUS",
                     xr_dpad_head_radius, " m"),
    VR_OPTION_SWITCH("Grip Buttons", "Squeezing the cannon's controller fires a missile.", "GRIP INPUT",
                     grip_inputs_enabled),
    VR_OPTION_SWITCH("Rumble", "The controllers shake.", "RUMBLE", rumble_enabled),
    Option{"Rumble Hands", "Split shakes the hand it happens to: the cannon, or the grapple arm.", "RUMBLE TARGET",
           Kind::Choice, {"Split", "Both", "Left", "Right"},
           [](const PortVrSettings& v) { return (static_cast<int>(v.rumble_hand) + 1) % 4; },
           [](PortVrSettings& v, int at) { v.rumble_hand = static_cast<RumbleHand>((at + 3) % 4); },
           [](PortVrSettings& v, const PortVrSettings& d) { v.rumble_hand = d.rumble_hand; }},
    VR_OPTION_NUMBER("Rumble Strength", "How hard the controllers shake.", "RUMBLE INTENSITY", rumble_intensity),
    VR_OPTION_SWITCH("VR Menu Long Press", "Hold the left stick down to open the VR menu, instead of a click.",
                     "LONGER HELD PRESS FOR VR MENU", vr_menu_hold_left_stick),
};

inline constexpr Option kAiming[] = {
    VR_OPTION_SWITCH("Cannon Targeting", "The cannon picks what you lock on to and grapple. Off, your eyes do.",
                     "CANNON TARGETING", cannon_targeting),
    VR_OPTION_SWITCH("Crosshair", "Shows where the cannon aims.", "CROSSHAIR", crosshair),
    VR_OPTION_SWITCH("Look To Scan", "Looking at an object picks it for a scan.", "LOOK TO SCAN",
                     patch_gun_ray_target),
    VR_OPTION_SWITCH("Look To Lock On", "Without Cannon Targeting, looking at an enemy picks it for the lock-on.",
                     "LOOK TO LOCK-ON", look_to_lock_on),
    VR_OPTION_SWITCH("Look To Grapple", "Without Cannon Targeting, looking at a grapple point picks it.",
                     "LOOK TO GRAPPLE", look_to_grapple),
    VR_OPTION_SWITCH("Steady Lock-On", "The view does not turn with the enemy you are locked on to.",
                     "NO CAMERA TURN ON LOCK", look_lock_no_camera_turn),
    VR_OPTION_SWITCH("Beam Wheel Light", "The beam you point at in the beam wheel lights up on the visor.",
                     "BEAM WHEEL HUD HIGHLIGHT", beam_wheel_hud_highlight),
    VR_OPTION_NUMBER("Arms Size", "The size of the arm cannon and of Samus's other arm.", "ARM / CANNON SIZE",
                     arm_cannon_scale),
    VR_OPTION_SWITCH("Other Arm", "Samus's other arm follows your free hand.", "OFF-HAND ARM", offhand_arm),
};

inline constexpr Option kVisor[] = {
    VR_OPTION_NUMBER("HUD Distance", "How far ahead of you the HUD is.", "HUD DISTANCE",
                     metroid_hud_distance),
    VR_OPTION_NUMBER("HUD Size", "The size of the HUD.", "HUD SIZE", metroid_hud_size),
    Option{"HUD Height", "Moves the HUD up or down.", "HUD VERTICAL", Kind::Number, {}, nullptr, nullptr,
           [](PortVrSettings& v, const PortVrSettings& d) {
               v.metroid_hud_offset_up = d.metroid_hud_offset_up;
               v.metroid_hud_offset_down = d.metroid_hud_offset_down;
           }},
    VR_OPTION_SWITCH("Helmet", "Shows Samus's helmet all round your view.", "VISOR HELMET", visor_helmet_enabled),
    VR_OPTION_NUMBER("Helmet Distance", "How far ahead of you the helmet is.", "HELMET DISTANCE",
                     visor_helmet_distance),
    VR_OPTION_NUMBER("Helmet Size", "The size of the helmet.", "HELMET SIZE", visor_helmet_size),
    VR_OPTION_SWITCH("Scan Zoom", "The scan window magnifies what is behind it.", "SCAN WINDOW ZOOM", scan_zoom),
    VR_OPTION_SWITCH("X-Ray Blur", "The X-Ray Visor blurs the edge of the view.", "X-RAY VISOR BLUR",
                     xray_blur_enabled),
    VR_OPTION_SWITCH("Floating HUD",
                     "Message boxes and the Morph Ball's display drift after your head. Off, they stay put.",
                     "FLOATING HUD", floating_hud),
};

inline constexpr Option kDisplay[] = {
    VR_OPTION_NUMBER("Render Scale", "The picture's sharpness: higher costs speed.", "RENDER SCALE", render_scale, "",
                     true),
    Option{"Refresh Rate", "How often the headset shows a new picture.", "REFRESH RATE", Kind::Choice,
           {"Default", "72 Hz", "80 Hz", "90 Hz", "120 Hz"},
           [](const PortVrSettings& v) { return VrMenu::RefreshRateIndex(v.display_refresh_rate); },
           [](PortVrSettings& v, int at) { v.display_refresh_rate = VrMenu::kRefreshRates[static_cast<size_t>(at)]; },
           [](PortVrSettings& v, const PortVrSettings& d) { v.display_refresh_rate = d.display_refresh_rate; }, "",
           true},
    Option{"Processor Speed", "How hard the headset may work: higher is hotter and uses more battery.",
           "PERFORMANCE LEVEL", Kind::Choice, {"Boost", "High", "Low", "Saving", "System"},
           [](const PortVrSettings& v) { return VrMenu::PerformanceLevelIndex(v.performance_level); },
           [](PortVrSettings& v, int at) { v.performance_level = VrMenu::kPerformanceLevels[static_cast<size_t>(at)]; },
           [](PortVrSettings& v, const PortVrSettings& d) { v.performance_level = d.performance_level; }, "", true,
           Shown::Quest},
    VR_OPTION_NUMBER("World Scale", "Higher makes you bigger and the world smaller.", "WORLD SCALE", world_scale),
    VR_OPTION_SWITCH("Cutscene Screen", "Cutscenes play on a big screen. Off, they play around you.",
                     "CUTSCENE CINEMA SCREEN", cinematic_screen_enabled),
    VR_OPTION_SWITCH("Ball Screen", "Play Morph Ball sections on a fixed screen for comfort.",
                     "MORPH BALL CINEMA SCREEN", morph_ball_screen_enabled),
    VR_OPTION_NUMBER("Screen Distance", "How far away that screen and this menu are.", "SCREEN DISTANCE",
                     screen_distance_meters, " m"),
    VR_OPTION_NUMBER("Screen Width", "How wide that screen and this menu are.", "SCREEN WIDTH",
                     screen_width_meters, " m"),
    Option{"Room Around Screen", "Shows your room around that screen.", "PASSTHROUGH", Kind::Choice, {"Off", "On"},
           [](const PortVrSettings& v) { return v.passthrough ? 1 : 0; },
           [](PortVrSettings& v, int at) { v.passthrough = at != 0; },
           [](PortVrSettings& v, const PortVrSettings& d) { v.passthrough = d.passthrough; }, "", false, Shown::Quest},
    VR_OPTION_SWITCH("Space Warp", "The distortion around charged shots and some enemies.", "SPACE WARP", space_warp),
    Option{"Set Height", "Stand or sit as you play, look ahead and press {A} to set your height.",
           "CALIBRATE HEIGHT NOW", Kind::Action, {}, nullptr, nullptr, nullptr, "", false, Shown::Always,
           Do::CalibrateHeight},
    Option{"Recenter", "Look to where the front should be and press {A} to put it there.", "",
           Kind::Action, {}, nullptr, nullptr, nullptr, "", false, Shown::Always, Do::Recenter},
};

#undef VR_OPTION_SWITCH
#undef VR_OPTION_ENUM
#undef VR_OPTION_NUMBER

struct Page {
    const char* title;
    std::span<const Option> options;
};
inline constexpr std::array<Page, 5> kPages = {{{"Movement", kMovement},
                                                {"Controls", kControls},
                                                {"Aiming", kAiming},
                                                {"Visor", kVisor},
                                                {"Display", kDisplay}}};
inline constexpr const char* kRestoreHelp = "Press {A} to put this page back as it came.";

// The page's options this headset has; Restore Defaults comes after them.
struct List {
    std::array<const Option*, 16> options{};
    size_t count = 0;
};
inline List Options(size_t page, bool standalone) {
    List list;
    for (const Option& option : kPages[page].options) {
        if (option.shown == Shown::Always || (option.shown == Shown::Quest) == standalone) {
            list.options[list.count++] = &option;
        }
    }
    return list;
}

// The VR menu, open on the option's row; false without one. A note may follow the row's name (" - ").
inline bool FindRow(const Option& option, const PortVrSettings& v, const VrMenu::View& view, VrMenu::State& at) {
    const std::string name = option.row;
    if (name.empty()) {
        return false;
    }
    for (const uint32_t tab :
         {VrMenu::kMovementTab, VrMenu::kControlTab, VrMenu::kCalibrationTab, VrMenu::kPortConfigTab}) {
        for (uint32_t page = 0; page < VrMenu::PageCount(tab, view); ++page) {
            VrMenu::State s;
            s.tab = tab;
            s.calibration_page = s.control_page = s.port_page = page;
            const auto rows = VrMenu::BuildRows(s, v, view);
            for (size_t i = 0; i < rows.size(); ++i) {
                if (rows[i].label == name || rows[i].label.rfind(name + " - ", 0) == 0) {
                    s.selected = static_cast<uint32_t>(i);
                    at = s;
                    return true;
                }
            }
        }
    }
    return false;
}

// Where an option stands.
struct Level {
    int at = 0;
    int last = 0;
};

inline Level LevelOf(const Option& option, const PortVrSettings& v, const VrMenu::View& view) {
    Level level;
    if (option.kind == Kind::Choice) {
        level.last = static_cast<int>(std::count_if(option.names.begin(), option.names.end(),
                                                    [](const char* name) { return name != nullptr; })) - 1;
        level.at = std::clamp(option.get(v), 0, level.last);
    } else if (option.kind == Kind::Number) {
        VrMenu::State row;
        if (!FindRow(option, v, view, row)) {
            return level;
        }
        // As many presses as its row takes each way. The last may be no more than what adding up
        // hundredths leaves over, which reads the same as the one before it.
        const auto presses = [&](int direction) {
            PortVrSettings now = v, before = v;
            for (int n = 0; n < 1000; ++n) {
                PortVrSettings next = now;
                VrMenu::Adjust(row, next, view, direction);
                if (next == now) {
                    const auto text = [&](const PortVrSettings& at) {
                        return VrMenu::BuildRows(row, at, view)[row.selected].value;
                    };
                    return n > 0 && text(now) == text(before) ? n - 1 : n;
                }
                before = now;
                now = next;
            }
            return 0;
        };
        level.at = presses(-1);
        level.last = level.at + presses(1);
    }
    return level;
}

// Moves the option by so many positions, no further than its ends.
inline void Move(const Option& option, PortVrSettings& v, const VrMenu::View& view, int steps) {
    if (option.kind == Kind::Choice) {
        const Level level = LevelOf(option, v, view);
        option.set(v, std::clamp(level.at + steps, 0, level.last));
        return;
    }
    VrMenu::State row;
    if (option.kind != Kind::Number || !FindRow(option, v, view, row)) {
        return;
    }
    for (int n = std::abs(steps); n > 0; --n) {
        VrMenu::Adjust(row, v, view, steps < 0 ? -1 : 1);
    }
}

// What the option is set to, as the player reads it.
inline std::string ValueText(const Option& option, const PortVrSettings& v, const VrMenu::View& view) {
    if (option.kind == Kind::Choice) {
        return option.names[static_cast<size_t>(LevelOf(option, v, view).at)];
    }
    VrMenu::State row;
    if (option.kind != Kind::Number || !FindRow(option, v, view, row)) {
        return {};
    }
    return VrMenu::BuildRows(row, v, view)[row.selected].value + option.unit;
}

inline void Restore(size_t page, bool standalone, PortVrSettings& v) {
    const PortVrSettings defaults{};
    const List list = Options(page, standalone);
    for (size_t i = 0; i < list.count; ++i) {
        if (list.options[i]->reset != nullptr) {
            list.options[i]->reset(v, defaults);
        }
    }
}

} // namespace PortVr::VrOptions
