// SPDX-License-Identifier: GPL-3.0-or-later
//
// The title menu's Exit Game on the Back button. The game quits after a held Z, which the VR
// controllers have no button for there. While "Exit Game" is on screen, holding Back (B, the custom
// layout's own) is that Z from the press on, so the letters fill at once. Back itself waits: a tap
// is Back when it is let go, and a longer press that stops short of quitting does nothing.
//
// A button held from before the legend came up, as from backing out of a menu, has to be let go
// first.
//
// No game or OpenXR types here: tests/port_vr_exit_hold.cpp checks it.

#pragma once

namespace PortVr::ExitHold {

inline constexpr double kTapSeconds = 0.4;
inline constexpr double kPulseSeconds = 0.05; // how long a tap's Back is on the pad

struct Output {
    bool exit = false; // the pad's Z
    bool back = false; // the pad's B
};

class Tracker {
public:
    void Reset() noexcept { *this = Tracker{}; }

    Output Update(bool legend_up, bool button, double now) noexcept {
        if (!button) {
            if (m_taken && legend_up && now - m_since < kTapSeconds) m_back_until = now + kPulseSeconds;
            m_taken = false;
        } else if (legend_up && !m_button) {
            m_taken = true;
            m_since = now;
        }
        m_button = button;
        return {m_taken && legend_up, !m_taken && (button || now < m_back_until)};
    }

private:
    bool m_button = false;
    bool m_taken = false; // the press is the legend's until it is let go
    double m_since = 0.0;
    double m_back_until = 0.0;
};

} // namespace PortVr::ExitHold
