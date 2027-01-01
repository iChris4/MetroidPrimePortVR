// SPDX-License-Identifier: GPL-3.0-or-later

#include "vr/vr_pad.h"
#include "port_console.h"
#include "port_debug.h"
#include "port_log.h"
#include "port_prompts.h"

#include "vr/openxr_controller_snapshot.h"
#include "vr/openxr_integration.h"
#include "vr/openxr_screen_math.h"
#include "vr/vr_ball_jump.h"
#include "vr/vr_beam_wheel.h"
#include "vr/vr_control_names.h"
#include "vr/vr_directional_move.h"
#include "vr/vr_dodge_flick.h"
#include "vr/vr_exit_hold.h"
#include "vr/vr_hint_table.h"
#include "vr/vr_quick_scan.h"
#include "vr/vr_rumble.h"
#include "vr/vr_scan_text.h"
#include "vr/vr_scan_tutorial.h"
#include "vr/vr_settings.h"
#include "vr/vr_snap_turn.h"
#include "vr/vr_smooth_turn.h"
#include "vr/vr_controller_layout.h"
#include "vr/vr_visor_dpad.h"
#include "vr/vr_wrist_visor.h"
#include "vr/vr_view.h"
#if defined(MP_PLATFORM_VISIONOS)
#include "vr/visionos/xr_visionos.h"
#endif

#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/Cameras/CCameraManager.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/ScriptObjects/CScriptGrapplePoint.hpp"
#include "MetroidPrime/TCastTo.hpp"

#include <dolphin/pad.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>

