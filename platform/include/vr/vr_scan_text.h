// SPDX-License-Identifier: GPL-3.0-or-later
//
// The button that turns a scan's text. The game shows its A button there and reads the pad's A,
// which on the VR controllers is the cannon's trigger. While the text is up, the A button (the
// custom layout's Confirm) is the pad's A as well, as it is in the menus. The trigger still works.
//
// The same button may be the jump or Morph Ball control. A press made for the text is the text's
// until it is let go, so closing the text under it does nothing else; one that was already held
// when the text came up turns no page.
//
// No game or OpenXR types here: tests/port_vr_scan_text.cpp checks it.

#pragma once

namespace PortVr::ScanText {

struct Output {
    bool confirm = false;   // the pad's A
    bool held_back = false; // the button does nothing of its own
};

class Tracker {
public:
    void Reset() noexcept { *this = Tracker{}; }

    Output Update(bool text_up, bool button) noexcept {
        if (!button) {
            m_taken = false;
        } else if (text_up && !m_button) {
            m_taken = true;
        }
        m_button = button;
        return {m_taken && text_up, m_taken};
    }

private:
    bool m_button = false;
    bool m_taken = false;
};

} // namespace PortVr::ScanText
