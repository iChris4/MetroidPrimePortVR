// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: dodging with the VR controllers, the VR menu's CONTROL > LOCK-ON DODGE FLICK (on by
// default). While Samus is locked on, a flick of the off hand's controller (the left one unless the
// cannon is in the left hand) in any direction makes the game's own sideways dash, the one a jump
// tapped while strafing makes, to the side the stick is pushed.
//
// A flick is the controller's nose turning faster than kTurnRate, up, down or to a side; a roll of
// the wrist about where it points does not count. It comes from the runtime's own velocity of the
// grip (XrSpaceVelocity), as the Morph Ball jump's flick does (vr_ball_jump.h). The hand then swings
// back, which must not dodge again: nothing counts for kReturnSeconds, and then the hand has to
// settle first. Samus is still in the air that long.
//
// The pad keeps a flick for kRequestSeconds (VrTakeDodgeFlick), so one made just before she lands,
// or just before the stick gets there, still counts; CPlayer::ComputeMovement takes it on the
// ground, locked on, with the stick to a side.
//
// No game or OpenXR types here: tests/port_vr_dodge_flick.cpp checks it. The same code in both
// PrimedGun forks, under each fork's own license line.

#pragma once

#include "vr/vr_ball_jump.h" // Rotate

#include <array>
#include <cmath>

namespace PortVr::DodgeFlick {

// rad/s. The player's flicks in the headset (2026-12-22) turned at 5.1 to 10, the hand's way back
// after one at up to 4.8.
constexpr float kTurnRate = 5.0f;
constexpr float kRearmTurnRate = 2.0f;
constexpr float kMissTurnRate = 3.5f; // a slower swing than a flick, worth a log line
constexpr double kReturnSeconds = 0.5;
constexpr double kRequestSeconds = 0.2;

struct Sample {
    bool armed = false; // the setting is on, Samus is locked on and the player has the controls
    bool valid = false; // the controller is tracked and its velocity is valid
    double now = 0.0;   // seconds
    std::array<float, 4> aim{0.0f, 0.0f, 0.0f, 1.0f}; // the controller, pointing down its -Z; x, y, z, w
    std::array<float, 3> angular_velocity{};          // rad/s, in the space `aim` is in
};

// How fast the controller's nose turns, whichever way, in rad/s.
inline float TurnRate(const Sample& sample) {
    const std::array<float, 3> f = BallJump::Rotate(sample.aim, {0.0f, 0.0f, -1.0f});
    const std::array<float, 3>& w = sample.angular_velocity;
    const float x = w[1] * f[2] - w[2] * f[1];
    const float y = w[2] * f[0] - w[0] * f[2];
    const float z = w[0] * f[1] - w[1] * f[0];
    return std::sqrt(x * x + y * y + z * z);
}

class Detector {
public:
    // True on the sample a flick is seen.
    bool Update(const Sample& sample) {
        m_miss = 0.0f;
        if (!sample.armed || !sample.valid) {
            // A motion already under way when the lock starts (or tracking returns) does not count.
            m_ready = false;
            m_peak = 0.0f;
            return false;
        }
        const float rate = TurnRate(sample);
        if (!m_ready) {
            m_ready = sample.now >= m_quiet_until && rate < kRearmTurnRate;
            return false;
        }
        if (rate >= kTurnRate) {
            m_ready = false;
            m_quiet_until = sample.now + kReturnSeconds;
            m_peak = 0.0f;
            return true;
        }
        m_peak = rate > m_peak ? rate : m_peak;
        if (rate < kRearmTurnRate) {
            m_miss = m_peak >= kMissTurnRate ? m_peak : 0.0f;
            m_peak = 0.0f;
        }
        return false;
    }
    // The fastest turn of a swing that ended on the last sample without being a flick; 0 if none.
    float Miss() const { return m_miss; }
    bool Ready() const { return m_ready; }
    void Reset() { *this = {}; }

private:
    bool m_ready = false;
    double m_quiet_until = 0.0;
    float m_peak = 0.0f;
    float m_miss = 0.0f;
};

} // namespace PortVr::DodgeFlick
