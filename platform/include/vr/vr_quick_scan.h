// SPDX-License-Identifier: GPL-3.0-or-later
//
// The quick scan, a part of the visor gesture (vr_visor_dpad.h): with the off hand at the head, its
// trigger alone does what took the stick and then the trigger. The Scan Visor comes up at once, the
// first thing worth scanning is locked and scanned, and letting go goes straight back to the Combat
// Visor. The hand may come down from the head meanwhile; only the press has to be made there.
//
// The trigger is the lock-on's too, and a lock made before the Scan Visor is up is a combat lock,
// which the visor change drops: the game then waits for the next press. So the pad's L is kept from
// the trigger for the whole gesture and pressed for the player once the visor is up and the game has
// something to lock. When the lock ends with the trigger still held (she looked away, or it left),
// L is let go and pressed again at the next target.
//
// The visor is not a pad button either: the game drops those while a visor change runs or a scan is
// open. The tracker says which visor it wants for as long as it wants it, and CPlayer's
// UpdateVisorState takes it when it can, also in the middle of a change.
//
// No game or OpenXR types here: tests/port_vr_quick_scan.cpp checks it.

#pragma once

namespace PortVr::QuickScan {

// CPlayerState::EPlayerVisor's numbers, the same in both games.
inline constexpr int kNoVisor = -1;
inline constexpr int kCombatVisor = 0;
inline constexpr int kScanVisor = 2;

// The Scan Visor has to be up this long before L is pressed: its own targets replace the Combat
// Visor's over the first ticks.
inline constexpr double kSettleSeconds = 0.05;
// A press that got no lock in this time is let go again.
inline constexpr double kLockSeconds = 0.20;
// L stays let go this long before the next press, so that the game's ticks see it.
inline constexpr double kReleaseSeconds = 0.08;
// The stick's rest: a direction held through the gesture is not a visor pick after it.
inline constexpr float kStickRest = 0.2f;

struct Input {
    bool available = false; // the gesture is on, the game could change visors, the visor is owned
    bool at_head = false;   // VisorDpad::Output::zone
    bool trigger = false;   // the lock control
    bool gameplay = false;  // on foot, first person, no menu
    int visor = kCombatVisor;      // CPlayerState::GetCurrentVisor
    int next_visor = kCombatVisor; // CPlayerState::GetTransitioningVisor
    bool target = false;    // the game has something to lock
    bool locked = false;    // it is locked on an object
    float stick = 0.0f;     // how far the gesture's stick is out
    double now = 0.0;       // seconds, monotonic
};

struct Output {
    bool active = false;     // the trigger is the quick scan's: the pad's L is `lock`
    bool lock = false;
    bool owns_stick = false; // the gesture's stick picks no visor
    int visor = kNoVisor;    // the visor the game should change to
};

class Tracker {
public:
    void Reset() noexcept { *this = Tracker{}; }

    Output Update(const Input& in) noexcept {
        const bool pressed = in.trigger && !m_trigger;
        m_trigger = in.trigger;

        if (pressed && in.available && in.at_head && in.gameplay) {
            m_phase = Phase::Held;
            m_up = false;
            m_lock = false;
            m_owns_stick = true;
        } else if (m_phase == Phase::Held) {
            if (!in.trigger) {
                m_phase = Phase::Returning;
                m_lock = false;
            } else if (m_up && in.next_visor != kScanVisor) {
                // She shot or picked another visor: the trigger is a lock-on again.
                m_phase = Phase::Idle;
                m_lock = false;
            }
        }
        if (m_phase == Phase::Returning && in.next_visor != kScanVisor) {
            m_phase = Phase::Idle;
        }

        Output out;
        if (m_phase == Phase::Held) {
            out.active = true;
            if (in.next_visor != kScanVisor) {
                out.visor = kScanVisor;
            } else if (!m_up) {
                m_up = true;
                m_press_at = in.now;
            }
            UpdateLock(in);
            out.lock = m_lock;
        } else if (m_phase == Phase::Returning) {
            out.visor = kCombatVisor;
        }
        if (m_phase == Phase::Idle && in.stick < kStickRest) {
            m_owns_stick = false;
        }
        out.owns_stick = m_owns_stick;
        return out;
    }

private:
    enum class Phase { Idle, Held, Returning };

    void UpdateLock(const Input& in) noexcept {
        if (!in.gameplay || in.visor != kScanVisor) {
            m_lock = false;
            m_press_at = in.now + kSettleSeconds;
            return;
        }
        if (!m_lock) {
            if (in.target && in.now >= m_press_at) {
                m_lock = true;
                m_locked = false;
                m_give_up_at = in.now + kLockSeconds;
            }
            return;
        }
        if (in.locked) {
            m_locked = true;
        } else if (m_locked || in.now >= m_give_up_at) {
            m_lock = false;
            m_press_at = in.now + kReleaseSeconds;
        }
    }

    Phase m_phase = Phase::Idle;
    bool m_trigger = false;
    bool m_up = false;          // the Scan Visor was reached, or was on already
    bool m_owns_stick = false;
    bool m_lock = false;
    bool m_locked = false;      // since this press
    double m_press_at = 0.0;
    double m_give_up_at = 0.0;
};

} // namespace PortVr::QuickScan