namespace PortVr {
namespace {

using screen_math::Quat;
using screen_math::Vec3;

constexpr int8_t kStickFull = 100;   // PADClamp trims this to the octagon
constexpr uint8_t kTriggerFull = 255;
constexpr float kJumpStickThreshold = 0.55f;
constexpr uint32_t kGripGraceSamples = 30; // after gameplay starts, like PrimedGun
constexpr uint32_t kBeamPulseSamples = 8;

// The beam wheel's panel and pick (vr/vr_beam_wheel.h).
using BeamWheel::Beam;

struct WheelState {
    bool open = false;
    BeamWheel::Panel panel;
    bool first_sample = true;
    float zero_x = 0.0f;
    float zero_y = 0.0f;
    Beam selected = Beam::None;
    Beam pulse = Beam::None;
    uint32_t pulse_samples = 0;
};

// Directional movement: VrPadUpdate's reading of the move stick, for the ticks
// that follow it (VrDirectionalMove).
struct MoveState {
    bool owns = false;
    std::array<float, 2> heading{0.0f, 1.0f};
    DirectionalMove::Wish wish;
    float speed = 0.0f;
    float accel = 0.0f;
    float air_accel = 0.0f;
};

std::mutex g_mutex;
VrPadState g_state;
WheelState g_wheel;
VisorDpad::Tracker g_visor;
QuickPanel::TouchTracker g_wrist;
double g_quickMapUntil = 0, g_quickPauseUntil = 0;
bool g_quickOpen = false;
WristVisor::SelectionQueue g_wristRequests;
int g_wristHover = -1;
SnapTurn::Tracker g_snap;
float g_snap_pending = 0.0f; // degrees, positive right: VrTakeSnapTurn's, game thread only
MoveState g_move;             // game thread only, as the ramp and its tick
DirectionalMove::Ramp g_move_ramp;
bool g_move_ramp_ticked = false;
uint32_t g_move_ramp_tick = 0;
bool g_was_active = false;
QuickPanel::StickTracker g_quickStick;
bool g_was_gameplay = false;
bool g_in_game_menu = false; // VrNoteInGameMenu, from the game thread like VrPadUpdate
uint32_t g_gameplay_samples = 0;
std::atomic<bool> g_custom_layout{false};
std::atomic<bool> g_owns_motor{false}; // port 0's rumble goes to the headset controllers
// The Morph Ball jump (vr_ball_jump.h): the mode, for VrSpringBallEnabled, and the flick.
std::atomic<uint8_t> g_ball_jump{static_cast<uint8_t>(BallJump::Mode::Flick)};
BallJump::FlickDetector g_flick;
// The lock-on dodge's flick (vr_dodge_flick.h), and until when one stands (0: none). Game thread.
DodgeFlick::Detector g_dodge;
double g_dodge_until = 0.0;
// The quick scan (vr_quick_scan.h), with what it last decided for the ticks, and the button that
// turns a scan's text (vr_scan_text.h). Game thread.
QuickScan::Tracker g_quick_scan;
QuickScan::Output g_quick_scan_out;
ScanText::Tracker g_scan_text;
ExitHold::Tracker g_exit_hold;
bool g_exit_legend = false; // VrSetExitLegend
JumpControl::ButtonGate g_jump_gate;
double g_scan_text_at = -1.0e9; // when a finished scan's text was last up

// PADControlMotor's hook. While the headset controllers own port 0, its motor
// drives their haptics, on or off as PrimedGun's GCPad::SetOutput fed them,
// instead of the physical pad assigned to that port. Ports 1 and 2 carry the
// arm cannon's and the grapple arm's rumble meanwhile (vr_rumble.h). The game
// rumbles no other port, so those two never reach a real pad, not even when
// the controllers let go in the middle of an effect.
BOOL ClaimRumbleMotors(u32 chan, u32 cmd) {
    const bool owns = g_owns_motor.load(std::memory_order_relaxed);
    if (chan >= kRumbleChannelCount || (chan == 0 && !owns)) {
        return FALSE;
    }
    OpenXRSetRumble(owns && cmd == PAD_MOTOR_RUMBLE ? 1.0f : 0.0f, static_cast<RumbleChannel>(chan));
    return TRUE;
}

Quat Multiply(const Quat& a, const Quat& b) noexcept {
    return {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
            a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
            a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}

int8_t ToStick(float value) noexcept {
    const float clamped = std::clamp(value, -1.0f, 1.0f);
    return static_cast<int8_t>(std::lround(clamped * kStickFull));
}

bool Pressed(float value) noexcept { return value > 0.5f; }

double NowSeconds() noexcept {
    using namespace std::chrono;
    return duration< double >(steady_clock::now().time_since_epoch()).count();
}

// The guard at the top of CPlayer::UpdateVisorState: a visor press counts only
// unmorphed, out of a grapple and a grapple point lock, between transitions and
// outside a scan. Anything else the game drops.
bool VisorPressAccepted(const CStateManager& mgr, const CPlayer& player, bool allowTransition = false) {
    if (player.GetOrbitState() == CPlayer::kOS_Grapple ||
        TCastToConstPtr< CScriptGrapplePoint >(mgr.GetObjectById(player.GetOrbitTargetId()))) {
        return false;
    }
    return player.GetMorphballTransitionState() == CPlayer::kMS_Unmorphed &&
           (allowTransition || !mgr.GetPlayerState()->GetIsVisorTransitioning()) &&
           player.GetPlayerScanState() == CPlayer::kSS_NotScanning;
}

// The game's control map gives the visors to the D-pad (up combat, right
// X-ray, down thermal, left scan on the retail disc).
uint16_t DpadButton(VisorDpad::Dir dir) noexcept {
    switch (dir) {
    case VisorDpad::Dir::Up:
        return PAD_BUTTON_UP;
    case VisorDpad::Dir::Right:
        return PAD_BUTTON_RIGHT;
    case VisorDpad::Dir::Down:
        return PAD_BUTTON_DOWN;
    case VisorDpad::Dir::Left:
        return PAD_BUTTON_LEFT;
    default:
        return 0;
    }
}

// A grip "press" per PrimedGun: the squeeze past half travel, or on a Valve
// Index the grip force / trackpad force against the configured thresholds.
bool GripPressed(const OpenXRControllerState& hand, const std::string& profile, const PortVrSettings& settings) {
    const bool index = profile.find("valve/index_controller") != std::string::npos;
    if (index) {
        if (settings.grip_inputs_use_trackpad) {
            return hand.trackpad_force > settings.trackpad_press_threshold || hand.trackpad_click;
        }
        return hand.squeeze_force > settings.index_grip_press_threshold || hand.squeeze_click;
    }
    return hand.squeeze_click || hand.squeeze_value > 0.5f;
}

void SetBeamCStick(Beam beam, PADStatus& pad) noexcept {
    const std::array<int, 2> direction = BeamWheel::CStickDirection(beam);
    if (direction[0] != 0) {
        pad.substickX = static_cast<int8_t>(direction[0] * kStickFull);
    }
    if (direction[1] != 0) {
        pad.substickY = static_cast<int8_t>(direction[1] * kStickFull);
    }
}

// The beam wheel, run every sample so a release is seen. Returns true while
// the modifier is held (the wheel owns the weapon hand's B).
void UpdateWeaponWheel(const OpenXRControllerState& weapon, bool modifier, bool gameplay, PADStatus& pad) {
    WheelState& wheel = g_wheel;
    if (wheel.pulse_samples > 0) {
        SetBeamCStick(wheel.pulse, pad);
        if (--wheel.pulse_samples == 0) {
            wheel.pulse = Beam::None;
        }
    }
    if (!modifier || !gameplay) {
        if (wheel.open && wheel.selected != Beam::None) {
            wheel.pulse = wheel.selected;
            wheel.pulse_samples = kBeamPulseSamples;
            SetBeamCStick(wheel.pulse, pad);
        }
        wheel.open = false;
        wheel.selected = Beam::None;
        return;
    }
    const OpenXRPoseState& pose = weapon.aim_pose.valid ? weapon.aim_pose : weapon.grip_pose;
    if (!pose.valid) {
        return;
    }
    if (!wheel.open) {
        wheel.open = true;
        wheel.panel = BeamWheel::OpenPanel(pose.position, pose.orientation);
        wheel.first_sample = true;
        wheel.selected = Beam::None;
    }
    // The roll-free aim ray against the frozen panel, read from where the
    // first sample landed: up Power, right Wave, down Ice, left Plasma.
    const std::array<float, 2> aim = BeamWheel::Measure(wheel.panel, pose.position, pose.orientation);
    if (wheel.first_sample) {
        wheel.first_sample = false;
        wheel.zero_x = aim[0];
        wheel.zero_y = aim[1];
    }
    wheel.selected = BeamWheel::Pick(aim[0] - wheel.zero_x, aim[1] - wheel.zero_y);
}

// The controls' names for the player's layout and controllers.
ControlNames::Controls NamedControls() {
    const PortVrSettings settings = GetVrSettings();
    const OpenXRInputSnapshot snapshot = OpenXRGetInputSnapshot();
    ControlNames::Controls controls = ControlNames::ControlsFor(
        settings, ControlNames::LabelFamily(snapshot.interaction_profiles[settings.use_right_hand ? 1 : 0]));
    controls.pictures = PortPrompts::HasIcons();
    controls.exit = PortDebug::StateManager() == nullptr && g_exit_legend;
    return controls;
}

HintText::Picture HintPicture(const PortPrompts::PromptPicture& shown) {
    HintText::Picture picture;
    switch (shown.shape) {
    case PortPrompts::PromptShape::Stick: picture.button = HintText::Button::Stick; break;
    case PortPrompts::PromptShape::CStick: picture.button = HintText::Button::CStick; break;
    case PortPrompts::PromptShape::DPad: picture.button = HintText::Button::DPad; break;
    case PortPrompts::PromptShape::None: return picture;
    case PortPrompts::PromptShape::Button:
        picture.button = shown.button == PAD_BUTTON_A       ? HintText::Button::A
                         : shown.button == PAD_BUTTON_B     ? HintText::Button::B
                         : shown.button == PAD_BUTTON_X     ? HintText::Button::X
                         : shown.button == PAD_BUTTON_Y     ? HintText::Button::Y
                         : shown.button == PAD_TRIGGER_Z    ? HintText::Button::Z
                         : shown.button == PAD_TRIGGER_L    ? HintText::Button::L
                         : shown.button == PAD_TRIGGER_R    ? HintText::Button::R
                         : shown.button == PAD_BUTTON_START ? HintText::Button::Start
                                                            : HintText::Button::None;
        return picture;
    }
    switch (shown.way) {
    case PortPrompts::PromptWay::Up: picture.toward = ControlNames::Toward::Up; break;
    case PortPrompts::PromptWay::Right: picture.toward = ControlNames::Toward::Right; break;
    case PortPrompts::PromptWay::Down: picture.toward = ControlNames::Toward::Down; break;
    case PortPrompts::PromptWay::Left: picture.toward = ControlNames::Toward::Left; break;
    case PortPrompts::PromptWay::None: break;
    }
    return picture;
}

HintText::Picture HintPicture(uint32_t texture) { return HintPicture(PortPrompts::PictureForAsset(texture)); }

// Classic: menus, the map, cutscenes, the morph ball. The plain GameCube
// layout on the two controllers.
void ApplyClassic(const OpenXRControllerState& left, const OpenXRControllerState& right, uint32_t weapon_hand,
                  bool morph_ball, const PortVrSettings& settings,
                  const std::array<std::string, 2>& profiles, PADStatus& pad) {
    const OpenXRControllerState& weapon = weapon_hand == 1 ? right : left;
    const OpenXRControllerState& off = weapon_hand == 1 ? left : right;
    pad.stickX = ToStick(left.thumbstick_x);
    pad.stickY = ToStick(left.thumbstick_y);
    pad.substickX = ToStick(right.thumbstick_x);
    pad.substickY = ToStick(right.thumbstick_y);
    if (settings.custom_layout_enabled) {
        const std::array<OpenXRControllerState, 2> hands{left, right};
        const auto bound = [&](int binding) { return ControllerLayout::Pressed(hands, binding, ControllerLayout::Thresholds(settings)); };
        if (morph_ball) {
            if (bound(settings.custom_bomb)) pad.button |= PAD_BUTTON_A;
            if (bound(settings.custom_unmorph)) pad.button |= PAD_BUTTON_X;
            if (bound(settings.custom_boost)) pad.button |= PAD_BUTTON_B;
            if (bound(settings.custom_power_bomb)) pad.button |= PAD_BUTTON_Y;
            if (bound(settings.custom_spider)) { pad.button |= PAD_TRIGGER_R; pad.triggerRight = 255; }
            if (bound(settings.custom_ball_camera)) { pad.button |= PAD_TRIGGER_L; pad.triggerLeft = 255; }
            pad.substickY = std::min<int8_t>(pad.substickY, 0);
            if (BallJump::UsesButton(settings.ball_jump) && bound(settings.custom_spring)) pad.substickY = kStickFull;
        } else {
            if (bound(settings.custom_confirm)) pad.button |= PAD_BUTTON_A;
            if (bound(settings.custom_back)) pad.button |= PAD_BUTTON_B;
            // The map consumes GameCube X independently of Confirm/Back.
            if (bound(settings.custom_map_mark)) pad.button |= PAD_BUTTON_X;
            if (bound(settings.custom_lock)) { pad.button |= PAD_TRIGGER_L; pad.triggerLeft = 255; }
            if (bound(settings.custom_shoot)) { pad.button |= PAD_TRIGGER_R; pad.triggerRight = 255; }
            if (bound(settings.custom_missile)) pad.button |= PAD_BUTTON_Y;
        }
        if (bound(settings.custom_menu_pause)) pad.button |= PAD_BUTTON_START;
        if (bound(settings.custom_map)) pad.button |= PAD_TRIGGER_Z;
        pad.analogA = (pad.button & PAD_BUTTON_A) ? 255 : 0;
        pad.analogB = (pad.button & PAD_BUTTON_B) ? 255 : 0;
        return;
    }
    // The right stick's up (the C-stick's) is the Morph Ball jump's JUMP BUTTON (vr_ball_jump.h).
    // With FLICK alone it does nothing there; with NONE the Spring Ball is off and the stick's up
    // is the game's again (Echoes raises the ball camera with it).
    if (morph_ball && settings.ball_jump == BallJump::Mode::Flick) {
        pad.substickY = std::min<int8_t>(pad.substickY, 0);
    }
    // In Morph Ball, the weapon hand drops bombs and the off hand unmorphs.
    // This is independent of primary-button jump; menu bindings stay fixed.
    if (morph_ball ? off.primary : left.primary) pad.button |= PAD_BUTTON_X;
    if (left.secondary) pad.button |= PAD_BUTTON_START;
    if (morph_ball ? weapon.primary : right.primary) pad.button |= PAD_BUTTON_A;
    if (right.secondary) pad.button |= PAD_BUTTON_B;
    if (Pressed(off.trigger_value) || off.trigger_click) {
        pad.button |= PAD_TRIGGER_L;
        pad.triggerLeft = kTriggerFull;
    }
    if (Pressed(weapon.trigger_value) || weapon.trigger_click) {
        pad.button |= PAD_TRIGGER_R;
        pad.triggerRight = kTriggerFull;
    }
    if (settings.grip_inputs_enabled) {
        if (GripPressed(weapon, profiles[weapon_hand], settings)) pad.button |= PAD_BUTTON_Y;
    }
}

// Gameplay and orbit lock: PrimedGun's first-person layout.
float ApplyGameplay(const OpenXRControllerState& left, const OpenXRControllerState& right, uint32_t weapon_hand,
                   bool orbit, bool grapple, bool grips_ready, const PortVrSettings& settings,
                   const std::array<std::string, 2>& profiles, PADStatus& pad) {
    const OpenXRControllerState& weapon = weapon_hand == 1 ? right : left;
    const OpenXRControllerState& off = weapon_hand == 1 ? left : right;
    const OpenXRControllerState& move = settings.directional_movement_use_right_stick ? right : left;
    const OpenXRControllerState& look = settings.custom_layout_enabled ? (settings.custom_look_hand == 0 ? left : right)
        : settings.directional_movement_use_right_stick ? left : right;
    const std::array<OpenXRControllerState, 2> hands{left, right};
    const bool custom = settings.custom_layout_enabled;
    const auto bound = [&](int binding) {
        if (custom && (binding == settings.custom_beam ||
            (settings.custom_visor_mode == 1 && binding == settings.custom_visor_hold))) return false;
        return ControllerLayout::Pressed(hands, binding, ControllerLayout::Thresholds(settings));
    };
    const bool modifier = custom ? ControllerLayout::Pressed(hands, settings.custom_beam, ControllerLayout::Thresholds(settings)) : weapon.secondary; // hold + swing

    // Forward / back on the move stick. Sideways: the orbit strafe in a lock,
    // otherwise the look stick's turn. Directional movement takes the move
    // stick's X for its strafe (VrDirectionalMove), as PrimedGun did; without
    // it that X turns too, as on the TV. The Y stays on the pad either way:
    // the game's jump reads it for the jump's arc.
    //
    // A grapple has no strafe, and its swing turns on the pad's X
    // (CPlayer::ApplyGrappleForces), so there the move stick's X turns again.
    // With the snap turn on it is the only thing that does: the look stick
    // then only snaps, and a snap waits until the grapple is over. PrimedGun's
    // lock layout, which L held on the grapple point gave it, did the same.
    float turnSpeedScale = 1.0f;
    pad.stickY = ToStick(move.thumbstick_y);
    if (orbit) {
        pad.stickX = ToStick(move.thumbstick_x);
    } else {
        float turn = settings.directional_movement_enabled && !grapple ? 0.0f : move.thumbstick_x;
        const bool turnDisabled = custom && settings.custom_disable_turn && !grapple;
        if (turnDisabled) {
            turn = 0.f;
        } else if (!settings.snap_turn_enabled && !modifier) {
            // Grapple steering stays on the game's ordinary swing input.
            const float sensitivity = grapple ? std::min(settings.look_yaw_sensitivity, 1.0f)
                                              : settings.look_yaw_sensitivity;
            const auto smooth = SmoothTurn::Mix(turn, look.thumbstick_x, sensitivity);
            turn = smooth.stick;
            turnSpeedScale = smooth.speed_scale;
        }
        pad.stickX = ToStick(turn);
    }
    // Jump: the look stick pushed up, the weapon hand's primary button (A
    // right-handed, X left-handed) or both, as JUMP has it (vr_jump_control.h).
    const auto jumpBinding = [&](int binding) {
        const int part = binding > 0 ? (binding - 1) % 16 + 1 : 0;
        return bound(binding) && !(modifier && part >= 8 && part <= 11);
    };
    const bool stick_jump = look.thumbstick_y > kJumpStickThreshold && !modifier;
    // Joy-Cons played as controllers have the buttons to spare: the stick and the weapon hand's
    // primary button (A) both jump, whatever the setting says.
    bool joycons = false;
#if defined(MP_PLATFORM_VISIONOS)
    joycons = xr_visionos_hand_tracked_gamepads_claimed();
#endif
    const bool jump = custom ? (jumpBinding(settings.custom_jump) || jumpBinding(settings.custom_jump_extra))
                             : JumpControl::Jumps(joycons ? JumpControl::Mode::Both : settings.jump_control,
                                                  stick_jump, weapon.primary);
    if (jump) {
        pad.button |= PAD_BUTTON_B;
        pad.analogB = kTriggerFull;
    }
    // Fire on the weapon trigger.
    if (custom ? bound(settings.custom_shoot) : (Pressed(weapon.trigger_value) || weapon.trigger_click)) {
        pad.button |= PAD_BUTTON_A;
        pad.analogA = kTriggerFull;
    }
    // Lock / scan on the off trigger.
    if (custom ? bound(settings.custom_lock) : (Pressed(off.trigger_value) || off.trigger_click)) {
        pad.button |= PAD_TRIGGER_L;
        pad.triggerLeft = kTriggerFull;
    }
    // Morph ball stays on the off hand's primary button (X right-handed,
    // A left-handed), even when the weapon hand's primary button jumps.
    if (custom ? bound(settings.custom_morph) : off.primary) pad.button |= PAD_BUTTON_X;
    // Start on the off hand's Y, unless that hand is busy with the menu button
    // or the weapon modifier is held.
    if (custom ? bound(settings.custom_pause) : (off.secondary && !off.menu && !modifier)) pad.button |= PAD_BUTTON_START;
    // Map is unbound by default; custom layouts can still assign it.
    if (custom || (settings.grip_inputs_enabled && grips_ready)) {
        if (custom && bound(settings.custom_map)) pad.button |= PAD_TRIGGER_Z;
        if (custom ? bound(settings.custom_missile) : GripPressed(weapon, profiles[weapon_hand], settings)) pad.button |= PAD_BUTTON_Y;
    }
    return turnSpeedScale;
}

} // namespace

bool VrPhysicalGripPressed(const OpenXRInputSnapshot& snapshot,unsigned hand) noexcept {
    if (hand>1 || !snapshot.runtime_active || !snapshot.controllers[hand].connected) return false;
    const auto settings=GetVrSettings();
    if (settings.custom_layout_enabled)
        return ControllerLayout::Pressed(snapshot.controllers,hand==0?4:20,ControllerLayout::Thresholds(settings));
    return GripPressed(snapshot.controllers[hand],snapshot.interaction_profiles[hand],settings);
}

void VrPadUpdate(const CStateManager* mgr) noexcept {
    PortVrSettings settings = GetVrSettings();
    if (settings.custom_layout_enabled) {
        settings.controller_mode = ControllerModeSetting::PrimedGun;
        settings.directional_movement_use_right_stick = settings.custom_move_hand == 1;
    }
    const bool active = settings.enabled && settings.controller_mode == ControllerModeSetting::PrimedGun &&
                        OpenXRIsRunning();
    OpenXRInputSnapshot snapshot;
    if (active) {
        snapshot = OpenXRGetInputSnapshot();
    }
    const bool controllers = active && snapshot.runtime_active &&
                             (snapshot.controllers[0].connected || snapshot.controllers[1].connected);
    g_custom_layout.store(controllers && settings.custom_layout_enabled, std::memory_order_relaxed);
    if (!controllers) {
        if (g_was_active) {
            PADClearVirtualStatus(0);
            // The motor goes back to port 0's pad, and the headset stops.
            g_owns_motor.store(false, std::memory_order_relaxed);
            OpenXRClearRumble();
            g_was_active = false;
        }
        std::lock_guard lock(g_mutex);
        g_state = {};
        g_wheel = {};
        g_visor.Reset();
        g_wrist.Reset();
        g_quickOpen = false;
        g_quickStick.Reset();
        g_quickMapUntil = g_quickPauseUntil = 0;
        g_wristRequests.Reset(); g_wristHover = -1;
        g_snap.Reset();
        g_snap_pending = 0.0f;
        g_move = {};
        g_flick.Reset();
        g_dodge.Reset();
        g_quick_scan.Reset();
        g_quick_scan_out = {};
        g_scan_text.Reset();
        g_jump_gate.Reset();
        g_gameplay_samples = 0;
        return;
    }
    if (!g_was_active) {
        // The pad that had port 0 may be mid-pulse, and its stop would now
        // reach the headset instead: stop it before the controllers take over.
        PADControlMotor(0, PAD_MOTOR_STOP_HARD);
        OpenXRClearRumble();
        PADSetMotorCallback(ClaimRumbleMotors);
        g_owns_motor.store(true, std::memory_order_relaxed);
    }
    g_was_active = true;

    // The mapping, from the game's own state.
    bool gameplay = false;
    bool morph_ball = false;
    bool orbit = false;
    bool can_dodge = false;
    bool grapple = false;
    bool visor_press_accepted = false;
    bool visor_changing = false;
    bool scan_text = false;       // a finished scan's text is up
    QuickScan::Input quick_scan; // what the game's side of it is
    if (mgr != nullptr && mgr->GetPlayer() != nullptr) {
        const CPlayer* player = mgr->GetPlayer();
        const bool first_person = player->GetCameraState() == CPlayer::kCS_FirstPerson;
        const bool unmorphed = player->GetMorphballTransitionState() == CPlayer::kMS_Unmorphed;
        const bool cinematic = mgr->GetCameraManager() != nullptr && mgr->GetCameraManager()->IsInCinematicCamera();
        gameplay = first_person && unmorphed && !cinematic && !mgr->GetInMapScreen() && !g_in_game_menu;
        morph_ball = player->GetMorphballTransitionState() == CPlayer::kMS_Morphed &&
                     !cinematic && !mgr->GetInMapScreen() && !g_in_game_menu;
        if (gameplay) {
            const CPlayer::EPlayerOrbitState state = player->GetOrbitState();
            orbit = state == CPlayer::kOS_OrbitObject || state == CPlayer::kOS_ForcedOrbitObject ||
                    state == CPlayer::kOS_OrbitPoint || state == CPlayer::kOS_OrbitCarcass;
            grapple = state == CPlayer::kOS_Grapple; // from the pull to the jump off
            // The lock the game's sideways dash asks for. A grapple point can hold it too, but an
            // arm thrown at one is no dodge.
            can_dodge = state == CPlayer::kOS_OrbitObject && !player->GetDisableInput() &&
                        TCastToConstPtr< CScriptGrapplePoint >(mgr->GetObjectById(player->GetOrbitTargetId())) == nullptr;
            visor_press_accepted = VisorPressAccepted(*mgr, *player);
            const CPlayerState& player_state = *mgr->GetPlayerState();
            visor_changing = player_state.GetIsVisorTransitioning();
            scan_text = player->GetPlayerScanState() == CPlayer::kSS_ScanComplete;
            quick_scan.gameplay = true;
            quick_scan.available = player_state.HasPowerUp(CPlayerState::kIT_ScanVisor) &&
                                   VisorPressAccepted(*mgr, *player, true);
            quick_scan.target = mgr->GetObjectById(player->GetOrbitNextTargetId()) != nullptr;
            quick_scan.locked = state == CPlayer::kOS_OrbitObject || state == CPlayer::kOS_ForcedOrbitObject;
        }
    }
    if (mgr != nullptr && mgr->GetPlayerState() != nullptr) {
        quick_scan.visor = mgr->GetPlayerState()->GetCurrentVisor();
        quick_scan.next_visor = mgr->GetPlayerState()->GetTransitioningVisor();
    }
    if (gameplay && !g_was_gameplay) {
        g_gameplay_samples = 0;
    }
    g_was_gameplay = gameplay;
    if (gameplay && g_gameplay_samples < kGripGraceSamples) {
        ++g_gameplay_samples;
    }
    const bool grips_ready = g_gameplay_samples >= kGripGraceSamples;

    if (scan_text) g_scan_text_at = NowSeconds();

    const uint32_t weapon_hand = settings.use_right_hand ? 1u : 0u;
    unsigned wristOwned = 1u; // Combat visor is always available.
    if (mgr && mgr->GetPlayerState()) {
        const auto& playerState = *mgr->GetPlayerState();
        if (playerState.HasPowerUp(CPlayerState::kIT_ScanVisor)) wristOwned |= 4u;
        if (playerState.HasPowerUp(CPlayerState::kIT_ThermalVisor)) wristOwned |= 8u;
        if (playerState.HasPowerUp(CPlayerState::kIT_XRayVisor)) wristOwned |= 2u;
    }
    // Preserve custom binding compatibility: tap opens on release; a one-second
    // hold calibrates once and can never fall through to an opening tap. What a
    // tap opens is RIGHT STICK CLICK's to say (vr_stick_click.h). The map opens
    // in Morph Ball too, as it does on the GameCube pad; the rest does not.
    const bool quickPressed = settings.custom_layout_enabled
        ? ControllerLayout::Pressed(snapshot.controllers, settings.custom_height, ControllerLayout::Thresholds(settings))
        : snapshot.controllers[1].connected && snapshot.controllers[1].thumbstick_click;
    const int quickBinding=settings.custom_layout_enabled ? settings.custom_height:21;
    const unsigned quickHand=quickBinding>32 ? (quickBinding<=34 ? 1u:0u) :
        (quickBinding>=1 && quickBinding<=16 ? 0u:1u);
    const auto& quickController=snapshot.controllers[quickHand];
    const bool quickActive=gameplay && VrImmersive() && snapshot.head_pose.valid &&
        quickController.connected && (quickController.grip_pose.valid || quickController.aim_pose.valid);
    const bool clickOpensMap=StickClickOpensMap(settings);
    const bool mapActive=clickOpensMap && (gameplay || morph_ball) && quickController.connected;
    const auto quickAction=g_quickStick.Update(quickActive || mapActive,quickPressed,NowSeconds());
    if (!quickActive || clickOpensMap) g_quickOpen=false;
    if (quickAction==QuickPanel::StickAction::SetHeight) {
        g_quickOpen=false;
        if (quickActive) {
            OpenXRRequestHeightCalibration();
            PortLog::Write("[quick-panel] height set by one-second stick hold\n");
        }
    } else if (quickAction==QuickPanel::StickAction::Tap && clickOpensMap) {
        g_quickMapUntil=NowSeconds()+.65;
        PortLog::Write("[vr] map by stick click\n");
    } else if (quickAction==QuickPanel::StickAction::Tap) {
        g_quickOpen=!g_quickOpen;
        PortLog::Write("[quick-panel] %s by stick release\n",g_quickOpen ? "opened":"closed");
    }
    const bool wristActive = mgr && VrQuickPanelUpdate(*mgr, g_quickOpen);
    const bool panelWasOpen = wristActive;
    if (wristActive) snapshot.controllers[1].thumbstick_click = false;
    const auto& touchHand = snapshot.controllers[1u - weapon_hand];
    const bool pointing = QuickPanel::FingerReady(touchHand);
    const bool tracked = touchHand.connected && touchHand.grip_pose.valid &&
                         snapshot.controllers[weapon_hand].connected &&
                         snapshot.controllers[weapon_hand].aim_pose.valid;
    const int wristHover = wristActive && tracked && mgr ? VrQuickPanelHover(*mgr) : -1;
    const int selected = g_wrist.Update(wristActive && tracked, pointing, wristHover,
        WristVisor::SlotMask(wristOwned) | (1u << QuickPanel::MapSlot) | (1u << QuickPanel::PauseSlot),
        mgr && (wristHover >= QuickPanel::MapSlot || VisorPressAccepted(*mgr, *mgr->GetPlayer(), true)));
    g_wristHover = wristHover;
    if (!gameplay) { g_wristRequests.Reset(); g_quickPauseUntil = 0; }
    if (!gameplay && !morph_ball) g_quickMapUntil = 0;
    if (selected == QuickPanel::MapSlot) g_quickMapUntil = NowSeconds() + .65;
    else if (selected == QuickPanel::PauseSlot) g_quickPauseUntil = NowSeconds() + .65;
    else if (selected >= 0) g_wristRequests.Submit(WristVisor::VisorForSlot[selected], NowSeconds());
    if (selected >= 0) {
        PortLog::Write("[quick-panel] selected slot %d\n",selected);
        g_quickOpen = false;
    }
    // Contact owns the pointing hand, including explicitly mapped grip actions.
    if (wristActive && pointing && wristHover >= 0) {
        auto& hand = snapshot.controllers[1u - weapon_hand];
        hand.squeeze_click = false;
        hand.squeeze_value = hand.squeeze_force = hand.trackpad_force = 0.f;
        hand.primary = hand.trigger_click = false;
        hand.trigger_value = 0.f;
    }
    const uint32_t visor_hand = settings.custom_layout_enabled ? settings.custom_visor_hand : weapon_hand == 1 ? 0u : 1u; // PrimedGun's D-pad hand: the off hand
    OpenXRControllerState left = snapshot.controllers[0];
    OpenXRControllerState right = snapshot.controllers[1];
    const OpenXRControllerState& weapon = snapshot.controllers[weapon_hand];
    g_ball_jump.store(static_cast<uint8_t>(settings.ball_jump), std::memory_order_relaxed);
    // The Morph Ball jump's flick (vr_ball_jump.h): the weapon hand's controller snapped up, in
    // Morph Ball only, and not while the VR menu has the controllers. It asks the game for one
    // Spring Ball, the request the port's own gyro flick makes.
    {
        BallJump::Sample sample;
        sample.armed = BallJump::UsesFlick(settings.ball_jump) && morph_ball && !snapshot.withheld;
        sample.valid = weapon.connected && weapon.velocity_valid && (weapon.aim_pose.valid || weapon.grip_pose.valid);
        sample.orientation = weapon.aim_pose.valid ? weapon.aim_pose.orientation : weapon.grip_pose.orientation;
        sample.linear_velocity = weapon.linear_velocity;
        sample.angular_velocity = weapon.angular_velocity;
        if (g_flick.Update(sample)) {
            PortDebug::RequestSpringBall(); // stands BallJump::kRequestSeconds
            PortLog::Write("[vr] morph ball flick: pitch %.1f rad/s, rise %.2f m/s\n",
                           BallJump::PitchUpRate(sample.orientation, sample.angular_velocity),
                           sample.linear_velocity[1]);
        }
    }

    // The visor gesture, in gameplay only (PrimedGun: first person, unmorphed).
    VisorDpad::Output visor;
    {
        const OpenXRControllerState& hand = snapshot.controllers[visor_hand];
        const auto& gesture = settings.custom_layout_enabled && settings.custom_gesture_hand != 0
            ? snapshot.controllers[settings.custom_gesture_hand == 2 ? 1 : 0] : hand;
        VisorDpad::Input in;
        in.armed = settings.xr_dpad_enabled && gameplay && hand.connected && gesture.connected && gesture.aim_pose.valid &&
                   snapshot.head_pose.valid;
        in.near_head = in.armed && VisorDpad::HandNearHead(gesture.aim_pose.position, snapshot.head_pose.position,
                                                           settings.xr_dpad_head_radius,
                                                           settings.xr_dpad_head_y_below);
        in.stick_x = hand.thumbstick_x;
        in.stick_y = hand.thumbstick_y;
        in.deadzone = VisorDpad::EffectiveDeadzone(settings.xr_dpad_deadzone);
        in.accepting = visor_press_accepted;
        in.now = NowSeconds();
        if (settings.custom_layout_enabled) {
            const bool holdMode = settings.custom_visor_mode == 1;
            const bool held = ControllerLayout::Pressed(snapshot.controllers, settings.custom_visor_hold, ControllerLayout::Thresholds(settings));
            in.armed = gameplay && hand.connected && settings.custom_visor_mode != 2 &&
                       (holdMode ? held : (gesture.connected && settings.xr_dpad_enabled && gesture.aim_pose.valid && snapshot.head_pose.valid));
            if (holdMode) {
                in.near_head = held;
                if (!held) g_visor.Reset();
            }
        }
        if (wristHover >= 0 && pointing) { in.armed = false; g_visor.Reset(); }
        if (panelWasOpen) { in.armed = false; g_visor.Reset(); }
        visor = g_visor.Update(in);

        // The quick scan (vr_quick_scan.h): the gesture hand's trigger, which is the lock control,
        // pressed at the head. Its own way of picking the Scan Visor, so not with the custom
        // layout's visor modes that leave the head out of it.
        const bool custom = settings.custom_layout_enabled;
        const OpenXRControllerState& lock_hand = snapshot.controllers[1u - weapon_hand];
        quick_scan.available = quick_scan.available && in.armed && (!custom || settings.custom_visor_mode == 0);
        quick_scan.at_head = visor.zone;
        quick_scan.trigger =
            custom ? ControllerLayout::Pressed(snapshot.controllers, settings.custom_lock, ControllerLayout::Thresholds(settings))
                   : (Pressed(lock_hand.trigger_value) || lock_hand.trigger_click);
        quick_scan.stick = std::hypot(hand.thumbstick_x, hand.thumbstick_y);
        quick_scan.now = in.now;
        const bool was_scanning = g_quick_scan_out.active;
        g_quick_scan_out = g_quick_scan.Update(quick_scan);
        if (g_quick_scan_out.active != was_scanning) {
            PortLog::Write("[vr] quick scan %s\n", was_scanning ? "over" : "started");
        }
        if (g_quick_scan_out.owns_stick) {
            visor.direction = visor.held = VisorDpad::Dir::None;
        }
    }
    // While a scan's text is up, the A button (a custom layout's Confirm) turns it, as it does in
    // the menus and as the game's own A prompt says (vr_scan_text.h).
    const bool confirm_locks = settings.custom_layout_enabled && settings.custom_confirm == settings.custom_lock;
    const ScanText::Output text = g_scan_text.Update(
        scan_text && !confirm_locks,
        settings.custom_layout_enabled
            ? ControllerLayout::Pressed(snapshot.controllers, settings.custom_confirm, ControllerLayout::Thresholds(settings))
            : snapshot.controllers[1].primary);
    if (text.held_back && !settings.custom_layout_enabled) {
        right.primary = false;
    }
    // The jump's button, not while it is still the menu's or the box's Confirm (vr_jump_control.h).
    {
        bool& button = (weapon_hand == 1 ? right : left).primary;
        if (!g_jump_gate.Update(gameplay, button) && gameplay && !settings.custom_layout_enabled) {
            button = false;
        }
    }
    // The lock-on dodge's flick (vr_dodge_flick.h): the off hand's controller snapped any way while
    // locked on; the stick picks the side. Not while the VR menu has the controllers, the visor
    // gesture has that hand or the quick panel is open.
    {
        if (g_dodge_until != 0.0 && NowSeconds() > g_dodge_until) {
            g_dodge_until = 0.0;
            PortLog::Write("[vr] dodge flick not used: the stick was not to a side, or she was not on the ground\n");
        }
        const OpenXRControllerState& hand = snapshot.controllers[1u - weapon_hand];
        DodgeFlick::Sample sample;
        sample.armed = settings.dodge_flick && can_dodge && !snapshot.withheld && !visor.zone && !panelWasOpen &&
                       !g_quick_scan_out.active;
        sample.valid = hand.connected && hand.velocity_valid && (hand.aim_pose.valid || hand.grip_pose.valid);
        sample.now = NowSeconds();
        sample.aim = hand.aim_pose.valid ? hand.aim_pose.orientation : hand.grip_pose.orientation;
        sample.angular_velocity = hand.angular_velocity;
        if (g_dodge.Update(sample)) {
            VrRequestDodgeFlick();
            PortLog::Write("[vr] dodge flick: %.1f rad/s, stick %.2f %.2f\n", DodgeFlick::TurnRate(sample),
                           hand.thumbstick_x, hand.thumbstick_y);
        } else if (g_dodge.Miss() != 0.0f) {
            PortLog::Write("[vr] no dodge: the controller turned at %.1f rad/s, a flick is %.1f\n",
                           g_dodge.Miss(), DodgeFlick::kTurnRate);
        }
    }
    // The snap turn, on the look stick before the visor gesture takes it:
    // PrimedGun keeps a flick made at the head from counting afterwards.
    {
        const uint32_t look_hand = settings.custom_layout_enabled ? settings.custom_look_hand : settings.directional_movement_use_right_stick ? 0u : 1u;
        const OpenXRControllerState& hand = snapshot.controllers[look_hand];
        SnapTurn::Input in;
        in.enabled = settings.snap_turn_enabled && !(settings.custom_layout_enabled && settings.custom_disable_turn);
        in.connected = hand.connected;
        in.stick_x = hand.thumbstick_x;
        in.near_head = (look_hand == visor_hand && visor.zone) ||
                       (!settings.custom_layout_enabled && settings.xr_dpad_enabled && hand.aim_pose.valid && snapshot.head_pose.valid &&
                        VisorDpad::HandNearHead(hand.aim_pose.position, snapshot.head_pose.position,
                                                settings.xr_dpad_head_radius, settings.xr_dpad_head_y_below));
        in.accepting = gameplay && !visor_changing;
        in.degrees = settings.snap_turn_degrees;
        in.now = NowSeconds();
        const float turn = g_snap.Update(in);
        if (turn != 0.0f) {
            g_snap_pending = turn;
        } else if (!gameplay) {
            g_snap_pending = 0.0f;
        }
    }
    // Directional movement: the move stick read along its controller's heading
    // (or the head's), for the ticks' CPlayer::ComputeMovement. In an orbit
    // lock the stick is the game's orbit strafe, as PrimedGun stood down while
    // the lock was held on a target, and in a grapple the swing's. Custom layouts reserve only the visor
    // selector stick, independently of which controller is beside the head.
    {
        const OpenXRControllerState& hand = settings.directional_movement_use_right_stick ? right : left;
        const OpenXRPoseState& pose =
            settings.directional_movement_use_hmd_direction ? snapshot.head_pose : hand.aim_pose;
        g_move = {};
        g_move.owns = settings.directional_movement_enabled && gameplay && !orbit && !grapple && hand.connected &&
                      pose.valid;
        if (g_move.owns) {
            g_move.heading = DirectionalMove::Heading(pose.orientation);
            if (!visor.zone || (settings.custom_layout_enabled && settings.custom_move_hand != settings.custom_visor_hand)) {
                g_move.wish = DirectionalMove::FromStick(g_move.heading, hand.thumbstick_x, hand.thumbstick_y,
                                                         settings.directional_movement_deadzone);
            }
            g_move.speed = settings.directional_movement_speed;
            g_move.accel = settings.directional_movement_accel;
            g_move.air_accel = settings.directional_movement_air_accel;
        }
    }
    // During selection the visor stick is the D-pad's alone: no walking,
    // strafing, turning or jumping from it.
    if (visor.zone) {
        OpenXRControllerState& hand = visor_hand == 0 ? left : right;
        hand.thumbstick_x = 0.0f;
        hand.thumbstick_y = 0.0f;
    }

    PADStatus pad{};
    pad.err = PAD_ERR_NONE;
    float turnSpeedScale = 1.0f;
    if (gameplay) {
        g_exit_hold.Reset();
        turnSpeedScale = ApplyGameplay(left, right, weapon_hand, orbit, grapple, grips_ready, settings,
                                       snapshot.interaction_profiles, pad);
    } else {
        ApplyClassic(left, right, weapon_hand, morph_ball, settings, snapshot.interaction_profiles, pad);
        // The click that opens the map closes it, as Z does on the GameCube pad.
        if (clickOpensMap && quickPressed && mgr != nullptr && mgr->GetInMapScreen()) {
            pad.button |= PAD_TRIGGER_Z;
        }
        const bool exit_legend = mgr == nullptr && g_exit_legend;
        const ExitHold::Output exit =
            g_exit_hold.Update(exit_legend, (pad.button & PAD_BUTTON_B) != 0, NowSeconds());
        if (exit.back) {
            pad.button |= PAD_BUTTON_B;
        } else {
            pad.button &= ~PAD_BUTTON_B;
            pad.analogB = 0;
        }
        if (exit.exit) pad.button |= PAD_TRIGGER_Z;
    }
    if (gameplay && text.held_back && settings.custom_layout_enabled) {
        // The controls Confirm shares its button with, while the text has the press.
        const auto shares = [&](int binding) { return binding == settings.custom_confirm; };
        if (shares(settings.custom_jump) || shares(settings.custom_jump_extra)) {
            pad.button &= ~PAD_BUTTON_B;
            pad.analogB = 0;
        }
        if (shares(settings.custom_morph)) pad.button &= ~PAD_BUTTON_X;
        if (shares(settings.custom_missile)) pad.button &= ~PAD_BUTTON_Y;
        if (shares(settings.custom_pause)) pad.button &= ~PAD_BUTTON_START;
        if (shares(settings.custom_map)) pad.button &= ~PAD_TRIGGER_Z;
        if (shares(settings.custom_shoot)) {
            pad.button &= ~PAD_BUTTON_A;
            pad.analogA = 0;
        }
    }
    if (gameplay && text.confirm) {
        pad.button |= PAD_BUTTON_A;
        pad.analogA = kTriggerFull;
    }
    // The quick scan locks for the player: the trigger only keeps it going.
    if (gameplay && g_quick_scan_out.active) {
        pad.button &= ~PAD_TRIGGER_L;
        pad.triggerLeft = 0;
        if (g_quick_scan_out.lock) {
            pad.button |= PAD_TRIGGER_L;
            pad.triggerLeft = kTriggerFull;
        }
    }
    // The beam wheel owns the weapon hand's B while it is held; the orbit lock
    // keeps its L (the game does the locking) and the pad's C-stick is free.
    const bool beamHeld = settings.custom_layout_enabled
        ? ControllerLayout::Pressed(snapshot.controllers, settings.custom_beam, ControllerLayout::Thresholds(settings)) : weapon.secondary;
    UpdateWeaponWheel(weapon, gameplay && beamHeld, gameplay, pad);
    pad.button |= DpadButton(visor.held);
    if (settings.custom_layout_enabled) {
        const auto bound = [&](int binding) { return ControllerLayout::Pressed(snapshot.controllers, binding, ControllerLayout::Thresholds(settings)); };
        if (bound(settings.custom_visor_up)) pad.button |= PAD_BUTTON_UP;
        if (bound(settings.custom_visor_down)) pad.button |= PAD_BUTTON_DOWN;
        if (bound(settings.custom_visor_left)) pad.button |= PAD_BUTTON_LEFT;
        if (bound(settings.custom_visor_right)) pad.button |= PAD_BUTTON_RIGHT;
    }
    // A quick-action overlay must never lock the game if its graphics or tracking
    // are unavailable. Only a finger contacting a button consumes off-hand input.
    if ((gameplay || morph_ball) && NowSeconds() < g_quickMapUntil) pad.button |= PAD_TRIGGER_Z;
    if (gameplay && NowSeconds() < g_quickPauseUntil) pad.button |= PAD_BUTTON_START;
    // A console press (MP_CONSOLE: the shader tour, desk tests) on top of the controllers': the
    // write below replaces the console's own (a Quest on a desk reports its hands as controllers).
    PADStatus console;
    if (PortConsoleHeldPad(console)) {
        pad.button |= console.button;
        const auto axis = [](s8& mine, s8 theirs) { if (theirs != 0) mine = theirs; };
        axis(pad.stickX, console.stickX);
        axis(pad.stickY, console.stickY);
        axis(pad.substickX, console.substickX);
        axis(pad.substickY, console.substickY);
        pad.triggerLeft = std::max(pad.triggerLeft, console.triggerLeft);
        pad.triggerRight = std::max(pad.triggerRight, console.triggerRight);
    }
    PADSetVirtualExclusive(0, settings.custom_layout_enabled);
    PADSetVirtualStatus(0, &pad);

    std::lock_guard lock(g_mutex);
    g_state.active = true;
    g_state.gameplay = gameplay;
    g_state.orbit_lock = orbit;
    g_state.smooth_turn_speed_scale = turnSpeedScale;
    g_state.weapon_panel = g_wheel.open;
    g_state.weapon_selected = static_cast<int>(g_wheel.selected);
    g_state.weapon_hand = weapon_hand;
    g_state.wrist_visible = wristActive && g_quickOpen;
    g_state.wrist_hover = wristHover;
    g_state.wrist_owned = wristOwned;
    g_state.visor_zone = visor.zone;
    g_state.visor_direction = static_cast<int>(visor.direction);
    g_state.move_owned = g_move.owns;
    g_state.move_moving = g_move.wish.moving;
    g_state.move_heading_degrees =
        g_move.owns ? std::atan2(g_move.heading[0], g_move.heading[1]) * (180.0f / 3.14159265358979f) : 0.0f;
}

int VrTakeWristVisorRequest() noexcept { return g_wristRequests.Take(NowSeconds()); }

int VrQuickScanVisor() noexcept { return g_quick_scan_out.visor; }

bool VrQuickScanActive() noexcept { return g_quick_scan_out.active; }

bool VrScanTutorialText(const CStateManager& mgr, uint32_t stringTable, const wchar_t* text, std::wstring& out) {
    out.clear();
    const ScanTutorial::Message message = ScanTutorial::MessageFor(stringTable);
    if (message == ScanTutorial::Message::None || !VrPadOwnsPort0() || PortDebug::OriginalExperience() ||
        !ScanTutorial::InEnglish(message, text)) {
        return false;
    }
    ScanTutorial::Now now;
    now.combat = mgr.GetPlayerState()->GetTransitioningVisor() == CPlayerState::kPV_Combat;
    now.quick_scan = g_quick_scan_out.active;
    now.shot_leaves = !PortDebug::ScanShoot();
    now.scanned = NowSeconds() - g_scan_text_at < ScanTutorial::kScannedSeconds;
    const bool pointless = ScanTutorial::Pointless(message, now);
    if (!pointless) {
        const std::wstring words = ScanTutorial::Text(message, NamedControls(), now);
        if (words.empty()) {
            return false;
        }
        out = L"&just=center;" + words;
    }
    const std::string line(out.begin(), out.end()); // plain English
    PortLog::Write("[vr] tutorial message %08X: %s\n", stringTable, pointless ? "left out" : line.c_str());
    return true;
}

bool VrHasHints(uint32_t stringTable) noexcept { return HintText::HasEntries(stringTable); }

bool VrWordsHints() noexcept { return VrPadOwnsPort0() && !PortDebug::OriginalExperience(); }

void VrSetExitLegend(bool shown) noexcept { g_exit_legend = shown; }

std::wstring VrBackTag() {
    if (!VrPadOwnsPort0() || !PortPrompts::HasIcons()) return {};
    const ControlNames::Controls controls = NamedControls();
    if (!ControlNames::OnController(controls.back, controls.labels) ||
        PromptIcons::IconOf(controls.back, controls.labels).empty()) {
        return {};
    }
    return PromptIcons::TextTag(controls.back, controls.labels);
}

std::string VrPromptIcon(const PortPrompts::PromptPicture& shown) {
    const ControlNames::Controls controls = NamedControls();
    const int control = HintText::MenuControl(HintPicture(shown), controls);
    return ControlNames::OnController(control, controls.labels) ? PromptIcons::IconOf(control, controls.labels)
                                                                : std::string();
}

const wchar_t* VrHintText(uint32_t stringTable, int index, const wchar_t* text, bool english) {
    const HintText::Entry* const entry = HintText::Find(stringTable, index);
    if (entry == nullptr || text == nullptr || !VrWordsHints()) {
        return text;
    }
    std::wstring words = HintText::Rewrite(text, entry->about, NamedControls(), HintPicture, english);
    if (words.empty()) {
        return text;
    }
    // A set's elements stay in place. It holds each message once for every way to say it.
    static std::mutex mutex;
    static std::unordered_set<std::wstring> said;
    std::lock_guard lock(mutex);
    const auto [found, fresh] = said.insert(std::move(words));
    if (fresh) {
        std::string line;
        for (const wchar_t c : found->substr(0, 160)) {
            line += c >= L' ' && c < 0x7f ? static_cast<char>(c) : ' ';
        }
        PortLog::Write("[vr] hint %08X[%d]: %s\n", stringTable, index, line.c_str());
    }
    return found->c_str();
}

void VrRequestDodgeFlick() noexcept { g_dodge_until = NowSeconds() + DodgeFlick::kRequestSeconds; }

bool VrTakeDodgeFlick() noexcept {
    if (NowSeconds() > g_dodge_until) {
        return false;
    }
    g_dodge_until = 0.0;
    return true;
}

void VrNoteInGameMenu(bool open) noexcept { g_in_game_menu = open; }

float VrTakeSnapTurn() noexcept {
    const float turn = g_snap_pending;
    g_snap_pending = 0.0f;
    return turn;
}

VrMove VrDirectionalMove(float flatSpeed, bool onGround, float dt, uint32_t tick) noexcept {
    // The ramp carries on from the tick before, or within a tick (a grapple's
    // jump-off computes the movement twice); after any gap it starts again
    // from the speed she has, as PrimedGun's did whenever it stood down.
    if (!g_move_ramp_ticked || (tick != g_move_ramp_tick && tick != g_move_ramp_tick + 1)) {
        g_move_ramp.Reset();
    }
    g_move_ramp_ticked = true;
    g_move_ramp_tick = tick;

    VrMove move;
    move.owns = g_move.owns;
    if (!g_move.owns || !g_move.wish.moving) {
        g_move_ramp.Reset();
        return move;
    }
    const float speed = g_move_ramp.Step(flatSpeed, g_move.speed * g_move.wish.push,
                                         onGround ? g_move.accel : g_move.air_accel, dt);
    move.moving = true;
    move.right = g_move.wish.right * speed;
    move.forward = g_move.wish.forward * speed;
    return move;
}

VrPadState GetVrPadState() noexcept {
    std::lock_guard lock(g_mutex);
    return g_state;
}

// The motor claim is the port claim: VrPadUpdate sets it when the controllers
// take port 0 and clears it with PADClearVirtualStatus when they let go.
bool VrCustomLayoutActive() noexcept { return g_custom_layout.load(std::memory_order_relaxed); }

bool VrPadOwnsPort0() noexcept { return g_owns_motor.load(std::memory_order_relaxed); }

bool VrSpringBallEnabled(bool flatSetting) noexcept {
    if (!VrPadOwnsPort0()) {
        return flatSetting;
    }
    return static_cast<BallJump::Mode>(g_ball_jump.load(std::memory_order_relaxed)) != BallJump::Mode::None;
}

} // namespace PortVr
