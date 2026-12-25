// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: what jumps on foot on the VR controllers, as the VR menu's CONTROL > JUMP sets it: the
// look stick pushed up, the weapon hand's primary button (A, or X with the cannon in the left hand),
// or both (the default). A custom controller layout has its own two jump controls instead.
//
// The setting was PrimedGun's switch A BUTTON JUMP, which took the stick's jump away. It keeps the
// switch's name in the settings file, vr_combat_jump_use_primary_button, and its values 0 and 1;
// "both" is the new one. So a file from before means what it meant.
//
// No game or OpenXR types here: tests/port_vr_jump_control.cpp checks it. The same code in both
// PrimedGun forks, under each fork's own license line.

#pragma once

#include <cctype>
#include <cstdint>
#include <string>

namespace PortVr::JumpControl {

enum class Mode : uint8_t { Stick, Button, Both };

inline bool UsesStick(Mode mode) { return mode != Mode::Button; }
inline bool UsesButton(Mode mode) { return mode != Mode::Stick; }

// Whether Samus jumps, with the stick pushed up and the button held or not.
inline bool Jumps(Mode mode, bool stick, bool button) {
    return (UsesStick(mode) && stick) || (UsesButton(mode) && button);
}

// The button confirms in the menus and the message boxes too: one still held when play goes on is no
// jump. It counts once it has been up in gameplay.
class ButtonGate {
public:
    void Reset() { m_ready = false; }
    // Every pad update; whether the button may jump.
    bool Update(bool gameplay, bool button) {
        if (!gameplay) m_ready = false;
        else if (!button) m_ready = true;
        return m_ready;
    }

private:
    bool m_ready = false;
};

// The menu's order: stick -> button -> both -> stick.
inline Mode Next(Mode mode) {
    switch (mode) {
    case Mode::Stick: return Mode::Button;
    case Mode::Button: return Mode::Both;
    case Mode::Both: break;
    }
    return Mode::Stick;
}

// `right_look`: the right stick is the look stick. `right_weapon`: the cannon is in the right hand.
inline const char* MenuText(Mode mode, bool right_look, bool right_weapon) {
    switch (mode) {
    case Mode::Button: return right_weapon ? "A BUTTON" : "X BUTTON";
    case Mode::Both: return "BOTH";
    case Mode::Stick: break;
    }
    return right_look ? "RIGHT STICK UP" : "LEFT STICK UP";
}

// The settings file's value.
inline const char* SettingName(Mode mode) {
    switch (mode) {
    case Mode::Button: return "1";
    case Mode::Both: return "both";
    case Mode::Stick: break;
    }
    return "0";
}

inline bool Parse(const std::string& value, Mode& out) {
    std::string name;
    for (char c : value) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    if (name == "0" || name == "false" || name == "off" || name == "no" || name == "stick") out = Mode::Stick;
    else if (name == "1" || name == "true" || name == "on" || name == "yes" || name == "button") out = Mode::Button;
    else if (name == "both") out = Mode::Both;
    else return false;
    return true;
}

} // namespace PortVr::JumpControl
