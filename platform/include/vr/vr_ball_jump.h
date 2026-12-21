// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the Morph Ball's jump (the port's Spring Ball) on the VR controllers, as the VR menu's
// CONTROLS > MORPH BALL JUMP sets it: NONE, FLICK (the default), JUMP BUTTON or BOTH.
//
// FLICK is Metroid Prime Trilogy's Wii Remote flick, made with the weapon hand's controller (the
// right one unless the cannon is in the left hand): its nose snapped upward faster than kPitchRate,
// or the controller jerked up faster than kRiseSpeed. Both come from the runtime's own velocities
// of the grip (XrSpaceVelocity), so no frame-to-frame differences are needed. One flick fires once:
// the detector waits for both to fall back under their re-arm levels first. The pad then asks the
// game for one Spring Ball, the request the ports' own gyro flick and Spring Ball action make
// (MP1 PortDebug::RequestSpringBall, Echoes PortTouch::RequestSpringBall), which
// CMorphBall::ComputeBallMovement takes: it stands for about kRequestSeconds, so a flick made just
// before the ball lands still springs, and the Spring Ball's own cooldown keeps it to one jump.
//
// JUMP BUTTON is the gameplay layout's jump carried into Morph Ball: the right stick pushed up
// (the C-stick of the Morph Ball layout, the jump on foot by default), or a custom layout's Spring
// Ball control.
//
// While the controllers have the pad, the mode also decides whether the Spring Ball exists at all
// (PortVr::VrSpringBallEnabled), in place of the flat game's Spring Ball setting: NONE turns it off.
//
// No game or OpenXR types here: tests/port_vr_ball_jump.cpp checks it. The same code in both
// PrimedGun forks, under each fork's own license line.

#pragma once

#include <array>
#include <cctype>
#include <cstdint>
#include <string>

namespace PortVr::BallJump {

enum class Mode : uint8_t { None, Flick, Button, Both };

inline bool UsesFlick(Mode mode) { return mode == Mode::Flick || mode == Mode::Both; }
inline bool UsesButton(Mode mode) { return mode == Mode::Button || mode == Mode::Both; }

// The menu's order: NONE -> FLICK -> JUMP BUTTON -> BOTH -> NONE.
inline Mode Next(Mode mode) {
    switch (mode) {
    case Mode::None: return Mode::Flick;
    case Mode::Flick: return Mode::Button;
    case Mode::Button: return Mode::Both;
    case Mode::Both: break;
    }
    return Mode::None;
}

inline const char* MenuText(Mode mode) {
    switch (mode) {
    case Mode::None: return "NONE";
    case Mode::Button: return "JUMP BUTTON";
    case Mode::Both: return "BOTH";
    case Mode::Flick: break;
    }
    return "FLICK";
}

// The settings file's value (vr_ball_jump).
inline const char* SettingName(Mode mode) {
    switch (mode) {
    case Mode::None: return "none";
    case Mode::Button: return "button";
    case Mode::Both: return "both";
    case Mode::Flick: break;
    }
    return "flick";
}

inline bool Parse(const std::string& value, Mode& out) {
    std::string name;
    for (char c : value) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    if (name == "none" || name == "0") out = Mode::None;
    else if (name == "flick" || name == "1") out = Mode::Flick;
    else if (name == "button" || name == "2") out = Mode::Button;
    else if (name == "both" || name == "3") out = Mode::Both;
    else return false;
    return true;
}

constexpr float kPitchRate = 6.0f;        // rad/s, the nose rising (MP1's gyro flick default)
constexpr float kRearmPitchRate = 2.0f;
constexpr float kRiseSpeed = 1.6f;        // m/s, straight up
constexpr float kRearmRiseSpeed = 0.6f;
constexpr float kRequestSeconds = 0.12f; // how long a flick's request stands (MP1's fixed window)

// `v` turned by the unit quaternion `q` (x, y, z, w).
inline std::array<float, 3> Rotate(const std::array<float, 4>& q, const std::array<float, 3>& v) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    // t = 2 * cross(q.xyz, v); v' = v + w * t + cross(q.xyz, t)
    const float tx = 2.0f * (y * v[2] - z * v[1]);
    const float ty = 2.0f * (z * v[0] - x * v[2]);
    const float tz = 2.0f * (x * v[1] - y * v[0]);
    return {v[0] + w * tx + (y * tz - z * ty), v[1] + w * ty + (z * tx - x * tz),
            v[2] + w * tz + (x * ty - y * tx)};
}

// How fast the controller's nose rises, rad/s: its angular velocity (in the space the pose is in)
// about its own right axis, +X. By the right-hand rule a positive turn about +X lifts -Z, the way
// an OpenXR controller points.
inline float PitchUpRate(const std::array<float, 4>& orientation, const std::array<float, 3>& angular_velocity) {
    const std::array<float, 3> right = Rotate(orientation, {1.0f, 0.0f, 0.0f});
    return right[0] * angular_velocity[0] + right[1] * angular_velocity[1] + right[2] * angular_velocity[2];
}

struct Sample {
    bool armed = false;  // the mode flicks, Samus is a ball and the game runs
    bool valid = false;  // the controller is tracked and its velocities are valid
    std::array<float, 4> orientation{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 3> linear_velocity{};   // m/s, +Y up
    std::array<float, 3> angular_velocity{};  // rad/s
};

class FlickDetector {
public:
    // True on the sample a flick is seen.
    bool Update(const Sample& sample) {
        if (!sample.armed || !sample.valid) {
            // A motion already under way when the ball forms (or tracking returns) does not count:
            // the hand has to settle first.
            m_ready = false;
            return false;
        }
        const float pitch = PitchUpRate(sample.orientation, sample.angular_velocity);
        const float rise = sample.linear_velocity[1];
        if (!m_ready) {
            if (pitch < kRearmPitchRate && rise < kRearmRiseSpeed) {
                m_ready = true;
            }
            return false;
        }
        if (pitch >= kPitchRate || rise >= kRiseSpeed) {
            m_ready = false;
            return true;
        }
        return false;
    }
    bool Ready() const { return m_ready; }
    void Reset() { m_ready = false; }

private:
    bool m_ready = false;
};

} // namespace PortVr::BallJump
