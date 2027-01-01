// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun's in-headset settings menu, header-only so the tests can check it
// without a headset or the game. platform/vr/vr_menu.cpp drives it on the game
// thread; the XR pacing thread places it and aims the pointer at it
// (openxr_input.cpp).
//
// The image is PrimedGun's own (Source/Core/VideoCommon/VR/
// PrimedGunOverlayCommon.h, BuildMenuPixels): a 1024x512 canvas rasterised on
// the CPU with a 5x7 bitmap font and solid rectangles that replace what is
// under them, alpha included. The colours are PrimedGun's constants unchanged.
// A uint32 written on a little-endian machine is the bytes R, G, B, A of an
// RGBA8 image, which is how PrimedGun uploaded it, so 0xE0FFB030 shows as
// #30B0FF at 224/255. Below the canvas the image carries the pointer's sprites
// (the laser and its hit dot), so the one panel swapchain feeds the menu's
// three quad layers.
//
// The behaviour is PrimedGun's UpdateVrMenu, AdjustVrMenuSetting and
// ActivateVrMenuSelection (Source/Core/Core/PrimedGun/NativeRuntime.cpp):
// - The row under the laser is the selected one.
// - A click on a numeric row's value box steps it down (left half) or up
//   (right half). A click anywhere else on a row toggles, cycles or runs it.
// - Resets, EXIT GAME and the save-state actions take a second click within
//   six seconds. PrimedGun counted that in 60 Hz frames; here it is seconds.
//
// Departures from PrimedGun:
// - The paged tabs turn pages with PREVIOUS and NEXT buttons under the rows,
//   where PrimedGun had a PAGE row at the top of the list.
// - Two tabs of the port's own join PrimedGun's six: CONFIG, next to LAYOUT,
//   holds the headset renderer's settings, and DEBUG, last, the F1 overlay's
//   cheats, audio and log switches with live readouts, then on its next pages
//   the rest of the overlay's cheats and its Teleport block. To fit eight,
//   each tab is as wide as its label.
// - The game's frame rate shows beside the title on every tab, and next to it RECENTER, which
//   PrimedGun left to the headset. It counts down three seconds first, for the player to look
//   ahead in, and the menu may be closed meanwhile.

#pragma once

#include "port_suit_choices.h"
#include "vr/openxr_screen_math.h"
#include "vr/vr_recenter.h"
#include "vr/vr_settings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace PortVr::VrMenu {

// --- The image ---

inline constexpr int kWidth = 1024;
inline constexpr int kMenuHeight = 512;
// The sprite strip sits eight rows below the canvas, so the menu layer's
// filtering never samples it at its bottom edge.
inline constexpr int kImageHeight = 560;

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

// PrimedGun's laser texture was a 32x30 image whose first column is filled,
// shown 1 texel wide. Here it is a filled 4x32 block whose middle 2x30 is
// shown, so the layer's filtering finds the laser's colour on every side.
inline constexpr Rect kLaserBlock{0, 520, 4, 32};
inline constexpr Rect kLaserRect{1, 521, 2, 30};
// The hit dot: PrimedGun's circle in a 24x24 square.
inline constexpr Rect kDotRect{12, 524, 24, 24};
inline constexpr uint32_t kPointerColor = 0xE080D8FFu;

using Pixels = std::vector<uint32_t>;

inline std::array<uint8_t, 7> Glyph(char ch) {
    // The bitmap alphabet is uppercase; accept ordinary sentence-case help too.
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    switch (ch) {
    case 'A': return {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
    case 'B': return {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E};
    case 'C': return {0x0F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0F};
    case 'D': return {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E};
    case 'E': return {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F};
    case 'F': return {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10};
    case 'G': return {0x0F, 0x10, 0x10, 0x13, 0x11, 0x11, 0x0F};
    case 'H': return {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
    case 'I': return {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F};
    case 'J': return {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E};
    case 'K': return {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11};
    case 'L': return {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F};
    case 'M': return {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11};
    case 'N': return {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11};
    case 'O': return {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
    case 'P': return {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10};
    case 'Q': return {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D};
    case 'R': return {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11};
    case 'S': return {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E};
    case 'T': return {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};
    case 'U': return {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
    case 'V': return {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04};
    case 'W': return {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11};
    case 'X': return {0x11, 0x0A, 0x04, 0x04, 0x04, 0x0A, 0x11};
    case 'Y': return {0x11, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04};
    case 'Z': return {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F};
    case '0': return {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E};
    case '1': return {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E};
    case '2': return {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F};
    case '3': return {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E};
    case '4': return {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02};
    case '5': return {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E};
    case '6': return {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E};
    case '7': return {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08};
    case '8': return {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E};
    case '9': return {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E};
    case '.': return {0, 0, 0, 0, 0, 0x0C, 0x0C};
    case '-': return {0, 0, 0, 0x1F, 0, 0, 0};
    case '+': return {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0};
    case ':': return {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00};
    case '/': return {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10};
    default: return {};
    }
}

// Writes `color` over the rectangle, clipped to width x height; `width` is
// also the image's row length.
inline void FillRect(Pixels& pixels, int width, int height, int x, int y, int w, int h, uint32_t color) {
    const int x0 = std::clamp(x, 0, width);
    const int y0 = std::clamp(y, 0, height);
    const int x1 = std::clamp(x + w, 0, width);
    const int y1 = std::clamp(y + h, 0, height);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            pixels[static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px)] = color;
        }
    }
}

// Every character advances six cells, the ones the font lacks (space, '?')
// drawing nothing, as in PrimedGun.
inline int TextWidth(const char* text, int scale) {
    const int chars = static_cast<int>(std::strlen(text));
    return chars > 0 ? ((chars * 6) - 1) * scale : 0;
}

inline void DrawString(Pixels& pixels, int width, int height, const char* text, int x, int y, int scale,
                       uint32_t color) {
    int cursor = x;
    for (const char* p = text; *p; ++p) {
        const auto rows = Glyph(*p);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if ((rows[static_cast<size_t>(row)] & (1u << (4 - col))) != 0) {
                    FillRect(pixels, width, height, cursor + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        cursor += 6 * scale;
    }
}

// PrimedGun's FloatText: any precision but 1 and 3 prints two decimals, so
// the culling cone reads "115.00".
inline std::string FloatText(float value, int precision) {
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), precision == 3 ? "%.3f" : precision == 1 ? "%.1f" : "%.2f",
                  static_cast<double>(value));
    return buffer;
}

// --- The menu's state ---

// In the strip's order: PrimedGun's six, with the port's CONFIG next to LAYOUT
// and its DEBUG last.
enum Tab : uint32_t {
    kLayoutTab = 0,
    kPortConfigTab = 1,
    kCalibrationTab = 2,
    kControlTab = 3,
    kMovementTab = 4,
    kTexturesTab = 5,
    kStatesTab = 6,
    kDebugTab = 7,
};
inline constexpr uint32_t kTabCount = 8;
inline constexpr std::array<const char*, kTabCount> kTabLabels = {
    "LAYOUT", "CONFIG", "CALIBRATION", "CONTROL", "MOVEMENT", "TEXTURES", "STATES", "DEBUG"};
inline constexpr uint32_t kCalibrationFirstPageItems = 12;
inline constexpr uint32_t kCalibrationTotalItems = 35;
// PrimedGun: HELMET DISTANCE and HELMET SIZE, shown after VISOR HELMET on the first page, numbered
// after the last page's rows.
inline constexpr uint32_t kCalibrationHelmetShownAt = 8;
inline constexpr uint32_t kCalibrationHelmetDistanceIndex = 35;
inline constexpr uint32_t kCalibrationHelmetSizeIndex = 36;
inline constexpr uint32_t kCalibrationAddedItems = 2;
inline constexpr uint32_t kControlFirstPageItems = 8;
inline constexpr uint32_t kControlTotalItems = 16;
// PrimedGun: MORPH BALL JUMP, LOCK-ON DODGE FLICK and RIGHT STICK CLICK, shown after JUMP on the
// first page, numbered after PrimedGun's sixteen.
inline constexpr uint32_t kControlBallJumpShownAt = 6;
inline constexpr uint32_t kControlBallJumpIndex = 16;
inline constexpr uint32_t kControlDodgeFlickIndex = 17;
inline constexpr uint32_t kControlStickClickIndex = 18;
inline constexpr uint32_t kControlAddedItems = 3;
// The most rows a page of the port's tabs holds, as PrimedGun's longest page.
inline constexpr uint32_t kRowsPerPage = 12;
// PREVIOUS (left) and NEXT (right), under the longest list and clear of the
// bottom bar, the page number between them.
inline constexpr int kPageButtonY = 458;
inline constexpr int kPageButtonWidth = 220;
inline constexpr int kPageButtonHeight = 28;
inline constexpr int kPreviousButtonX = 52;
inline constexpr int kNextButtonX = 52 + 920 - kPageButtonWidth; // right-aligned with the rows
// Where the frame rate starts, beside the title.
inline constexpr int kFpsX = 488;
// RECENTER and EXIT GAME, on the title row of every tab.
inline constexpr int kTitleButtonY = 26;
inline constexpr int kRecenterButtonX = 576;
inline constexpr int kRecenterButtonWidth = 164;
inline constexpr int kExitButtonX = 752;
inline constexpr int kExitButtonWidth = 220;
inline constexpr uint32_t kMovementItems = 12;
inline constexpr uint32_t kCannonSlotCount = 6; // DEFAULT, SLOT 1-4, CUSTOM
inline constexpr uint32_t kStateActionRows = 4;
// PortSaveState's slots 1..8 (PrimedGun's Dolphin had ten).
inline constexpr uint32_t kStateSlotCount = 8;

// The tab strip spans PrimedGun's (x 22 to 1002, y 64 to 102). With eight tabs
// they no longer fit at PrimedGun's 150 pixels each, so each is as wide as its
// label plus a margin, the strip centred.
inline constexpr int kTabStripLeft = 22;
inline constexpr int kTabStripRight = 1002;
inline constexpr int kTabTop = 64;
inline constexpr int kTabHeight = 38;
inline constexpr int kTabGap = 8;
inline constexpr int kTabPadding = 12;

constexpr int LabelWidth(const char* text) {
    int chars = 0;
    while (text[chars] != '\0') {
        ++chars;
    }
    return chars > 0 ? (chars * 6 - 1) * 2 : 0;
}

constexpr Rect TabRect(uint32_t tab) {
    int total = kTabGap * static_cast<int>(kTabCount - 1);
    for (const char* label : kTabLabels) {
        total += LabelWidth(label) + 2 * kTabPadding;
    }
    int x = kTabStripLeft + (kTabStripRight - kTabStripLeft - total) / 2;
    for (uint32_t i = 0; i < tab; ++i) {
        x += LabelWidth(kTabLabels[i]) + 2 * kTabPadding + kTabGap;
    }
    return {x, kTabTop, LabelWidth(kTabLabels[tab]) + 2 * kTabPadding, kTabHeight};
}
static_assert(TabRect(0).x >= kTabStripLeft && TabRect(kTabCount - 1).x + TabRect(kTabCount - 1).w <= kTabStripRight,
              "the tabs must fit PrimedGun's strip");

// The two-press actions. The resets, EXIT GAME and GRANT EVERYTHING share one
// confirmation, the save states have their own.
enum ResetAction : uint32_t {
    kNoReset = 0,
    kResetAll = 1,
    kResetTargeting = 2,
    kResetCalibration = 3,
    kResetController = 4,
    kResetMovement = 5,
    kExitGame = 6,
    kResetPortConfig = 7,
    kGrantEverything = 8,
    kResetOffhand = 9,
};
enum StateAction : uint32_t {
    kNoStateAction = 0,
    kLoadState = 1,
    kSaveState = 2,
    kLoadNewest = 3,
    kSaveOldest = 4,
};

inline constexpr double kConfirmSeconds = 6.0;     // PrimedGun: 360 frames
inline constexpr double kSavedNoticeSeconds = 3.0; // 180 frames
inline constexpr double kLongPressSeconds = 1.0;   // 60 frames

struct State {
    uint32_t tab = kLayoutTab;
    uint32_t selected = 0;
    uint32_t calibration_page = 0;
    uint32_t control_page = 0;
    uint32_t port_page = 0;
    uint32_t debug_page = 0;
    uint32_t reset_confirm = kNoReset;
    double reset_confirm_until = 0.0;
    uint32_t state_confirm = kNoStateAction;
    double state_confirm_until = 0.0;
    double saved_notice_until = 0.0;
    double recenter_at = 0.0; // RECENTER was clicked: when it happens (TakeRecenter), 0 for never
    int recenter_seconds = 0; // what its button counts (Refresh)
};

// A room (`id` its area index) or a world (`id` its asset id) on DEBUG's
// TELEPORT pages, named as the game names it.
struct TeleportPlace {
    uint32_t id = 0;
    std::string name;
};

// A switch on DEBUG's CHEATS page, or an item on its lists (`on`: Samus has
// it), by the game's own number and name.
struct CheatEntry {
    uint32_t id = 0;
    std::string name;
    bool on = false;
    const char* held = nullptr; // what decides it instead (ORIGINAL EXPERIENCE): takes no click
};

// What the menu shows besides its own state and the VR settings: which
// platform's rows, and the game's and the headset's live values. The game
// thread fills it each frame (vr_menu.cpp); the tests make their own.
struct View {
    int state_slot = 1;          // PortSaveState's selected slot
    bool standalone = false;     // a standalone headset (Quest): its own CONFIG rows
    bool joycons = false;        // Apple Vision Pro: Joy-Cons can play as hand-tracked controllers
    bool foveation_live = false; // this session has density maps: a level applies at once
    bool multiview_available = true; // false on a GPU Aurora keeps on a pass per eye (Adreno 6xx)
    bool in_game = false;        // a game is running (the cheats need one)
    int suit_choice = 0;
    bool invulnerable = false;
    bool streamed_audio = true;
    bool musyx_audio = true;
    bool log_file = false;
    bool quick_resume = true;
    bool skippable_cutscenes = false;        // PortDebug::SkippableCutscenes
    bool skippable_cutscenes_forced = false; // a randomized game holds them on
    bool original_experience = false;        // holds them off
    bool draw_tags = true; // PortDebug::DrawTags
    uint32_t eye_width = 0; // per eye at the chosen render scale; 0 without a session
    uint32_t eye_height = 0;
    float headset_hz = 0.0f;
    float headset_fps = 0.0f; // new frames to the headset per second
    float game_fps = 0.0f;    // frames the game drew per second; 0 while unknown
    uint32_t draws = 0; // GX draws in the game's last frame
    // DEBUG's CHEATS page: the game's own switches, then while a game runs the
    // items to give or take.
    std::vector<CheatEntry> cheats;
    std::vector<CheatEntry> upgrades; // `id` is the inventory's item type
    std::vector<CheatEntry> keys;     // the same: the artifacts, or Echoes' temple keys
    // DEBUG's TELEPORT pages, filled while a game runs: the overlay's room and
    // world pickers, in its order.
    std::vector<TeleportPlace> rooms;      // the current world's (Light Aether's on Echoes)
    std::vector<TeleportPlace> dark_rooms; // Echoes: Dark Aether's
    std::vector<TeleportPlace> worlds;     // the game's worlds that have a name
    std::vector<TeleportPlace> bosses;     // BOSS FIGHTS: `id` is the fight's index (PortBossFight)
    int area = -1;                         // where the player is
    uint32_t world = 0;
    bool dimensions = false;   // Echoes: LIGHT / DARK WORLD and a list per dimension
    bool no_twin_room = false; // the last LIGHT / DARK WORLD found no twin room
};

// What the menu does outside its own state and the settings. The game thread
// implements it (vr_menu.cpp); the tests record the calls.
class Actions {
public:
    virtual ~Actions() = default;
    virtual void CalibrateHeight() {}
    // Writes the settings file now.
    virtual void SaveSettings() = 0;
    // Saves the settings and leaves the game the way closing its window does.
    virtual void ExitGame() = 0;
    // The save-state slot the actions use, 1..kStateSlotCount.
    virtual int StateSlot() const = 0;
    virtual void SelectStateSlot(int slot) = 0;
    virtual void LoadState(int slot) = 0;
    virtual void SaveState(int slot) = 0;
    virtual void LoadNewestState() = 0;
    virtual void SaveOldestState() = 0;
    // Puts the cannon texture slot (0 DEFAULT .. 5 CUSTOM) in place; false if
    // it could not.
    virtual bool ApplyCannonSlot(int slot) = 0;
    // DEBUG: the F1 overlay's cheats, audio and log switches.
    virtual void FullHealth() = 0;
    virtual void GrantEverything() = 0;
    virtual void SetSuit(int choice) {}
    virtual void SetInvulnerable(bool on) = 0;
    virtual void SetStreamedAudio(bool on) = 0;
    virtual void SetMusyxAudio(bool on) = 0;
    virtual void SetLogFile(bool on) = 0;
    virtual void SetDrawTags(bool on) = 0;
    virtual void SetQuickResume(bool on) = 0;
    // Whether every cutscene can be skipped, in the rooms loaded from then on; saved with the
    // game's settings.
    virtual void SetSkippableCutscenes(bool on) = 0;
    // DEBUG's CHEATS page: a switch by its CheatEntry's id; an item given or taken away.
    virtual void SetCheat(uint32_t id, bool on) = 0;
    virtual void SetItem(uint32_t type, bool owned) = 0;
    // DEBUG's TELEPORT pages: the overlay's Teleport block.
    virtual void CycleArea(int direction) = 0;
    virtual void CycleWorld(int direction) = 0;
    virtual void CrossDimension() = 0; // Echoes
    virtual void ReloadRoom() = 0;
    virtual void GoToRoom(uint32_t area) = 0;
    virtual void GoToWorld(uint32_t world) = 0;
    // Warps to a boss's room and starts its fight, also on a save that has beaten it.
    virtual void StartBossFight(uint32_t fight) = 0;
};

// --- The port's tabs ---

// CONFIG: the launcher's Port Config (its VR headset section) and the
// renderer switches the F1 VR tab has, in the launcher's order. Each platform
// gets its own: the Quest's performance, passthrough and Vulkan switches, the
// PC's desktop mirror.
enum class PortItem : uint8_t {
    RenderScale,
    EyeResolution, // readout
    RefreshRate,
    Foveation,
    PerformanceLevel,
    Passthrough,
    WorldScale,
    ImmersiveReplay,
    CinematicBars,
    SkyAtInfinity,
    SpaceWarp,
    ScanZoom,
    MirrorView,
    ScreenDistance,
    ScreenWidth,
    LeanBack,
    Multiview,
    DirectPresent,
    Pipelined,
    DeindexVertices,
    LookToScan,
    CannonTargeting,
    LookToLockOn,
    LookToGrapple,
    LookLockNoCameraTurn,
    WristVisor,
    BeamWheelHighlight,
    RoomScale,
    MessageBoxInView,
    FloatingHud,
    Crosshair,
    MorphBallScreen,
    OffhandArm,
    OffhandX,
    OffhandY,
    OffhandZ,
    OffhandPitch,
    OffhandYaw,
    OffhandRoll,
    OffhandShoulderHeight,

    SkippableCutscenes, // the game's skippable_cutscenes, through View and Actions
    JoyConHandTracking,
    Reset,
};

struct PortList {
    std::array<PortItem, 48> items{};
    uint32_t count = 0;
};

inline PortList PortItems(const View& view) {
    PortList list;
    const auto add = [&list](PortItem item) { list.items[list.count++] = item; };
    add(PortItem::RenderScale);
    add(PortItem::EyeResolution);
    add(PortItem::RefreshRate);
    if (view.standalone) {
        add(PortItem::Foveation);
        add(PortItem::PerformanceLevel);
        add(PortItem::Passthrough);
    }
    add(PortItem::WorldScale);
    add(PortItem::ImmersiveReplay);
    add(PortItem::CinematicBars);
    add(PortItem::SkyAtInfinity);
    add(PortItem::SpaceWarp);
    add(PortItem::ScanZoom);
    if (!view.standalone) {
        add(PortItem::MirrorView);
    }
    add(PortItem::ScreenDistance);
    add(PortItem::ScreenWidth);
    add(PortItem::LeanBack);
    if (view.standalone) {
        add(PortItem::Multiview);
        add(PortItem::DirectPresent);
    }
    add(PortItem::Pipelined);
    add(PortItem::DeindexVertices);
    add(PortItem::LookToScan);
    add(PortItem::CannonTargeting);
    add(PortItem::LookToLockOn);
    add(PortItem::LookToGrapple);
    add(PortItem::LookLockNoCameraTurn);
    add(PortItem::BeamWheelHighlight);
    add(PortItem::RoomScale);
    add(PortItem::MessageBoxInView);
    add(PortItem::FloatingHud);
    add(PortItem::Crosshair);
    add(PortItem::OffhandArm);
    // A game setting like QUICK RESUME, on the last page before the reset (which leaves it alone).
    add(PortItem::SkippableCutscenes);
    add(PortItem::MorphBallScreen);

    if (view.joycons) {
        add(PortItem::JoyConHandTracking);
    }

    add(PortItem::Reset);
    return list;
}

// DEBUG: what of the F1 overlay's Debug tab works in the headset (the cheats,
// the audio, the log and the draw tags), the [xr-diag] switch, and live readouts. The free
// camera and the modding tools need a pad and the desktop and stay in F1.
enum class DebugItem : uint8_t {
    FullHealth,
    GrantEverything,
    Invulnerable,
    StreamedAudio,
    MusyxAudio,
    LogFile,
    XrDiagnostics,
    DrawTags,
    HeadsetRate,   // readout
    HeadsetFrames, // readout
    GameFrames,    // readout
    Draws,         // readout
    QuickResume,
    Suit,
};
inline constexpr uint32_t kDebugItems = 14;

// DEBUG's third page, TELEPORT: the overlay's Teleport block. Its room and
// world pickers are lists here, on the pages after it, which the last rows
// open where the player is: the headset has no keyboard for the filter. The
// last, BOSS FIGHTS, lists the bosses whose fight a row warps to and starts.
enum class TeleportItem : uint8_t {
    PreviousArea,
    NextArea,
    PreviousWorld,
    NextWorld,
    Dimension, // Echoes
    ReloadRoom,
    Worlds,
    Rooms,
    DarkRooms, // Echoes
    Bosses,
};

struct TeleportList {
    std::array<TeleportItem, 10> items{};
    uint32_t count = 0;
};

inline TeleportList TeleportItems(const View& view) {
    TeleportList list;
    const auto add = [&list](TeleportItem item) { list.items[list.count++] = item; };
    add(TeleportItem::PreviousArea);
    add(TeleportItem::NextArea);
    add(TeleportItem::PreviousWorld);
    add(TeleportItem::NextWorld);
    if (view.dimensions) {
        add(TeleportItem::Dimension);
    }
    add(TeleportItem::ReloadRoom);
    add(TeleportItem::Worlds);
    add(TeleportItem::Rooms);
    if (view.dimensions) {
        add(TeleportItem::DarkRooms);
    }
    add(TeleportItem::Bosses);
    return list;
}

// DEBUG's pages: its own rows, CHEATS, TELEPORT, then the lists those two open,
// each kRowsPerPage to a page and from a page of its own.
enum class DebugPageKind : uint8_t {
    Switches,
    Cheats,
    Teleport,
    Upgrades,
    Keys,
    Worlds,
    Rooms,
    DarkRooms,
    Bosses,
};
inline constexpr uint32_t kDebugFirstListPage = 3;
inline constexpr std::array<DebugPageKind, 6> kDebugLists = {DebugPageKind::Upgrades,  DebugPageKind::Keys,
                                                             DebugPageKind::Worlds,    DebugPageKind::Rooms,
                                                             DebugPageKind::DarkRooms, DebugPageKind::Bosses};
// CHEATS' last rows open these.
inline constexpr std::array<DebugPageKind, 2> kItemLists = {DebugPageKind::Upgrades, DebugPageKind::Keys};

struct DebugPage {
    DebugPageKind kind = DebugPageKind::Switches;
    uint32_t first = 0;  // the list's entry on the first row
    uint32_t count = 0;  // the rows
    uint32_t number = 0; // the page within its list
    uint32_t pages = 1;  // the list's pages
};

constexpr bool IsItemList(DebugPageKind list) {
    return list == DebugPageKind::Upgrades || list == DebugPageKind::Keys;
}

inline const std::vector<CheatEntry>& CheatItems(const View& view, DebugPageKind list) {
    return list == DebugPageKind::Keys ? view.keys : view.upgrades;
}

inline const std::vector<TeleportPlace>& TeleportPlaces(const View& view, DebugPageKind list) {
    return list == DebugPageKind::Worlds      ? view.worlds
           : list == DebugPageKind::DarkRooms ? view.dark_rooms
           : list == DebugPageKind::Bosses    ? view.bosses
                                              : view.rooms;
}

inline size_t ListSize(const View& view, DebugPageKind list) {
    return IsItemList(list) ? CheatItems(view, list).size() : TeleportPlaces(view, list).size();
}

inline uint32_t ListPages(size_t entries) {
    return static_cast<uint32_t>((entries + kRowsPerPage - 1) / kRowsPerPage);
}

inline uint32_t DebugPageCount(const View& view) {
    uint32_t pages = kDebugFirstListPage;
    for (const DebugPageKind list : kDebugLists) {
        pages += ListPages(ListSize(view, list));
    }
    return pages;
}

inline DebugPage DebugPageAt(const View& view, uint32_t page) {
    DebugPage at;
    page = std::min(page, DebugPageCount(view) - 1);
    if (page == 0) {
        at.count = kDebugItems;
        return at;
    }
    if (page == 1) {
        at.kind = DebugPageKind::Cheats;
        at.count = static_cast<uint32_t>(view.cheats.size() + kItemLists.size());
        return at;
    }
    at.kind = DebugPageKind::Teleport;
    at.count = TeleportItems(view).count;
    uint32_t start = kDebugFirstListPage;
    for (const DebugPageKind list : kDebugLists) {
        const size_t entries = ListSize(view, list);
        const uint32_t pages = ListPages(entries);
        if (page >= start && page < start + pages) {
            at.kind = list;
            at.number = page - start;
            at.pages = pages;
            at.first = at.number * kRowsPerPage;
            at.count = std::min(kRowsPerPage, static_cast<uint32_t>(entries) - at.first);
            return at;
        }
        start += pages;
    }
    return at;
}

// Whether a list's entry is where the player is (a boss fight never is: it starts again).
inline bool IsHere(const View& view, DebugPageKind list, const TeleportPlace& place) {
    if (list == DebugPageKind::Bosses) {
        return false;
    }
    return list == DebugPageKind::Worlds ? place.id == view.world
                                         : view.area >= 0 && place.id == static_cast<uint32_t>(view.area);
}

// The page of a list that shows where the player is, else its first; the list
// must not be empty.
inline uint32_t DebugListPage(const View& view, DebugPageKind list) {
    uint32_t start = kDebugFirstListPage;
    for (const DebugPageKind kind : kDebugLists) {
        if (kind != list) {
            start += ListPages(ListSize(view, kind));
            continue;
        }
        if (!IsItemList(list)) {
            const std::vector<TeleportPlace>& places = TeleportPlaces(view, list);
            for (size_t i = 0; i < places.size(); ++i) {
                if (IsHere(view, list, places[i])) {
                    return start + static_cast<uint32_t>(i / kRowsPerPage);
                }
            }
        }
        return start;
    }
    return 0;
}

inline constexpr std::array<float, 5> kRefreshRates = {0.0f, 72.0f, 80.0f, 90.0f, 120.0f};
inline constexpr std::array<const char*, 5> kPerformanceLevels = {"boost", "sustained_high", "sustained_low",
                                                                  "power_savings", "default"};
inline constexpr std::array<const char*, 5> kPerformanceLevelTexts = {"BOOST", "SUSTAINED HIGH", "SUSTAINED LOW",
                                                                      "POWER SAVINGS", "DEFAULT"};

inline int RefreshRateIndex(float hz) {
    for (size_t i = 0; i < kRefreshRates.size(); ++i) {
        if (hz == kRefreshRates[i]) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

inline int PerformanceLevelIndex(const std::string& level) {
    for (size_t i = 0; i < kPerformanceLevels.size(); ++i) {
        if (level == kPerformanceLevels[i]) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

// --- Pages and rows ---

// A row's place in its tab's whole list, both pages together (PrimedGun's
// numbering, which its settings and resets are keyed on).
inline int CalibrationActualIndex(const State& s, uint32_t local) {
    if (s.calibration_page == 0 && local >= kCalibrationHelmetShownAt) {
        const uint32_t after = local - kCalibrationHelmetShownAt;
        return static_cast<int>(after < kCalibrationAddedItems ? kCalibrationHelmetDistanceIndex + after
                                                               : local - kCalibrationAddedItems);
    }
    return static_cast<int>(s.calibration_page * kCalibrationFirstPageItems + local);
}

inline int ControlActualIndex(const State& s, uint32_t local) {
    if (s.control_page != 0) {
        return static_cast<int>(kControlFirstPageItems + local);
    }
    if (local < kControlBallJumpShownAt) {
        return static_cast<int>(local);
    }
    const uint32_t after = local - kControlBallJumpShownAt;
    return static_cast<int>(after < kControlAddedItems ? kControlBallJumpIndex + after : local - kControlAddedItems);
}

inline uint32_t PageCount(uint32_t tab, const View& view) {
    switch (tab) {
    case kCalibrationTab:
        return (kCalibrationTotalItems + kCalibrationFirstPageItems - 1) / kCalibrationFirstPageItems;
    case kControlTab:
        return 2;
    case kPortConfigTab:
        return (PortItems(view).count + kRowsPerPage - 1) / kRowsPerPage;
    case kDebugTab:
        return DebugPageCount(view);
    default:
        return 1;
    }
}

// The page a tab shows (0 for the one-page tabs). DEBUG's lists change with
// the world, so its page is kept within them.
inline uint32_t Page(const State& s, const View& view) {
    switch (s.tab) {
    case kCalibrationTab:
        return s.calibration_page;
    case kControlTab:
        return s.control_page;
    case kPortConfigTab:
        return s.port_page;
    case kDebugTab:
        return std::min(s.debug_page, DebugPageCount(view) - 1);
    default:
        return 0;
    }
}

inline PortItem PortItemAt(const State& s, const View& view, uint32_t local) {
    const PortList list = PortItems(view);
    const uint32_t index = std::min(s.port_page * kRowsPerPage + local, list.count - 1);
    return list.items[index];
}

inline uint32_t ItemCount(const State& s, const View& view) {
    switch (s.tab) {
    case kCalibrationTab:
        return s.calibration_page == 0
                   ? kCalibrationFirstPageItems + kCalibrationAddedItems
                   : std::min(kCalibrationFirstPageItems,
                              kCalibrationTotalItems - s.calibration_page * kCalibrationFirstPageItems);
    case kControlTab:
        return s.control_page == 0 ? kControlFirstPageItems + kControlAddedItems
                                   : kControlTotalItems - kControlFirstPageItems;
    case kMovementTab:
        return kMovementItems;
    case kTexturesTab:
        return kCannonSlotCount;
    case kStatesTab:
        return kStateActionRows + kStateSlotCount;
    case kPortConfigTab: {
        const uint32_t count = PortItems(view).count;
        const uint32_t first = s.port_page * kRowsPerPage;
        return first < count ? std::min(kRowsPerPage, count - first) : 0;
    }
    case kDebugTab:
        return DebugPageAt(view, Page(s, view)).count;
    default:
        return 0;
    }
}

// The top of row `index`'s text; the save-state slots sit 18 pixels lower.
inline int RowTextY(uint32_t tab, uint32_t index) {
    int y = 146 + static_cast<int>(index) * 22;
    if (tab == kStatesTab && index >= kStateActionRows) {
        y += 18;
    }
    return y;
}

// The row a texture y falls on: the nearest text top within 13 pixels, as in
// PrimedGun (which measures from the text's top, not the row's middle).
inline int RowFromTextureY(uint32_t tab, float texture_y, uint32_t item_count) {
    int best_index = -1;
    float best_distance = 13.0f;
    for (uint32_t i = 0; i < item_count; ++i) {
        const float distance = std::fabs(texture_y - static_cast<float>(RowTextY(tab, i)));
        if (distance <= best_distance) {
            best_distance = distance;
            best_index = static_cast<int>(i);
        }
    }
    return best_index;
}

// Rows with -/+ in their value box. The port's choices have them too: the
// value box steps through them, a click elsewhere on the row cycles on.
inline bool RowIsNumeric(const State& s, const View& view, uint32_t index) {
    switch (s.tab) {
    case kCalibrationTab: {
        const int actual = CalibrationActualIndex(s, index);
        return (actual >= 1 && actual <= 6) || actual == 10 || (actual >= 12 && actual <= 17) || (actual >= 26 && actual <= 33) ||
               actual == static_cast<int>(kCalibrationHelmetDistanceIndex) ||
               actual == static_cast<int>(kCalibrationHelmetSizeIndex);
    }
    case kControlTab: {
        const int actual = ControlActualIndex(s, index);
        return actual == 3 || actual == 9 || (actual >= 11 && actual <= 14);
    }
    case kMovementTab:
        return (index >= 3 && index <= 7) || index == 9;
    case kPortConfigTab:
        switch (PortItemAt(s, view, index)) {
        case PortItem::RenderScale:
        case PortItem::RefreshRate:
        case PortItem::Foveation:
        case PortItem::PerformanceLevel:
        case PortItem::WorldScale:
        case PortItem::MirrorView:
        case PortItem::ScreenDistance:
        case PortItem::ScreenWidth:
        case PortItem::LeanBack:
        case PortItem::OffhandX:
        case PortItem::OffhandY:
        case PortItem::OffhandZ:
        case PortItem::OffhandPitch:
        case PortItem::OffhandYaw:
        case PortItem::OffhandRoll:
        case PortItem::OffhandShoulderHeight:
            return true;
        default:
            return false;
        }
    default:
        return false;
    }
}

inline const char* RumbleHandText(RumbleHand hand) {
    switch (hand) {
    case RumbleHand::Left:
        return "LEFT";
    case RumbleHand::Right:
        return "RIGHT";
    case RumbleHand::Split:
        return "SPLIT";
    case RumbleHand::Both:
        break;
    }
    return "BOTH";
}

inline const char* MirrorViewText(MirrorView view) {
    switch (view) {
    case MirrorView::Both:
        return "BOTH EYES";
    case MirrorView::Left:
        return "LEFT EYE";
    case MirrorView::Right:
        return "RIGHT EYE";
    case MirrorView::None:
        return "NOTHING";
    case MirrorView::Normal:
        break;
    }
    return "FLAT IMAGE";
}

inline const char* FoveationText(FoveationLevel level) {
    switch (level) {
    case FoveationLevel::Low:
        return "LOW";
    case FoveationLevel::Medium:
        return "MEDIUM";
    case FoveationLevel::High:
        return "HIGH";
    case FoveationLevel::Off:
        break;
    }
    return "OFF";
}

inline const char* OnOff(bool value) { return value ? "ON" : "OFF"; }

// HUD DISTANCE one press further or nearer: by 0.05, and by 0.01 under 0.10, where as much is 13 cm.
inline float NextHudDistance(float value, int direction) {
    const int now = static_cast<int>(std::lround(value * 100.0f));
    const int next = direction < 0 ? (now <= 10 ? now - 1 : std::max(now - 5, 10))
                                   : (now < 10 ? now + 1 : now + 5);
    return std::clamp(static_cast<float>(next) / 100.0f, kHudDistanceMin, 3.0f);
}

// HELMET DISTANCE one press further or nearer: by 0.05 from 0.10 up, by 0.01 down to 0.05 and by
// 0.005 below that, 7 cm.
inline float NextHelmetDistance(float value, int direction) {
    const int now = static_cast<int>(std::lround(value * 1000.0f));
    int next = now;
    if (direction < 0) {
        next = now <= 50 ? now - 5 : now <= 100 ? std::max(now - 10, 50) : std::max(now - 50, 100);
    } else {
        next = now < 50 ? now + 5 : now < 100 ? now + 10 : now + 50;
    }
    return std::clamp(static_cast<float>(next) / 1000.0f, kHelmetDistanceMin, kHelmetDistanceMax);
}

struct Row {
    std::string label;
    std::string value;
};

inline std::string ConfirmText(const State& s, uint32_t action) {
    return s.reset_confirm == action ? "ARE YOU SURE?" : "PRESS";
}

inline std::string Format(const char* format, double value) {
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), format, value);
    return buffer;
}

// Beside the title: the game's frame rate, or nothing while it is unknown.
inline std::string FpsText(const View& view) {
    return view.game_fps > 0.0f ? Format("%.0f FPS", view.game_fps) : std::string();
}

inline Row PortRow(const State& s, const PortVrSettings& v, const View& view, PortItem item) {
    switch (item) {
    case PortItem::RenderScale:
        return {"RENDER SCALE", FloatText(v.render_scale, 2)};
    case PortItem::EyeResolution:
        return {"EYE RESOLUTION", view.eye_width == 0 ? std::string("UNKNOWN")
                                                       : std::to_string(view.eye_width) + "X" +
                                                             std::to_string(view.eye_height)};
    case PortItem::RefreshRate: {
        const float hz = kRefreshRates[static_cast<size_t>(RefreshRateIndex(v.display_refresh_rate))];
        return {"REFRESH RATE", hz > 0.0f ? Format("%.0f HZ", hz) : std::string("DEFAULT")};
    }
    case PortItem::Foveation:
        return {view.foveation_live ? "FOVEATION" : "FOVEATION - NEXT START", FoveationText(v.foveation)};
    case PortItem::PerformanceLevel:
        return {"PERFORMANCE LEVEL",
                kPerformanceLevelTexts[static_cast<size_t>(PerformanceLevelIndex(v.performance_level))]};
    case PortItem::Passthrough:
        return {"PASSTHROUGH", OnOff(v.passthrough)};
    case PortItem::WorldScale:
        return {"WORLD SCALE", FloatText(v.world_scale, 2)};
    case PortItem::ImmersiveReplay:
        return {"DRAW THE WORLD PER EYE", OnOff(v.immersive_replay)};
    case PortItem::CinematicBars:
        return {"REMOVE CINEMATIC BARS", OnOff(v.remove_cinematic_bars)};
    case PortItem::SkyAtInfinity:
        return {"SKY AT INFINITY", OnOff(v.sky_at_infinity)};
    case PortItem::SpaceWarp:
        return {"SPACE WARP", OnOff(v.space_warp)};
    case PortItem::ScanZoom:
        return {"SCAN WINDOW ZOOM", OnOff(v.scan_zoom)};
    case PortItem::MirrorView:
        return {"WINDOW SHOWS", MirrorViewText(v.mirror_view)};
    case PortItem::ScreenDistance:
        return {"SCREEN DISTANCE", FloatText(v.screen_distance_meters, 2)};
    case PortItem::ScreenWidth:
        return {"SCREEN WIDTH", FloatText(v.screen_width_meters, 2)};
    case PortItem::LeanBack:
        return {"LEAN BACK", FloatText(v.lean_back_degrees, 1)};
    case PortItem::Multiview:
        return {"MULTIVIEW EYES", view.multiview_available ? OnOff(v.multiview) : "UNAVAILABLE"};
    case PortItem::DirectPresent:
        return {"DIRECT TO HEADSET - NEXT START", OnOff(v.direct_present)};
    case PortItem::Pipelined:
        return {"PIPELINED RENDERING", OnOff(v.pipelined_rendering)};
    case PortItem::DeindexVertices:
        return {"INDEXED VERTICES ON CPU", OnOff(v.deindex_vertices)};
    case PortItem::LookToScan:
        return {"LOOK TO SCAN", OnOff(v.patch_gun_ray_target)};
    case PortItem::CannonTargeting:
        return {"CANNON TARGETING", OnOff(v.cannon_targeting)};
    case PortItem::LookToLockOn:
        return {"LOOK TO LOCK-ON", OnOff(v.look_to_lock_on)};
    case PortItem::LookToGrapple:
        return {"LOOK TO GRAPPLE", OnOff(v.look_to_grapple)};
    case PortItem::LookLockNoCameraTurn:
        return {"NO CAMERA TURN ON LOCK", OnOff(v.look_lock_no_camera_turn)};
    case PortItem::WristVisor:
        return {"CANNON VISOR / MAP BUTTONS", OnOff(v.wrist_visor_enabled)};
    case PortItem::BeamWheelHighlight:
        return {"BEAM WHEEL HUD HIGHLIGHT", OnOff(v.beam_wheel_hud_highlight)};
    case PortItem::RoomScale:
        return {"ROOM SCALE", OnOff(v.room_scale)};
    case PortItem::MessageBoxInView:
        return {"MESSAGE BOX IN VIEW", OnOff(v.message_box_immersive)};
    case PortItem::FloatingHud:
        return {"FLOATING HUD", OnOff(v.floating_hud)};
    case PortItem::Crosshair:
        return {"CROSSHAIR", OnOff(v.crosshair)};
    case PortItem::MorphBallScreen:
        return {"MORPH BALL CINEMA SCREEN", OnOff(v.morph_ball_screen_enabled)};
    case PortItem::OffhandArm:
        return {"OFF-HAND ARM", OnOff(v.offhand_arm)};
    case PortItem::OffhandX:
        return {"OFF-HAND LEFT/RIGHT", Format("%.0f mm", v.offhand_offset_x * 1000.f)};
    case PortItem::OffhandY:
        return {"OFF-HAND FORWARD/BACK", Format("%.0f mm", v.offhand_offset_y * 1000.f)};
    case PortItem::OffhandZ:
        return {"OFF-HAND UP/DOWN", Format("%.0f mm", v.offhand_offset_z * 1000.f)};
    case PortItem::OffhandPitch:
        return {"OFF-HAND PITCH", Format("%.0f deg", v.offhand_pitch)};
    case PortItem::OffhandYaw:
        return {"OFF-HAND YAW", Format("%.0f deg", v.offhand_yaw)};
    case PortItem::OffhandRoll:
        return {"OFF-HAND ROLL", Format("%.0f deg", v.offhand_roll)};
    case PortItem::OffhandShoulderHeight:
        return {"OFF-HAND SHOULDER HEIGHT", Format("%.0f mm", v.offhand_shoulder_up * 1000.f)};
    case PortItem::SkippableCutscenes:
        if (view.skippable_cutscenes_forced) {
            return {"SKIPPABLE CUTSCENES - RANDOMIZED GAME", OnOff(true)};
        }
        if (view.original_experience) {
            return {"SKIPPABLE CUTSCENES - ORIGINAL EXPERIENCE", OnOff(false)};
        }
        // Rooms load patched for it, so the one the player is in keeps what it has.
        return {"SKIPPABLE CUTSCENES - NEXT ROOMS", OnOff(view.skippable_cutscenes)};
    case PortItem::JoyConHandTracking:
        return {"JOY-CONS AIM WITH THE HANDS", OnOff(v.joycon_hand_tracking)};
    case PortItem::Reset:
        return {"RESET CONFIG", ConfirmText(s, kResetPortConfig)};
    }
    return {};
}

inline Row DebugRow(const State& s, const PortVrSettings& v, const View& view, DebugItem item) {
    const auto rate = [](float value, const char* format) {
        return value > 0.0f ? Format(format, value) : std::string("UNKNOWN");
    };
    switch (item) {
    case DebugItem::FullHealth:
        return {"FULL HEALTH", view.in_game ? "PRESS" : "NO GAME"};
    case DebugItem::GrantEverything:
        return {"GRANT EVERYTHING", view.in_game ? ConfirmText(s, kGrantEverything) : std::string("NO GAME")};
    case DebugItem::Invulnerable:
        return {"INVULNERABLE", OnOff(view.invulnerable)};
    case DebugItem::StreamedAudio:
        return {"STREAMED AUDIO - MUSIC AND MOVIES", OnOff(view.streamed_audio)};
    case DebugItem::MusyxAudio:
        return {"MUSYX AUDIO - EFFECTS", OnOff(view.musyx_audio)};
    case DebugItem::LogFile:
        return {"WRITE THE LOG TO A FILE", OnOff(view.log_file)};
    case DebugItem::XrDiagnostics:
        return {"XR DIAGNOSTICS LOG", OnOff(v.diagnostics_logging)};
    case DebugItem::DrawTags:
        return {"DRAW TAGS - NAMES IN WARNINGS", OnOff(view.draw_tags)};
    case DebugItem::HeadsetRate:
        return {"HEADSET REFRESH", rate(view.headset_hz, "%.0f HZ")};
    case DebugItem::HeadsetFrames:
        return {"NEW FRAMES TO HEADSET", rate(view.headset_fps, "%.1f")};
    case DebugItem::GameFrames:
        return {"GAME FRAMES PER SECOND", rate(view.game_fps, "%.1f")};
    case DebugItem::Draws:
        return {"DRAWS PER FRAME", std::to_string(view.draws)};
    case DebugItem::QuickResume:
        return {"QUICK RESUME", OnOff(view.quick_resume)};
    case DebugItem::Suit:
        return {"SUIT LOOK - CLICK TO CYCLE",view.in_game ? PortSuitChoices::Names[std::clamp(view.suit_choice,0,PortSuitChoices::Count-1)]:"NO GAME"};
    }
    return {};
}

inline Row TeleportRow(const View& view, TeleportItem item) {
    const std::string press = view.in_game ? "PRESS" : "NO GAME";
    const auto list = [&view](DebugPageKind kind) {
        return !view.in_game ? "NO GAME" : TeleportPlaces(view, kind).empty() ? "NONE" : "LIST";
    };
    switch (item) {
    case TeleportItem::PreviousArea:
        return {"PREVIOUS AREA", press};
    case TeleportItem::NextArea:
        return {"NEXT AREA", press};
    case TeleportItem::PreviousWorld:
        return {"PREVIOUS WORLD", press};
    case TeleportItem::NextWorld:
        return {"NEXT WORLD", press};
    case TeleportItem::Dimension:
        return {"LIGHT / DARK WORLD", view.in_game && view.no_twin_room ? "NO TWIN ROOM" : press};
    case TeleportItem::ReloadRoom:
        return {"RELOAD ROOM", press};
    case TeleportItem::Worlds:
        return {"WORLDS", list(DebugPageKind::Worlds)};
    case TeleportItem::Rooms:
        return {view.dimensions ? "LIGHT ROOMS" : "ROOMS", list(DebugPageKind::Rooms)};
    case TeleportItem::DarkRooms:
        return {"DARK ROOMS", list(DebugPageKind::DarkRooms)};
    case TeleportItem::Bosses:
        return {"BOSS FIGHTS", list(DebugPageKind::Bosses)};
    }
    return {};
}

// A room's or world's name as the font draws it: upper case, cut short of the
// value box.
inline std::string PlaceText(const std::string& name) {
    constexpr size_t kMaxChars = 58;
    std::string text = name.substr(0, kMaxChars);
    for (char& ch : text) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return text;
}

// CHEATS' rows: the game's switches, then its item lists.
inline Row CheatRow(const View& view, uint32_t index) {
    if (index < view.cheats.size()) {
        const CheatEntry& cheat = view.cheats[index];
        return {PlaceText(cheat.held != nullptr ? cheat.name + " - " + cheat.held : cheat.name), OnOff(cheat.on)};
    }
    const DebugPageKind list = kItemLists[std::min<size_t>(index - view.cheats.size(), kItemLists.size() - 1)];
    return {list == DebugPageKind::Upgrades ? "UPGRADES - GIVE OR TAKE"
            : view.dimensions               ? "TEMPLE KEYS - GIVE OR TAKE"
                                            : "ARTIFACTS - GIVE OR TAKE",
            !view.in_game ? "NO GAME" : CheatItems(view, list).empty() ? "NONE" : "LIST"};
}

// Beside SAVE SETTINGS and RESET ALL: which of DEBUG's pages this is, the
// TELEPORT page naming the world the player is in.
inline std::string DebugHeadline(const View& view, const DebugPage& page) {
    const auto numbered = [&page](std::string text) {
        return page.pages > 1 ? text + " " + std::to_string(page.number + 1) + "/" + std::to_string(page.pages) : text;
    };
    switch (page.kind) {
    case DebugPageKind::Switches:
        return {};
    case DebugPageKind::Cheats:
        return "CHEATS";
    case DebugPageKind::Upgrades:
        return numbered("UPGRADES");
    case DebugPageKind::Keys:
        return numbered(view.dimensions ? "TEMPLE KEYS" : "ARTIFACTS");
    case DebugPageKind::Teleport:
        for (const TeleportPlace& world : view.worlds) {
            if (IsHere(view, DebugPageKind::Worlds, world)) {
                return PlaceText("TELEPORT - " + world.name).substr(0, 35);
            }
        }
        return "TELEPORT";
    case DebugPageKind::Worlds:
        return numbered("WORLDS");
    case DebugPageKind::Rooms:
        return numbered(view.dimensions ? "LIGHT ROOMS" : "ROOMS");
    case DebugPageKind::DarkRooms:
        return numbered("DARK ROOMS");
    case DebugPageKind::Bosses:
        return numbered("BOSS FIGHTS");
    }
    return {};
}

inline void AddDebugRows(std::vector<Row>& rows, const State& s, const PortVrSettings& v, const View& view) {
    const DebugPage page = DebugPageAt(view, Page(s, view));
    switch (page.kind) {
    case DebugPageKind::Switches:
        for (uint32_t i = 0; i < kDebugItems; ++i) {
            rows.push_back(DebugRow(s, v, view, static_cast<DebugItem>(i)));
        }
        return;
    case DebugPageKind::Cheats:
        for (uint32_t i = 0; i < page.count; ++i) {
            rows.push_back(CheatRow(view, i));
        }
        return;
    case DebugPageKind::Upgrades:
    case DebugPageKind::Keys:
        for (uint32_t i = 0; i < page.count; ++i) {
            const CheatEntry& item = CheatItems(view, page.kind)[page.first + i];
            rows.push_back({PlaceText(item.name), item.on ? "OWNED" : "MISSING"});
        }
        return;
    case DebugPageKind::Teleport: {
        const TeleportList items = TeleportItems(view);
        for (uint32_t i = 0; i < items.count; ++i) {
            rows.push_back(TeleportRow(view, items.items[i]));
        }
        return;
    }
    default: {
        const std::vector<TeleportPlace>& places = TeleportPlaces(view, page.kind);
        for (uint32_t i = 0; i < page.count; ++i) {
            const TeleportPlace& place = places[page.first + i];
            rows.push_back({PlaceText(place.name), page.kind == DebugPageKind::Bosses ? "START"
                                                   : IsHere(view, page.kind, place)    ? "HERE"
                                                                                        : "GO"});
        }
        return;
    }
    }
}

inline std::vector<Row> BuildRows(const State& s, const PortVrSettings& v, const View& view) {
    std::vector<Row> rows;
    switch (s.tab) {
    case kCalibrationTab:
        if (s.calibration_page == 0) {
            rows.push_back({"CUTSCENE CINEMA SCREEN", OnOff(v.cinematic_screen_enabled)});
            rows.push_back({"HUD DISTANCE", FloatText(v.metroid_hud_distance, 2)});
            rows.push_back({"HUD SIZE", FloatText(v.metroid_hud_size, 2)});
            rows.push_back({"HUD VERTICAL", FloatText(v.metroid_hud_offset_up - v.metroid_hud_offset_down, 2)});
            rows.push_back(
                {"HUD HORIZONTAL", FloatText(v.metroid_hud_offset_right - v.metroid_hud_offset_left, 2)});
            rows.push_back({"TARGET DISTANCE", FloatText(v.gun_targeting_distance, 1)});
            rows.push_back({"TARGET RADIUS", FloatText(v.gun_targeting_radius, 1)});
            rows.push_back({"VISOR HELMET", OnOff(v.visor_helmet_enabled)});
            rows.push_back({"HELMET DISTANCE", FloatText(v.visor_helmet_distance, 3)});
            rows.push_back({"HELMET SIZE", FloatText(v.visor_helmet_size, 2)});
            rows.push_back({"HEIGHT PROMPT", OnOff(v.height_prompt_enabled)});
            rows.push_back({"FRUSTUM CULLING", OnOff(v.frustum_culling_enabled)});
            rows.push_back({"CULLING CONE", FloatText(v.frustum_culling_degrees, 0)});
            rows.push_back({"RESET TARGETING", ConfirmText(s, kResetTargeting)});
        } else if (s.calibration_page == 1) {
            rows.push_back({"CANNON LEFT/RIGHT", FloatText(v.model_offset_x, 3)});
            rows.push_back({"CANNON FORWARD/BACK", FloatText(v.model_offset_y, 3)});
            rows.push_back({"CANNON UP/DOWN", FloatText(v.model_offset_z, 3)});
            rows.push_back({"CANNON PITCH", FloatText(v.rot_offset_x, 1)});
            rows.push_back({"CANNON YAW", FloatText(v.rot_offset_y, 1)});
            rows.push_back({"CANNON ROLL", FloatText(v.rot_offset_z, 1)});
            rows.push_back({"FLOOR POSITION MARKER", OnOff(v.position_marker_enabled)});
            rows.push_back({"TRADITIONAL PRESET", "APPLY"});
            rows.push_back({"SAMUS CANNON PRESET", "APPLY"});
            rows.push_back({"DETACH VR MENU FROM HAND", OnOff(v.vr_menu_floating)});
            rows.push_back({"DETACH GAME MENU AND MAP", OnOff(v.game_menu_screen_enabled)});
            rows.push_back({"RESET CANNON CALIBRATION", ConfirmText(s, kResetCalibration)});
        } else {
            rows.push_back({"X-RAY VISOR BLUR", OnOff(v.xray_blur_enabled)});
            rows.push_back({"CALIBRATE HEIGHT NOW", "SET"});
            rows.push_back(PortRow(s, v, view, PortItem::OffhandX));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandY));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandZ));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandPitch));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandYaw));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandRoll));
            rows.push_back(PortRow(s, v, view, PortItem::OffhandShoulderHeight));
            rows.push_back({"ARM / CANNON SIZE", Format("%.0f%%", v.arm_cannon_scale * 100.f)});
            rows.push_back({"RESET OFF-HAND CALIBRATION", ConfirmText(s, kResetOffhand)});

        }
        break;
    case kControlTab:
        if (s.control_page == 0) {
            rows.push_back({"RIGHT HAND", OnOff(v.use_right_hand)});
            rows.push_back({"RUMBLE", OnOff(v.rumble_enabled)});
            rows.push_back({"RUMBLE TARGET", RumbleHandText(v.rumble_hand)});
            rows.push_back({"RUMBLE INTENSITY", FloatText(v.rumble_intensity, 2)});
            rows.push_back({"GRIP INPUT", OnOff(v.grip_inputs_enabled)});
            rows.push_back({"JUMP", JumpControl::MenuText(v.jump_control, !v.directional_movement_use_right_stick,
                                                          v.use_right_hand)});
            rows.push_back({"MORPH BALL JUMP", BallJump::MenuText(v.ball_jump)});
            rows.push_back({"LOCK-ON DODGE FLICK", OnOff(v.dodge_flick)});
            // Without the gesture the panel is the way to the visors (vr_stick_click.h).
            rows.push_back({v.right_stick_click == StickClick::Mode::Map && !v.xr_dpad_enabled
                                ? "RIGHT STICK CLICK - PANEL WHILE VISOR GESTURE IS OFF"
                                : "RIGHT STICK CLICK",
                            StickClick::MenuText(v.right_stick_click)});
            rows.push_back({"LONGER HELD PRESS FOR VR MENU", OnOff(v.vr_menu_hold_left_stick)});
            rows.push_back({"MENU REQUIRES HAND NEAR HEAD", OnOff(v.vr_menu_requires_head_zone)});
        } else {
            rows.push_back({"INDEX GRIP SOURCE", v.grip_inputs_use_trackpad ? "TRACKPAD" : "GRIP"});
            rows.push_back({"INDEX TOUCHPAD PRESSURE", FloatText(v.trackpad_press_threshold, 2)});
            rows.push_back({"NEAR-HEAD VISOR GESTURE", OnOff(v.xr_dpad_enabled)});
            rows.push_back({"INDEX GRIP PRESSURE", FloatText(v.index_grip_press_threshold, 2)});
            rows.push_back({"HEAD RADIUS", FloatText(v.xr_dpad_head_radius, 2)});
            rows.push_back({"HEAD BELOW", FloatText(v.xr_dpad_head_y_below, 2)});
            rows.push_back({"STICK DEADZONE", FloatText(v.xr_dpad_deadzone, 2)});
            rows.push_back({"RESET CONTROLLER", ConfirmText(s, kResetController)});
        }
        break;
    case kMovementTab:
        rows.push_back({"LEFT STICK STRAFE", OnOff(v.directional_movement_enabled)});
        rows.push_back({"MOVEMENT STICK", v.directional_movement_use_right_stick ? "RIGHT" : "LEFT"});
        rows.push_back({"MOVEMENT DIRECTION", v.directional_movement_use_hmd_direction ? "HEADSET" : "CONTROLLER"});
        rows.push_back({"MOVEMENT DEADZONE", FloatText(v.directional_movement_deadzone, 2)});
        rows.push_back({"MOVEMENT SPEED", FloatText(v.directional_movement_speed, 1)});
        rows.push_back({"MOVEMENT ACCELERATION", FloatText(v.directional_movement_accel, 1)});
        rows.push_back({"AIR ACCELERATION", FloatText(v.directional_movement_air_accel, 1)});
        rows.push_back({"LOOK YAW SENSITIVITY", FloatText(v.look_yaw_sensitivity, 2)});
        rows.push_back({"SNAP TURN", OnOff(v.snap_turn_enabled)});
        rows.push_back({"SNAP TURN ANGLE", std::to_string(v.snap_turn_degrees)});
        rows.push_back({"SCAN DASH CARRY", OnOff(v.directional_movement_dash_carry)});
        rows.push_back({"RESET MOVEMENT", ConfirmText(s, kResetMovement)});
        break;
    case kTexturesTab: {
        static constexpr const char* kLabels[kCannonSlotCount] = {"DEFAULT", "SLOT 1", "SLOT 2",
                                                                  "SLOT 3",  "SLOT 4", "CUSTOM"};
        for (uint32_t slot = 0; slot < kCannonSlotCount; ++slot) {
            rows.push_back({kLabels[slot], v.cannon_texture_slot == static_cast<int>(slot) ? "SELECTED" : "SELECT"});
        }
        break;
    }
    case kStatesTab: {
        const std::string selected_slot = "SLOT " + std::to_string(view.state_slot);
        rows.push_back({"LOAD STATE", s.state_confirm == kLoadState ? "ARE YOU SURE?" : selected_slot});
        rows.push_back({"SAVE STATE", s.state_confirm == kSaveState ? "ARE YOU SURE?" : selected_slot});
        rows.push_back({"LOAD NEWEST", s.state_confirm == kLoadNewest ? "ARE YOU SURE?" : "PRESS"});
        rows.push_back({"SAVE OLDEST", s.state_confirm == kSaveOldest ? "ARE YOU SURE?" : "PRESS"});
        static constexpr const char* kSlots[kStateSlotCount] = {"SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4",
                                                                "SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8"};
        for (uint32_t slot = 1; slot <= kStateSlotCount; ++slot) {
            rows.push_back({kSlots[slot - 1], view.state_slot == static_cast<int>(slot) ? "SELECTED" : "SELECT"});
        }
        break;
    }
    case kPortConfigTab:
        for (uint32_t i = 0; i < ItemCount(s, view); ++i) {
            rows.push_back(PortRow(s, v, view, PortItemAt(s, view, i)));
        }
        break;
    case kDebugTab:
        AddDebugRows(rows, s, v, view);
        break;
    default:
        break;
    }
    return rows;
}

// --- Drawing ---

// Physical inputs are already stored per hand; custom bindings must never be
// mirrored again when the cannon's handedness changes.
inline std::string LayoutInput(int binding, int profile = 5) {
    if (binding < 1 || binding > 36) return "UNASSIGNED";
    if (binding > 32) return binding == 33 ? "R X" : binding == 34 ? "R Y" :
                            binding == 35 ? "L EXTRA 3" : "L EXTRA 4";
    const bool left = binding <= 16;
    const int part = (binding - 1) % 16;
    const char* names[] = {"PRIMARY", "SECONDARY", "TRIGGER", "GRIP", "STICK CLICK", "MENU",
        "TOUCHPAD", "STICK UP", "STICK DOWN", "STICK LEFT", "STICK RIGHT",
        "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "SHOULDER"};
    std::string name = names[part];
    if (part < 2) {
        if (profile == 0) name = part == 0 ? (left ? "X" : "A") : (left ? "Y" : "B");
        else if (profile == 1) name = part == 0 ? "A" : "B";
        else if (profile == 3) name = part == 0 ? (left ? "SQUARE" : "CROSS") : (left ? "TRIANGLE" : "CIRCLE");
        else if (profile == 4 && left) name = part == 0 ? "D-PAD DOWN" : "D-PAD UP";
    }
    if (profile == 2 && part == 4) name = "TRACKPAD CLICK";
    return std::string(left ? "L " : "R ") + name;
}
inline std::array<std::string,16> LayoutLines(const PortVrSettings& v) {
    const bool custom = v.custom_layout_enabled;
    const int weapon = v.use_right_hand ? 16 : 0, off = v.use_right_hand ? 0 : 16;
    const int profile = custom ? v.custom_label_profile : 5;
    const auto input = [&](int binding) { return LayoutInput(binding,profile); };
    const auto mapped = [&](int configured,int standard) { return input(custom ? configured : standard); };
    const bool moveRight = custom ? v.custom_move_hand == 1 : v.directional_movement_use_right_stick;
    const bool lookRight = custom ? v.custom_look_hand == 1 : !v.directional_movement_use_right_stick;
    const int stickUp = (lookRight ? 16 : 0)+8;
    std::string jump = input(custom ? v.custom_jump : JumpControl::UsesStick(v.jump_control) ? stickUp : weapon+1);
    if (custom && v.custom_jump_extra) jump += "/" + input(v.custom_jump_extra);
    if (!custom && v.jump_control == JumpControl::Mode::Both) jump += "/" + input(weapon+1);
    std::string menu = mapped(v.custom_menu,5);
    if (custom ? v.custom_menu_long_press : v.vr_menu_hold_left_stick)
        menu += Format(" HOLD %.2fS",custom ? v.custom_menu_hold_seconds : float(kLongPressSeconds));
    if (!custom && v.vr_menu_requires_head_zone) menu += " NEAR HEAD";
    return {std::string("MOVE: ")+(moveRight ? "R STICK" : "L STICK"),
        "JUMP: "+jump, "MORPH: "+mapped(v.custom_morph,off+1),
        "PAUSE: "+mapped(v.custom_pause,off+2), "VR MENU: "+menu,
        "HOLD CANNON: "+input(off+4), "LOCK/GRAPPLE: "+mapped(v.custom_lock,off+3),
        "MAP: "+mapped(v.custom_map,StickClickOpensMap(v) ? 21 : 0),
        custom && v.custom_disable_turn ? std::string("STICK TURN: OFF") : std::string("LOOK/TURN: ")+(lookRight ? "R STICK" : "L STICK"),
        "BEAM SELECT: "+mapped(v.custom_beam,weapon+2),
        "SHOOT: "+mapped(v.custom_shoot,weapon+3),
        "MISSILES: "+mapped(v.custom_missile,v.grip_inputs_enabled ? weapon+4 : 0),
        "SELECT: "+mapped(v.custom_confirm,17), "BACK: "+mapped(v.custom_back,18),
        (StickClickOpensMap(v) ? "SET HEIGHT: HOLD " : "PANEL/HEIGHT: ")+mapped(v.custom_height,21), "MAP MARK: "+mapped(v.custom_map_mark,1)};
}
inline std::array<std::string,3> LayoutHelp(const PortVrSettings& v) {
    auto panel = LayoutInput(v.custom_layout_enabled ? v.custom_height : 21,
                                  v.custom_layout_enabled ? v.custom_label_profile : 5);
    std::string visorHelp;
    if (v.custom_layout_enabled && v.custom_visor_mode == 0 && v.xr_dpad_enabled) {
        const bool right = v.custom_gesture_hand ? v.custom_gesture_hand == 2 : v.custom_visor_hand == 1;
        visorHelp = std::string("VISORS: ") + (right ? "R" : "L") + " HAND NEAR HEAD + " +
                    (v.custom_visor_hand ? "R" : "L") + " STICK";
    }
    if ((v.custom_layout_enabled ? v.custom_height : 21) == 0)
        return {"PANEL/HEIGHT: UNASSIGNED - ASSIGN IN CUSTOM CONTROLS",
                "GRAPPLE: AIM OFFHAND AT A GRAPPLE POINT AND HOLD LOCK-ON.",
                visorHelp};
    if (panel.size() >= 6 && panel.compare(panel.size()-6,6," CLICK")==0)
        panel.resize(panel.size()-6);
    if (StickClickOpensMap(v)) {
        const std::string off = v.use_right_hand ? "L" : "R";
        return {"CLICK "+panel+" FOR THE MAP - HOLD TO RESET HEIGHT",
                "GRAPPLE: AIM OFFHAND AT A GRAPPLE POINT AND HOLD LOCK-ON.",
                v.custom_layout_enabled ? visorHelp : "VISORS: "+off+" STICK BESIDE YOUR HEAD - "+off+" TRIGGER THERE SCANS"};
    }
    return {"CLICK "+panel+" FOR VISORS/MAP - HOLD TO RESET HEIGHT",
            "GRAPPLE: AIM OFFHAND AT A GRAPPLE POINT AND HOLD LOCK-ON.",
            visorHelp};
}
inline void DrawLayoutTextPage(Pixels& pixels, const PortVrSettings& v) {
    constexpr int width=kWidth, height=kMenuHeight;
    constexpr uint32_t title_color=0xFFFFE6B8u,body_color=0xFFD8C0A0u,accent_color=0xFF40F0E0u;
    const char* title=v.custom_layout_enabled ? "YOUR CUSTOM CONTROLS" : "YOUR CURRENT CONTROLS";
    DrawString(pixels,width,height,title,(width-TextWidth(title,3))/2,124,3,title_color);
    const auto help=LayoutHelp(v);
    for (int i=0;i<3;++i) {
        const int y=i==0 ? 174 : i==2 ? 476 : help[2].empty() ? 466 : 456; // two lines: clear of the edge
        const int scale=TextWidth(help[i].c_str(),2)<=width-32 ? 2 : 1;
        DrawString(pixels,width,height,help[i].c_str(),(width-TextWidth(help[i].c_str(),scale))/2,y,scale,
                   i==2 ? body_color : accent_color);
    }
    const auto lines=LayoutLines(v);
    for(int i=0;i<16;++i) {
        const int x=i<8 ? 72 : 570,y=220+(i%8)*29;
        FillRect(pixels,width,height,x-14,y-5,398,24,0x50201810u);
        FillRect(pixels,width,height,x-14,y-5,5,24,0x80FFB030u);
        const int scale=TextWidth(lines[i].c_str(),2)<=380 ? 2 : 1;
        DrawString(pixels,width,height,lines[i].c_str(),x,y,scale,body_color);
    }
}

// The pointer's sprites below the canvas; the rest of the strip stays clear.
inline void DrawPointerSprites(Pixels& pixels) {
    FillRect(pixels, kWidth, kImageHeight, kLaserBlock.x, kLaserBlock.y, kLaserBlock.w, kLaserBlock.h, kPointerColor);
    for (int y = 0; y < kDotRect.h; ++y) {
        for (int x = 0; x < kDotRect.w; ++x) {
            // PrimedGun's circle: centre (15.5, 14.5) in a square placed at (4, 3).
            const float dx = static_cast<float>(x) - 11.5f;
            const float dy = static_cast<float>(y) - 11.5f;
            if (dx * dx + dy * dy <= 144.0f) {
                pixels[static_cast<size_t>(kDotRect.y + y) * kWidth + static_cast<size_t>(kDotRect.x + x)] =
                    kPointerColor;
            }
        }
    }
}

// The whole kWidth x kImageHeight image. `saved_notice` shows SETTINGS SAVED.
inline Pixels BuildPixels(const State& s, const PortVrSettings& v, const View& view, bool saved_notice) {
    constexpr int width = kWidth;
    constexpr int height = kMenuHeight;
    Pixels pixels(static_cast<size_t>(kWidth) * kImageHeight, 0u);
    FillRect(pixels, width, height, 0, 0, width, height, 0xD0100804u);
    FillRect(pixels, width, height, 0, 0, width, 10, 0xE0FFB030u);
    FillRect(pixels, width, height, 0, height - 10, width, 10, 0xE0FFB030u);
    DrawString(pixels, width, height, "PRIMEDGUN SETTINGS", 48, 28, 4, 0xFFFFD8A0u);
    // The frame rate, 12 pixels after the title (which ends at x 476); "120 FPS" ends at x 570.
    const std::string fps = FpsText(view);
    DrawString(pixels, width, height, fps.c_str(), kFpsX, 34, 2, 0xFFD8C0A0u);

    for (uint32_t i = 0; i < kTabCount; ++i) {
        const Rect tab = TabRect(i);
        const bool active = i == s.tab;
        FillRect(pixels, width, height, tab.x, tab.y, tab.w, tab.h, active ? 0xD04A2C12u : 0x7030180Cu);
        FillRect(pixels, width, height, tab.x, tab.y + 34, tab.w, 4, active ? 0xFFFFB030u : 0x604A2C12u);
        DrawString(pixels, width, height, kTabLabels[i], tab.x + (tab.w - TextWidth(kTabLabels[i], 2)) / 2, 75, 2,
                   active ? 0xFFFFE6B8u : 0xFFD8C0A0u);
    }

    const auto draw_button = [&](const char* label, int x, int y, int w) {
        FillRect(pixels, width, height, x, y, w, 28, 0x9030180Cu);
        FillRect(pixels, width, height, x, y, 5, 28, 0x80FFB030u);
        DrawString(pixels, width, height, label, x + (w - TextWidth(label, 2)) / 2, y + 7, 2, 0xFFFFE6B8u);
    };

    // RECENTER and EXIT GAME sit on the title row, so they are there on every tab, the Layout
    // tab the menu opens on included.
    const std::string recenter =
        s.recenter_seconds > 0 ? "LOOK AHEAD " + std::to_string(s.recenter_seconds) : "RECENTER";
    draw_button(recenter.c_str(), kRecenterButtonX, kTitleButtonY, kRecenterButtonWidth);
    draw_button(s.reset_confirm == kExitGame ? "ARE YOU SURE?" : "EXIT GAME", kExitButtonX, kTitleButtonY,
                kExitButtonWidth);

    if (s.tab == kLayoutTab) {
        DrawLayoutTextPage(pixels, v);
    } else {
        draw_button(saved_notice ? "SETTINGS SAVED" : "SAVE SETTINGS", 52, 108, 220);
        draw_button(s.reset_confirm == kResetAll ? "ARE YOU SURE?" : "RESET ALL", 300, 108, 220);
        if (s.tab == kStatesTab) {
            DrawString(pixels, width, height, "EXPERIMENTAL SAVE STATES", 548, 116, 2, 0xFFFFB030u);
            DrawString(pixels, width, height, "KEEP NORMAL MEMORY CARD SAVES TOO", 68, 436, 2, 0xFFFFB030u);
        }
        if (s.tab == kDebugTab) {
            const std::string headline = DebugHeadline(view, DebugPageAt(view, Page(s, view)));
            DrawString(pixels, width, height, headline.c_str(), 548, 116, 2, 0xFFFFB030u);
        }

        const auto rows = BuildRows(s, v, view);
        constexpr int row_x = 52;
        constexpr int row_w = width - 104;
        for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
            const int y = RowTextY(s.tab, static_cast<uint32_t>(i));
            const bool selected = i == static_cast<int>(s.selected);
            FillRect(pixels, width, height, row_x, y - 8, row_w, 24, selected ? 0xE04A2C12u : 0x70201810u);
            FillRect(pixels, width, height, row_x, y - 8, 6, 24, selected ? 0xFFFFB030u : 0x80FFB030u);
            DrawString(pixels, width, height, rows[static_cast<size_t>(i)].label.c_str(), row_x + 16, y, 2,
                       selected ? 0xFFFFE6B8u : 0xFFD8C0A0u);
            constexpr int value_x = row_x + row_w - 190;
            FillRect(pixels, width, height, value_x, y - 4, 170, 20, selected ? 0xD030180Cu : 0x9030180Cu);
            if (RowIsNumeric(s, view, static_cast<uint32_t>(i))) {
                DrawString(pixels, width, height, "-", value_x + 8, y, 2, 0xFFFFB030u);
                DrawString(pixels, width, height, "+", value_x + 148, y, 2, 0xFFFFB030u);
            }
            const char* value = rows[static_cast<size_t>(i)].value.c_str();
            DrawString(pixels, width, height, value, value_x + (170 - TextWidth(value, 2)) / 2, y, 2, 0xFFFFF0C8u);
        }
        const uint32_t pages = PageCount(s.tab, view);
        if (pages > 1) {
            // Only the button that leads somewhere; the page number between them.
            const uint32_t page = Page(s, view);
            if (page > 0) {
                draw_button("PREVIOUS", kPreviousButtonX, kPageButtonY, kPageButtonWidth);
            }
            if (page + 1 < pages) {
                draw_button("NEXT", kNextButtonX, kPageButtonY, kPageButtonWidth);
            }
            const std::string number = "PAGE " + std::to_string(page + 1) + "/" + std::to_string(pages);
            DrawString(pixels, width, height, number.c_str(), (width - TextWidth(number.c_str(), 2)) / 2,
                       kPageButtonY + 7, 2, 0xFFD8C0A0u);
        }
    }
    DrawPointerSprites(pixels);
    return pixels;
}

// Everything the image shows, as text: a change means the image must be
// rasterised again.
inline std::string ViewKey(const State& s, const PortVrSettings& v, const View& view, bool saved_notice) {
    std::string key;
    key.reserve(512);
    key += static_cast<char>('0' + s.tab);
    key += static_cast<char>('0' + Page(s, view));
    key += static_cast<char>('0' + s.reset_confirm);
    key += saved_notice ? '1' : '0';
    key += static_cast<char>('0' + s.recenter_seconds);
    key += FpsText(view);
    if (s.tab == kDebugTab) {
        key += DebugHeadline(view, DebugPageAt(view, Page(s, view)));
    }
    if (s.tab == kLayoutTab) {
        for (const auto& line : LayoutLines(v)) { key += '|'; key += line; }
        for (const auto& line : LayoutHelp(v)) { key += '|'; key += line; }
    }
    if (s.tab != kLayoutTab) {
        key += '|';
        key += std::to_string(s.selected);
        for (const Row& row : BuildRows(s, v, view)) {
            key += '|';
            key += row.label;
            key += '=';
            key += row.value;
        }
    }
    return key;
}

// --- Behaviour ---

inline void ClampSelection(State& s, const View& view) {
    const uint32_t count = ItemCount(s, view);
    if (count == 0) {
        s.selected = 0;
    } else if (s.selected >= count) {
        s.selected = count - 1;
    }
}

inline void SetPage(State& s, const View& view, uint32_t page) {
    page = std::min(page, PageCount(s.tab, view) - 1);
    switch (s.tab) {
    case kCalibrationTab:
        s.calibration_page = page;
        break;
    case kControlTab:
        s.control_page = page;
        break;
    case kPortConfigTab:
        s.port_page = page;
        break;
    case kDebugTab:
        s.debug_page = page;
        break;
    default:
        return;
    }
    ClampSelection(s, view);
}

inline void ClearStateConfirmation(State& s) {
    s.state_confirm = kNoStateAction;
    s.state_confirm_until = 0.0;
}

inline void ClearResetConfirmation(State& s) {
    s.reset_confirm = kNoReset;
    s.reset_confirm_until = 0.0;
}

inline void ClearConfirmations(State& s) {
    ClearStateConfirmation(s);
    ClearResetConfirmation(s);
}

// Lets go of confirmations that waited too long for their second click.
inline void Refresh(State& s, double now) {
    s.recenter_seconds = s.recenter_at > 0.0 ? Recenter::SecondsLeft(s.recenter_at, now) : 0;
    if (s.state_confirm != kNoStateAction && now >= s.state_confirm_until) {
        ClearStateConfirmation(s);
    }
    if (s.reset_confirm != kNoReset && now >= s.reset_confirm_until) {
        ClearResetConfirmation(s);
    }
}

// True on the second click of `action` within kConfirmSeconds; the first one
// arms it ("ARE YOU SURE?").
inline bool ConfirmReset(State& s, uint32_t action, double now) {
    if (action == kNoReset) {
        return true;
    }
    Refresh(s, now);
    ClearStateConfirmation(s);
    if (s.reset_confirm == action) {
        ClearResetConfirmation(s);
        return true;
    }
    s.reset_confirm = action;
    s.reset_confirm_until = now + kConfirmSeconds;
    return false;
}

inline uint32_t ResetActionForSelection(const State& s, const View& view) {
    if (s.tab == kCalibrationTab && CalibrationActualIndex(s, s.selected) == 34) {
        return kResetOffhand;
    }
    if (s.tab == kCalibrationTab && CalibrationActualIndex(s, s.selected) == 11) {
        return kResetTargeting;
    }
    if (s.tab == kCalibrationTab && CalibrationActualIndex(s, s.selected) == 23) {
        return kResetCalibration;
    }
    if (s.tab == kControlTab && ControlActualIndex(s, s.selected) == 15) {
        return kResetController;
    }
    if (s.tab == kMovementTab && s.selected == 11) {
        return kResetMovement;
    }
    if (s.tab == kPortConfigTab && PortItemAt(s, view, s.selected) == PortItem::Reset) {
        return kResetPortConfig;
    }
    if (s.tab == kDebugTab && DebugPageAt(view, Page(s, view)).kind == DebugPageKind::Switches &&
        static_cast<DebugItem>(s.selected) == DebugItem::GrantEverything) {
        return kGrantEverything;
    }
    return kNoReset;
}

inline int SnapTurnStep(int current, int direction) {
    constexpr std::array<int, 4> kChoices = {30, 45, 60, 90};
    int closest_index = 1;
    int closest_delta = std::numeric_limits<int>::max();
    for (int i = 0; i < static_cast<int>(kChoices.size()); ++i) {
        const int delta = std::abs(current - kChoices[static_cast<size_t>(i)]);
        if (delta < closest_delta) {
            closest_delta = delta;
            closest_index = i;
        }
    }
    return kChoices[static_cast<size_t>(std::clamp(closest_index + direction, 0, static_cast<int>(kChoices.size()) - 1))];
}

inline void ResetCustomControllerLayout(PortVrSettings& v) {
    const PortVrSettings d{};
    v.custom_layout_enabled = false;
    v.custom_menu_long_press = d.custom_menu_long_press;
    v.custom_menu_hold_seconds = d.custom_menu_hold_seconds;
    v.custom_trigger_threshold = d.custom_trigger_threshold;
    v.custom_grip_threshold = d.custom_grip_threshold;
    v.custom_touchpad_threshold = d.custom_touchpad_threshold;
    v.custom_stick_threshold = d.custom_stick_threshold;
    v.wrist_visor_enabled = d.wrist_visor_enabled;
    v.wrist_offset_x = d.wrist_offset_x;
    v.wrist_offset_y = d.wrist_offset_y;
    v.wrist_offset_z = d.wrist_offset_z;
    v.wrist_pitch = d.wrist_pitch;
    v.wrist_yaw = d.wrist_yaw;
    v.wrist_roll = d.wrist_roll;

    v.custom_label_profile = d.custom_label_profile;
    v.custom_move_hand = d.custom_move_hand; v.custom_look_hand = d.custom_look_hand;
    v.custom_gesture_hand = d.custom_gesture_hand; v.custom_disable_turn = d.custom_disable_turn;
    v.custom_visor_hand = d.custom_visor_hand; v.custom_visor_mode = d.custom_visor_mode;
#define VR_BIND(name, initial, group, label) v.custom_##name = d.custom_##name;
#include "vr/vr_controller_bindings.inc"
#undef VR_BIND
}

inline void ResetController(PortVrSettings& v) {
    ResetCustomControllerLayout(v);
    v.use_right_hand = true;
    v.rumble_enabled = true;
    v.rumble_intensity = 1.0f;
    v.rumble_hand = RumbleHand::Split;
    v.grip_inputs_enabled = true;
    v.grip_inputs_use_trackpad = false;
    v.trackpad_press_threshold = 0.5f;
    v.index_grip_press_threshold = 0.5f;
    v.jump_control = PortVrSettings{}.jump_control;
    v.ball_jump = PortVrSettings{}.ball_jump;
    v.dodge_flick = PortVrSettings{}.dodge_flick;
    v.right_stick_click = PortVrSettings{}.right_stick_click;
    v.vr_menu_hold_left_stick = false;
    v.vr_menu_requires_head_zone = false;
    v.vr_menu_floating = false;
    v.game_menu_screen_enabled = false;
    v.message_box_immersive = true;
    v.floating_hud = false;
    v.xr_dpad_enabled = PortVrSettings{}.xr_dpad_enabled;
    v.xr_dpad_head_radius = 0.28f;
    v.xr_dpad_head_y_below = 0.02f;
    v.xr_dpad_deadzone = 0.45f;
}

inline void ResetMovement(PortVrSettings& v) {
    v.directional_movement_enabled = true;
    v.directional_movement_use_right_stick = false;
    v.directional_movement_use_hmd_direction = false;
    v.directional_movement_deadzone = 0.25f;
    v.directional_movement_speed = 14.0f;
    v.directional_movement_accel = 45.0f;
    v.directional_movement_air_accel = 8.0f;
    v.directional_movement_dash_carry = true;
    v.look_yaw_sensitivity = 1.0f;
    v.snap_turn_enabled = false;
    v.snap_turn_degrees = 45;
}

// PrimedGun's RESET ALL: its RuntimeSettings back to their defaults, the mod
// switch and the built-in patches kept. The headset renderer's own settings
// were never in that struct and are not touched (RESET CONFIG has them).
inline void ResetAll(PortVrSettings& v) {
    ResetCustomControllerLayout(v);
    const PortVrSettings d{};
    v.use_right_hand = d.use_right_hand;
    v.offset_x = d.offset_x;
    v.offset_y = d.offset_y;
    v.offset_z = d.offset_z;
    v.arm_cannon_scale = d.arm_cannon_scale;
    v.model_offset_x = d.model_offset_x;
    v.model_offset_y = d.model_offset_y;
    v.model_offset_z = d.model_offset_z;
    v.rot_offset_x = d.rot_offset_x;
    v.rot_offset_y = d.rot_offset_y;
    v.rot_offset_z = d.rot_offset_z;
    v.world_scale = d.world_scale;
    v.rumble_enabled = d.rumble_enabled;
    v.rumble_intensity = d.rumble_intensity;
    v.rumble_hand = d.rumble_hand;
    v.grip_inputs_enabled = d.grip_inputs_enabled;
    v.grip_inputs_use_trackpad = d.grip_inputs_use_trackpad;
    v.trackpad_press_threshold = d.trackpad_press_threshold;
    v.index_grip_press_threshold = d.index_grip_press_threshold;
    v.jump_control = d.jump_control;
    v.ball_jump = d.ball_jump;
    v.dodge_flick = d.dodge_flick;
    v.right_stick_click = d.right_stick_click;
    v.gun_targeting_enabled = d.gun_targeting_enabled;
    v.cannon_targeting = d.cannon_targeting;
    v.gun_targeting_distance = d.gun_targeting_distance;
    v.gun_targeting_radius = d.gun_targeting_radius;
    v.visor_helmet_enabled = d.visor_helmet_enabled;
    v.visor_helmet_distance = d.visor_helmet_distance;
    v.visor_helmet_size = d.visor_helmet_size;
    v.vr_overlays_enabled = d.vr_overlays_enabled;
    v.height_prompt_enabled = d.height_prompt_enabled;
    v.vr_menu_hold_left_stick = d.vr_menu_hold_left_stick;
    v.vr_menu_requires_head_zone = d.vr_menu_requires_head_zone;
    v.vr_menu_floating = d.vr_menu_floating;
    v.cinematic_screen_enabled = d.cinematic_screen_enabled;
    v.xray_blur_enabled = d.xray_blur_enabled;
    v.game_menu_screen_enabled = d.game_menu_screen_enabled;
    v.message_box_immersive = d.message_box_immersive;
    v.floating_hud = d.floating_hud;
    v.crosshair = d.crosshair;
    v.morph_ball_screen_enabled = d.morph_ball_screen_enabled;
    v.offhand_arm = d.offhand_arm;
    v.offhand_offset_x = d.offhand_offset_x;
    v.offhand_offset_y = d.offhand_offset_y;
    v.offhand_offset_z = d.offhand_offset_z;
    v.offhand_pitch = d.offhand_pitch;
    v.offhand_yaw = d.offhand_yaw;
    v.offhand_roll = d.offhand_roll;
    v.offhand_shoulder_up = d.offhand_shoulder_up;

    v.frustum_culling_enabled = d.frustum_culling_enabled;
    v.frustum_culling_degrees = d.frustum_culling_degrees;
    v.metroid_hud_distance = d.metroid_hud_distance;
    v.metroid_hud_size = d.metroid_hud_size;
    v.metroid_hud_offset_up = d.metroid_hud_offset_up;
    v.metroid_hud_offset_down = d.metroid_hud_offset_down;
    v.metroid_hud_offset_left = d.metroid_hud_offset_left;
    v.metroid_hud_offset_right = d.metroid_hud_offset_right;
    v.position_marker_enabled = d.position_marker_enabled;
    v.xr_dpad_enabled = d.xr_dpad_enabled;
    v.xr_dpad_head_radius = d.xr_dpad_head_radius;
    v.xr_dpad_head_y_below = d.xr_dpad_head_y_below;
    v.xr_dpad_deadzone = d.xr_dpad_deadzone;
    ResetMovement(v);
    v.vr_state_slot = d.vr_state_slot;
    v.cannon_texture_slot = d.cannon_texture_slot;
}

// RESET CONFIG: every setting the tab shows, on either platform, back
// to its default.
inline void ResetPortConfig(PortVrSettings& v) {
    const PortVrSettings d{};
    v.wrist_visor_enabled = d.wrist_visor_enabled;
    v.wrist_offset_x = d.wrist_offset_x;
    v.wrist_offset_y = d.wrist_offset_y;
    v.wrist_offset_z = d.wrist_offset_z;
    v.wrist_pitch = d.wrist_pitch;
    v.wrist_yaw = d.wrist_yaw;
    v.wrist_roll = d.wrist_roll;

    v.render_scale = d.render_scale;
    v.display_refresh_rate = d.display_refresh_rate;
    v.foveation = d.foveation;
    v.performance_level = d.performance_level;
    v.passthrough = d.passthrough;
    v.world_scale = d.world_scale;
    v.immersive_replay = d.immersive_replay;
    v.remove_cinematic_bars = d.remove_cinematic_bars;
    v.sky_at_infinity = d.sky_at_infinity;
    v.space_warp = d.space_warp;
    v.scan_zoom = d.scan_zoom;
    v.mirror_view = d.mirror_view;
    v.screen_distance_meters = d.screen_distance_meters;
    v.screen_width_meters = d.screen_width_meters;
    v.lean_back_degrees = d.lean_back_degrees;
    v.multiview = d.multiview;
    v.direct_present = d.direct_present;
    v.pipelined_rendering = d.pipelined_rendering;
    v.deindex_vertices = d.deindex_vertices;
    v.patch_gun_ray_target = d.patch_gun_ray_target;
    v.cannon_targeting = d.cannon_targeting;
    v.look_to_lock_on = d.look_to_lock_on;
    v.look_to_grapple = d.look_to_grapple;
    v.look_lock_no_camera_turn = d.look_lock_no_camera_turn;
    v.beam_wheel_hud_highlight = d.beam_wheel_hud_highlight;
    v.room_scale = d.room_scale;
    v.message_box_immersive = d.message_box_immersive;
    v.floating_hud = d.floating_hud;
    v.crosshair = d.crosshair;
    v.morph_ball_screen_enabled = d.morph_ball_screen_enabled;
    v.offhand_arm = d.offhand_arm;
    v.offhand_offset_x = d.offhand_offset_x;
    v.offhand_offset_y = d.offhand_offset_y;
    v.offhand_offset_z = d.offhand_offset_z;
    v.offhand_pitch = d.offhand_pitch;
    v.offhand_yaw = d.offhand_yaw;
    v.offhand_roll = d.offhand_roll;
    v.offhand_shoulder_up = d.offhand_shoulder_up;

    v.joycon_hand_tracking = d.joycon_hand_tracking;
}

// A CONFIG choice one step on: -1 or +1, clamped at the ends for the
// value box, or wrapped for a click on the row.
inline void StepPortChoice(PortVrSettings& v, PortItem item, int direction, bool wrap) {
    const auto next = [direction, wrap](int index, int count) {
        const int moved = index + direction;
        return wrap ? (moved % count + count) % count : std::clamp(moved, 0, count - 1);
    };
    switch (item) {
    case PortItem::RefreshRate:
        v.display_refresh_rate = kRefreshRates[static_cast<size_t>(
            next(RefreshRateIndex(v.display_refresh_rate), static_cast<int>(kRefreshRates.size())))];
        break;
    case PortItem::Foveation:
        v.foveation = static_cast<FoveationLevel>(next(static_cast<int>(v.foveation), 4));
        break;
    case PortItem::PerformanceLevel:
        v.performance_level = kPerformanceLevels[static_cast<size_t>(
            next(PerformanceLevelIndex(v.performance_level), static_cast<int>(kPerformanceLevels.size())))];
        break;
    case PortItem::MirrorView:
        v.mirror_view = static_cast<MirrorView>(next(static_cast<int>(v.mirror_view), 5));
        break;
    default:
        break;
    }
}

// The value box's -/+ halves. The bounds are PrimedGun's, narrowed to what the
// settings file keeps (vr_settings.cpp) where that is narrower.
inline void Adjust(State& s, PortVrSettings& v, const View& view, int direction) {
    const float sign = direction < 0 ? -1.0f : 1.0f;
    const auto step = [sign](float& value, float amount, float low, float high) {
        value = std::clamp(value + sign * amount, low, high);
    };
    switch (s.tab) {
    case kCalibrationTab:
        switch (CalibrationActualIndex(s, s.selected)) {
        case 1:
            v.metroid_hud_distance = NextHudDistance(v.metroid_hud_distance, direction);
            break;
        case 2:
            step(v.metroid_hud_size, 0.05f, 0.1f, 3.0f);
            break;
        case 3: {
            float value = v.metroid_hud_offset_up - v.metroid_hud_offset_down;
            step(value, 0.05f, -2.0f, 2.0f);
            v.metroid_hud_offset_up = std::max(value, 0.0f);
            v.metroid_hud_offset_down = std::max(-value, 0.0f);
            break;
        }
        case 4: {
            float value = v.metroid_hud_offset_right - v.metroid_hud_offset_left;
            step(value, 0.05f, -2.0f, 2.0f);
            v.metroid_hud_offset_right = std::max(value, 0.0f);
            v.metroid_hud_offset_left = std::max(-value, 0.0f);
            break;
        }
        case 5:
            step(v.gun_targeting_distance, 1.0f, 1.0f, 200.0f);
            break;
        case 6:
            step(v.gun_targeting_radius, 0.1f, 0.1f, 25.0f);
            break;
        case static_cast<int>(kCalibrationHelmetDistanceIndex):
            v.visor_helmet_distance = NextHelmetDistance(v.visor_helmet_distance, direction);
            break;
        case static_cast<int>(kCalibrationHelmetSizeIndex):
            step(v.visor_helmet_size, 0.05f, kHelmetSizeMin, kHelmetSizeMax);
            break;
        case 10:
            step(v.frustum_culling_degrees, 1.0f, 70.0f, 175.0f);
            break;
        case 12:
            step(v.model_offset_x, 0.01f, -2.0f, 2.0f);
            break;
        case 13:
            step(v.model_offset_y, 0.01f, -2.0f, 2.0f);
            break;
        case 14:
            step(v.model_offset_z, 0.01f, -2.0f, 2.0f);
            break;
        case 15:
            step(v.rot_offset_x, 1.0f, -180.0f, 180.0f);
            break;
        case 16:
            step(v.rot_offset_y, 1.0f, -180.0f, 180.0f);
            break;
        case 17:
            step(v.rot_offset_z, 1.0f, -180.0f, 180.0f);
            break;
        case 26:
            step(v.offhand_offset_x, 0.001f, -1.0f, 1.0f);
            break;
        case 27:
            step(v.offhand_offset_y, 0.001f, -1.0f, 1.0f);
            break;
        case 28:
            step(v.offhand_offset_z, 0.001f, -1.0f, 1.0f);
            break;
        case 29:
            step(v.offhand_pitch, 1.000f, -180.0f, 180.0f);
            break;
        case 30:
            step(v.offhand_yaw, 1.000f, -180.0f, 180.0f);
            break;
        case 31:
            step(v.offhand_roll, 1.000f, -180.0f, 180.0f);
            break;
        case 32:
            step(v.offhand_shoulder_up, .001f, -.5f, .2f);
            break;
        case 33:
            step(v.arm_cannon_scale, .01f, .6f, 1.2f);
            break;
        default:
            break;
        }
        break;
    case kControlTab:
        switch (ControlActualIndex(s, s.selected)) {
        case 3:
            step(v.rumble_intensity, 0.05f, 0.0f, 1.0f);
            break;
        case 9:
            step(v.trackpad_press_threshold, 0.01f, 0.05f, 1.0f);
            break;
        case 11:
            step(v.index_grip_press_threshold, 0.01f, 0.05f, 1.0f);
            break;
        case 12:
            step(v.xr_dpad_head_radius, 0.01f, 0.05f, 0.60f);
            break;
        case 13:
            step(v.xr_dpad_head_y_below, 0.01f, 0.0f, 0.60f);
            break;
        case 14:
            step(v.xr_dpad_deadzone, 0.05f, 0.05f, 0.95f);
            break;
        default:
            break;
        }
        break;
    case kMovementTab:
        switch (s.selected) {
        case 3:
            step(v.directional_movement_deadzone, 0.05f, 0.0f, 0.95f);
            break;
        case 4:
            step(v.directional_movement_speed, 0.5f, 1.0f, 60.0f);
            break;
        case 5:
            step(v.directional_movement_accel, 1.0f, 1.0f, 120.0f);
            break;
        case 6:
            step(v.directional_movement_air_accel, 1.0f, 1.0f, 60.0f);
            break;
        case 7:
            step(v.look_yaw_sensitivity, 0.05f, 0.20f, 3.00f);
            break;
        case 9:
            v.snap_turn_degrees = SnapTurnStep(v.snap_turn_degrees, direction < 0 ? -1 : 1);
            break;
        default:
            break;
        }
        break;
    case kPortConfigTab: {
        const PortItem item = PortItemAt(s, view, s.selected);
        switch (item) {
        case PortItem::RenderScale:
            step(v.render_scale, 0.05f, kVrRenderScaleMin, kVrRenderScaleMax);
            break;
        case PortItem::WorldScale:
            step(v.world_scale, 0.05f, 0.5f, 3.0f);
            break;
        case PortItem::ScreenDistance:
            step(v.screen_distance_meters, 0.05f, 0.5f, 5.0f);
            break;
        case PortItem::ScreenWidth:
            step(v.screen_width_meters, 0.05f, 0.5f, 5.0f);
            break;
        case PortItem::LeanBack:
            step(v.lean_back_degrees, 1.0f, -kVrLeanBackDegreesLimit, kVrLeanBackDegreesLimit);
            break;
        case PortItem::OffhandX:
            step(v.offhand_offset_x, 0.001f, -1.0f, 1.0f);
            break;
        case PortItem::OffhandY:
            step(v.offhand_offset_y, 0.001f, -1.0f, 1.0f);
            break;
        case PortItem::OffhandZ:
            step(v.offhand_offset_z, 0.001f, -1.0f, 1.0f);
            break;
        case PortItem::OffhandPitch:
            step(v.offhand_pitch, 1.000f, -180.0f, 180.0f);
            break;
        case PortItem::OffhandYaw:
            step(v.offhand_yaw, 1.000f, -180.0f, 180.0f);
            break;
        case PortItem::OffhandRoll:
            step(v.offhand_roll, 1.000f, -180.0f, 180.0f);
            break;
        case PortItem::OffhandShoulderHeight:
            step(v.offhand_shoulder_up, .001f, -.5f, .2f);
            break;
        default:
            StepPortChoice(v, item, direction < 0 ? -1 : 1, false);
            break;
        }
        break;
    }
    default:
        break;
    }
}

// A click on a row anywhere but a numeric value box.
inline void Activate(State& s, PortVrSettings& v, const View& view, double now, Actions& actions) {
    const uint32_t reset_action = ResetActionForSelection(s, view);
    if (reset_action == kNoReset) {
        ClearResetConfirmation(s);
    }

    switch (s.tab) {
    case kCalibrationTab: {
        switch (CalibrationActualIndex(s, s.selected)) {
        case 0:
            v.cinematic_screen_enabled = !v.cinematic_screen_enabled;
            break;
        case 7:
            v.visor_helmet_enabled = !v.visor_helmet_enabled;
            break;
        case 8:
            v.height_prompt_enabled = !v.height_prompt_enabled;
            break;
        case 9:
            v.frustum_culling_enabled = !v.frustum_culling_enabled;
            break;
        case 11:
            if (ConfirmReset(s, reset_action, now)) {
                v.gun_targeting_enabled = true;
                v.gun_targeting_distance = 60.0f;
                v.gun_targeting_radius = 4.0f;
                v.visor_helmet_enabled = PortVrSettings{}.visor_helmet_enabled;
                v.visor_helmet_distance = PortVrSettings{}.visor_helmet_distance;
                v.visor_helmet_size = PortVrSettings{}.visor_helmet_size;
            }
            break;
        case 18:
            v.position_marker_enabled = !v.position_marker_enabled;
            break;
        case 23:
            if (ConfirmReset(s, reset_action, now)) {
                v.arm_cannon_scale = PortVrSettings{}.arm_cannon_scale;
                v.model_offset_x = v.model_offset_z = 0.0f;
                v.model_offset_y = PortVrSettings{}.model_offset_y;
                v.rot_offset_x = PortVrSettings{}.rot_offset_x;
                v.rot_offset_y = PortVrSettings{}.rot_offset_y;
                v.rot_offset_z = PortVrSettings{}.rot_offset_z;
            }
            break;
        case 19: // TRADITIONAL PRESET
            v.offset_x = v.offset_y = v.offset_z = 0.0f;
            v.model_offset_x = v.model_offset_z = 0.0f;
            v.model_offset_y = PortVrSettings{}.model_offset_y;
            v.rot_offset_x = PortVrSettings{}.rot_offset_x;
                v.rot_offset_y = PortVrSettings{}.rot_offset_y;
                v.rot_offset_z = PortVrSettings{}.rot_offset_z;
            break;
        case 20: // SAMUS ARM PRESET
            v.offset_x = v.offset_y = v.offset_z = 0.0f;
            v.model_offset_x = 0.0f;
            v.model_offset_y = -0.300f;
            v.model_offset_z = 0.0f;
            v.rot_offset_x = 0.0f;
            v.rot_offset_y = 20.0f;
            v.rot_offset_z = -90.0f;
            break;
        case 21:
            v.vr_menu_floating = !v.vr_menu_floating;
            break;
        case 34:
            if (ConfirmReset(s, reset_action, now)) {
                const PortVrSettings defaults{};
                v.offhand_offset_x = defaults.offhand_offset_x;
                v.offhand_offset_y = defaults.offhand_offset_y;
                v.offhand_offset_z = defaults.offhand_offset_z;
                v.offhand_pitch = defaults.offhand_pitch;
                v.offhand_yaw = defaults.offhand_yaw;
                v.offhand_roll = defaults.offhand_roll;
                v.offhand_shoulder_up = defaults.offhand_shoulder_up;
            }
            break;
        case 25:
            actions.CalibrateHeight();
            break;
        case 24:
            v.xray_blur_enabled = !v.xray_blur_enabled;
            break;
        case 22:
            v.game_menu_screen_enabled = !v.game_menu_screen_enabled;
            break;
        default:
            break;
        }
        return;
    }
    case kControlTab: {
        switch (ControlActualIndex(s, s.selected)) {
        case 0:
            v.use_right_hand = !v.use_right_hand;
            break;
        case 1:
            v.rumble_enabled = !v.rumble_enabled;
            break;
        case 2: // SPLIT -> BOTH -> LEFT -> RIGHT: the default, then PrimedGun's rumble_hand_mode 0, 1, 2
            v.rumble_hand = v.rumble_hand == RumbleHand::Split  ? RumbleHand::Both
                            : v.rumble_hand == RumbleHand::Both ? RumbleHand::Left
                            : v.rumble_hand == RumbleHand::Left ? RumbleHand::Right
                                                                : RumbleHand::Split;
            break;
        case 4:
            v.grip_inputs_enabled = !v.grip_inputs_enabled;
            break;
        case 5:
            v.jump_control = JumpControl::Next(v.jump_control);
            break;
        case kControlBallJumpIndex: // NONE -> FLICK -> JUMP BUTTON -> BOTH
            v.ball_jump = BallJump::Next(v.ball_jump);
            break;
        case kControlDodgeFlickIndex:
            v.dodge_flick = !v.dodge_flick;
            break;
        case kControlStickClickIndex:
            v.right_stick_click = StickClick::Next(v.right_stick_click);
            break;
        case 6:
            v.vr_menu_hold_left_stick = !v.vr_menu_hold_left_stick;
            break;
        case 7:
            v.vr_menu_requires_head_zone = !v.vr_menu_requires_head_zone;
            break;
        case 8:
            v.grip_inputs_use_trackpad = !v.grip_inputs_use_trackpad;
            break;
        case 10:
            v.xr_dpad_enabled = !v.xr_dpad_enabled;
            break;
        case 15:
            if (ConfirmReset(s, reset_action, now)) {
                ResetController(v);
            }
            break;
        default:
            break;
        }
        return;
    }
    case kMovementTab:
        switch (s.selected) {
        case 0:
            v.directional_movement_enabled = !v.directional_movement_enabled;
            break;
        case 1:
            v.directional_movement_use_right_stick = !v.directional_movement_use_right_stick;
            break;
        case 2:
            v.directional_movement_use_hmd_direction = !v.directional_movement_use_hmd_direction;
            break;
        case 8:
            v.snap_turn_enabled = !v.snap_turn_enabled;
            break;
        case 10:
            v.directional_movement_dash_carry = !v.directional_movement_dash_carry;
            break;
        case 11:
            if (ConfirmReset(s, reset_action, now)) {
                ResetMovement(v);
            }
            break;
        default:
            break;
        }
        return;
    case kTexturesTab:
        if (s.selected < kCannonSlotCount && actions.ApplyCannonSlot(static_cast<int>(s.selected))) {
            v.cannon_texture_slot = static_cast<int>(s.selected);
        }
        return;
    case kStatesTab: {
        if (s.selected >= kStateActionRows) {
            const int slot = static_cast<int>(s.selected - kStateActionRows + 1);
            v.vr_state_slot = slot;
            actions.SelectStateSlot(slot);
            ClearStateConfirmation(s);
            return;
        }
        const uint32_t requested = s.selected + 1;
        Refresh(s, now);
        if (s.state_confirm != requested) {
            s.state_confirm = requested;
            s.state_confirm_until = now + kConfirmSeconds;
            return;
        }
        ClearStateConfirmation(s);
        const int slot = actions.StateSlot();
        switch (requested) {
        case kLoadState:
            actions.LoadState(slot);
            break;
        case kSaveState:
            actions.SaveState(slot);
            break;
        case kLoadNewest:
            actions.LoadNewestState();
            break;
        case kSaveOldest:
            actions.SaveOldestState();
            break;
        default:
            break;
        }
        return;
    }
    case kPortConfigTab: {
        const PortItem item = PortItemAt(s, view, s.selected);
        switch (item) {
        case PortItem::Passthrough:
            v.passthrough = !v.passthrough;
            break;
        case PortItem::ImmersiveReplay:
            v.immersive_replay = !v.immersive_replay;
            break;
        case PortItem::CinematicBars:
            v.remove_cinematic_bars = !v.remove_cinematic_bars;
            break;
        case PortItem::SkyAtInfinity:
            v.sky_at_infinity = !v.sky_at_infinity;
            break;
        case PortItem::SpaceWarp:
            v.space_warp = !v.space_warp;
            break;
        case PortItem::ScanZoom:
            v.scan_zoom = !v.scan_zoom;
            break;
        case PortItem::Multiview:
            if (view.multiview_available) {
                v.multiview = !v.multiview;
            }
            break;
        case PortItem::DirectPresent:
            v.direct_present = !v.direct_present;
            break;
        case PortItem::Pipelined:
            v.pipelined_rendering = !v.pipelined_rendering;
            break;
        case PortItem::DeindexVertices:
            v.deindex_vertices = !v.deindex_vertices;
            break;
        case PortItem::LookToScan:
            v.patch_gun_ray_target = !v.patch_gun_ray_target;
            break;
        case PortItem::LookToLockOn:
            v.look_to_lock_on = !v.look_to_lock_on;
            break;
        case PortItem::CannonTargeting:
            v.cannon_targeting = !v.cannon_targeting;
            break;
        case PortItem::LookToGrapple:
            v.look_to_grapple = !v.look_to_grapple;
            break;
        case PortItem::LookLockNoCameraTurn:
            v.look_lock_no_camera_turn = !v.look_lock_no_camera_turn;
            break;
        case PortItem::WristVisor:
            v.wrist_visor_enabled = !v.wrist_visor_enabled;
            break;
        case PortItem::BeamWheelHighlight:
            v.beam_wheel_hud_highlight = !v.beam_wheel_hud_highlight;
            break;
        case PortItem::RoomScale:
            v.room_scale = !v.room_scale;
            break;
        case PortItem::MessageBoxInView:
            v.message_box_immersive = !v.message_box_immersive;
            break;
        case PortItem::FloatingHud:
            v.floating_hud = !v.floating_hud;
            break;
        case PortItem::Crosshair:
            v.crosshair = !v.crosshair;
            break;
        case PortItem::MorphBallScreen:
            v.morph_ball_screen_enabled = !v.morph_ball_screen_enabled;
            break;
        case PortItem::OffhandArm:
            v.offhand_arm = !v.offhand_arm;
            break;
        case PortItem::SkippableCutscenes:
            if (!view.skippable_cutscenes_forced && !view.original_experience) {
                actions.SetSkippableCutscenes(!view.skippable_cutscenes);
            }
            break;
        case PortItem::JoyConHandTracking:
            v.joycon_hand_tracking = !v.joycon_hand_tracking;
            break;
        case PortItem::Reset:
            if (ConfirmReset(s, reset_action, now)) {
                ResetPortConfig(v);
            }
            break;
        default:
            // A choice's row cycles on; the numbers and the readout take no click.
            StepPortChoice(v, item, 1, true);
            break;
        }
        return;
    }
    case kDebugTab: {
        const DebugPage page = DebugPageAt(view, Page(s, view));
        if (page.kind == DebugPageKind::Cheats) {
            if (s.selected < view.cheats.size()) {
                const CheatEntry& cheat = view.cheats[s.selected];
                if (cheat.held == nullptr) {
                    actions.SetCheat(cheat.id, !cheat.on);
                }
            } else if (s.selected < page.count) {
                const DebugPageKind list = kItemLists[s.selected - view.cheats.size()];
                if (view.in_game && !CheatItems(view, list).empty()) {
                    SetPage(s, view, DebugListPage(view, list));
                }
            }
            return;
        }
        if (IsItemList(page.kind)) {
            if (view.in_game && s.selected < page.count) {
                const CheatEntry& item = CheatItems(view, page.kind)[page.first + s.selected];
                actions.SetItem(item.id, !item.on);
            }
            return;
        }
        if (page.kind == DebugPageKind::Teleport) {
            const TeleportList items = TeleportItems(view);
            if (!view.in_game || s.selected >= items.count) {
                return;
            }
            const TeleportItem item = items.items[s.selected];
            switch (item) {
            case TeleportItem::PreviousArea:
            case TeleportItem::NextArea:
                actions.CycleArea(item == TeleportItem::NextArea ? 1 : -1);
                break;
            case TeleportItem::PreviousWorld:
            case TeleportItem::NextWorld:
                actions.CycleWorld(item == TeleportItem::NextWorld ? 1 : -1);
                break;
            case TeleportItem::Dimension:
                actions.CrossDimension();
                break;
            case TeleportItem::ReloadRoom:
                actions.ReloadRoom();
                break;
            default: {
                const DebugPageKind list = item == TeleportItem::Worlds   ? DebugPageKind::Worlds
                                           : item == TeleportItem::Rooms  ? DebugPageKind::Rooms
                                           : item == TeleportItem::Bosses ? DebugPageKind::Bosses
                                                                          : DebugPageKind::DarkRooms;
                if (!TeleportPlaces(view, list).empty()) {
                    SetPage(s, view, DebugListPage(view, list));
                }
                break;
            }
            }
            return;
        }
        if (page.kind != DebugPageKind::Switches) {
            // A list's row: go there, unless the player is already there (RELOAD ROOM is for that).
            if (view.in_game && s.selected < page.count) {
                const TeleportPlace& place = TeleportPlaces(view, page.kind)[page.first + s.selected];
                if (IsHere(view, page.kind, place)) {
                    return;
                }
                if (page.kind == DebugPageKind::Bosses) {
                    actions.StartBossFight(place.id);
                } else if (page.kind == DebugPageKind::Worlds) {
                    actions.GoToWorld(place.id);
                } else {
                    actions.GoToRoom(place.id);
                }
            }
            return;
        }
        switch (static_cast<DebugItem>(s.selected)) {
        case DebugItem::FullHealth:
            if (view.in_game) {
                actions.FullHealth();
            }
            break;
        case DebugItem::GrantEverything:
            if (view.in_game && ConfirmReset(s, reset_action, now)) {
                actions.GrantEverything();
            }
            break;
        case DebugItem::Invulnerable:
            actions.SetInvulnerable(!view.invulnerable);
            break;
        case DebugItem::StreamedAudio:
            actions.SetStreamedAudio(!view.streamed_audio);
            break;
        case DebugItem::MusyxAudio:
            actions.SetMusyxAudio(!view.musyx_audio);
            break;
        case DebugItem::LogFile:
            actions.SetLogFile(!view.log_file);
            break;
        case DebugItem::XrDiagnostics:
            v.diagnostics_logging = !v.diagnostics_logging;
            break;
        case DebugItem::DrawTags:
            actions.SetDrawTags(!view.draw_tags);
            break;
        case DebugItem::QuickResume:
            actions.SetQuickResume(!view.quick_resume);
            break;
        case DebugItem::Suit:
            if (view.in_game) actions.SetSuit((std::clamp(view.suit_choice,0,PortSuitChoices::Count-1)+1)%PortSuitChoices::Count);
            break;
        default:
            break; // readouts
        }
        return;
    }
    default:
        return;
    }
}

// Every opening starts on the LAYOUT tab; the paged tabs keep their page.
inline void Open(State& s) {
    s.tab = kLayoutTab;
    s.selected = 0;
}

inline void Close(State& s) { ClearConfirmations(s); }

// True once, when RECENTER's seconds are over; every frame, with the menu closed too.
inline bool TakeRecenter(State& s, double now) {
    if (s.recenter_at <= 0.0 || now < s.recenter_at) {
        return false;
    }
    s.recenter_at = 0.0;
    s.recenter_seconds = 0;
    return true;
}

// The laser over the canvas (texture pixels, y down) selects the row under it.
inline void Hover(State& s, const View& view, float texture_y) {
    const uint32_t count = ItemCount(s, view);
    if (count == 0) {
        return;
    }
    const int hovered = RowFromTextureY(s.tab, std::clamp(texture_y, 0.0f, static_cast<float>(kMenuHeight)), count);
    if (hovered >= 0) {
        s.selected = static_cast<uint32_t>(hovered);
    }
}

// A click (the pointer hand's trigger or A) at a canvas point.
inline void Click(State& s, PortVrSettings& v, const View& view, float x, float y, double now, Actions& actions) {
    x = std::clamp(x, 0.0f, static_cast<float>(kWidth));
    y = std::clamp(y, 0.0f, static_cast<float>(kMenuHeight));
    if (y >= static_cast<float>(kTitleButtonY) && y <= static_cast<float>(kTitleButtonY + 28)) {
        if (x >= static_cast<float>(kRecenterButtonX) &&
            x <= static_cast<float>(kRecenterButtonX + kRecenterButtonWidth)) {
            ClearConfirmations(s);
            s.recenter_at = now + Recenter::kDelaySeconds;
            Refresh(s, now);
        } else if (x >= static_cast<float>(kExitButtonX) &&
                   x <= static_cast<float>(kExitButtonX + kExitButtonWidth) && ConfirmReset(s, kExitGame, now)) {
            ClearConfirmations(s);
            actions.ExitGame();
        }
        return;
    }
    if (y >= static_cast<float>(kTabTop) && y <= static_cast<float>(kTabTop + kTabHeight)) {
        for (uint32_t tab = 0; tab < kTabCount; ++tab) {
            const Rect rect = TabRect(tab);
            if (x >= static_cast<float>(rect.x) && x <= static_cast<float>(rect.x + rect.w) && s.tab != tab) {
                ClearConfirmations(s);
                s.tab = tab;
                s.selected = 0;
                ClampSelection(s, view);
            }
        }
        return;
    }
    const uint32_t pages = PageCount(s.tab, view);
    if (pages > 1 && y >= static_cast<float>(kPageButtonY) &&
        y <= static_cast<float>(kPageButtonY + kPageButtonHeight)) {
        const auto on = [x](int button_x) {
            return x >= static_cast<float>(button_x) && x <= static_cast<float>(button_x + kPageButtonWidth);
        };
        const uint32_t page = Page(s, view);
        uint32_t turned = page;
        if (on(kPreviousButtonX) && page > 0) {
            turned = page - 1;
        } else if (on(kNextButtonX) && page + 1 < pages) {
            turned = page + 1;
        }
        if (turned != page) {
            ClearConfirmations(s);
            SetPage(s, view, turned);
        }
        return;
    }
    if (s.tab != kLayoutTab && y >= 108.0f && y <= 136.0f) {
        if (x >= 52.0f && x <= 272.0f) {
            ClearConfirmations(s);
            actions.SaveSettings();
            s.saved_notice_until = now + kSavedNoticeSeconds;
        } else if (x >= 300.0f && x <= 520.0f && ConfirmReset(s, kResetAll, now)) {
            ResetAll(v);
        }
        return;
    }
    const int row = RowFromTextureY(s.tab, y, ItemCount(s, view));
    if (row < 0) {
        return;
    }
    s.selected = static_cast<uint32_t>(row);
    constexpr float value_box_x = 52.0f + 920.0f - 190.0f;
    constexpr float value_width = 170.0f;
    if (x >= value_box_x && x <= value_box_x + value_width && RowIsNumeric(s, view, s.selected)) {
        Adjust(s, v, view, x >= value_box_x + value_width * 0.5f ? 1 : -1);
    } else {
        Activate(s, v, view, now, actions);
    }
}

// Commit a setting before requesting a save, so the desktop sees the new value.
// Tab/page navigation and the first press of a reset confirmation do not write.
template <typename Publish>
inline void ClickAndSave(State& s, PortVrSettings& v, const View& view, float x, float y,
                         double now, Actions& actions, Publish publish) {
    const PortVrSettings previous = v;
    Click(s, v, view, x, y, now, actions);
    if (v != previous) {
        publish(v);
        actions.SaveSettings();
    }
}

// --- Where it hangs (OpenXR application space: metres, +Y up, -Z forward) ---

using screen_math::Pose;
using screen_math::Quat;
using screen_math::Vec3;

// On the off hand (PrimedGun's default): 1.05 x 0.72 m, so the 2:1 canvas is
// drawn about 37% taller than wide, as PrimedGun showed it.
inline constexpr float kWristWidth = 1.05f;
inline constexpr float kWristHeight = 0.72f;
// "DETACH VR MENU FROM HAND": 4 x 2 m, 2.7 m ahead of where the head looked
// when it opened.
inline constexpr float kFloatingWidth = 4.00f;
inline constexpr float kFloatingHeight = 2.00f;
inline constexpr float kFloatingDistance = 2.70f;
// The laser reaches the panel when it hits it between these, else this far.
inline constexpr float kPointerMinDistance = 0.02f;
inline constexpr float kPointerMaxDistance = 8.0f;
inline constexpr float kLaserWidth = 0.008f;
inline constexpr float kDotSize = 0.02f;
inline constexpr float kDotLift = 0.002f;

inline Quat Multiply(const Quat& a, const Quat& b) noexcept {
    return {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
            a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
            a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}

inline Vec3 Add(const Vec3& a, const Vec3& b) noexcept { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline Vec3 Scale(const Vec3& a, float s) noexcept { return {a[0] * s, a[1] * s, a[2] * s}; }

// PrimedGun's VrMenuPanelPoseFromController: the grip turned -90 degrees about
// its X axis (the panel faces the grip's +Y, its top edge towards the grip's
// -Z), moved 0.10 up and 0.18 forward in the panel's own frame.
inline Pose PanelPoseFromGrip(const Pose& grip) noexcept {
    constexpr float h = 0.70710678f;
    Pose panel;
    panel.orientation = Multiply(grip.orientation, {-h, 0.0f, 0.0f, h});
    panel.position = Add(grip.position, screen_math::Rotate(panel.orientation, {0.0f, 0.10f, -0.18f}));
    return panel;
}

// PrimedGun's VrMenuFloatingPoseFromHead: upright, facing the head's
// horizontal forward, kFloatingDistance ahead at head height. False when the
// head looks straight up or down.
inline bool FloatingPoseFromHead(const Pose& head, Pose& panel) noexcept {
    const Vec3 forward = screen_math::Rotate(head.orientation, {0.0f, 0.0f, -1.0f});
    const float horizontal = std::sqrt(forward[0] * forward[0] + forward[2] * forward[2]);
    if (horizontal < 0.0001f) {
        return false;
    }
    const float half_yaw = 0.5f * std::atan2(-forward[0] / horizontal, -forward[2] / horizontal);
    panel.orientation = {0.0f, std::sin(half_yaw), 0.0f, std::cos(half_yaw)};
    panel.position = Add(head.position, screen_math::Rotate(panel.orientation, {0.0f, 0.0f, -kFloatingDistance}));
    return true;
}

struct PointerHit {
    bool valid = false;
    float x = 0.0f; // 0..1 across the panel, left to right
    float y = 0.0f; // 0..1 down it
    float distance = 0.0f;
};

// PrimedGun's VrMenuPointerHit: the aim ray against the panel's plane, from
// either side, between kPointerMinDistance and kPointerMaxDistance.
inline PointerHit HitPanel(const Pose& panel, float width, float height, const Pose& aim) noexcept {
    PointerHit hit;
    const Vec3 right = screen_math::Rotate(panel.orientation, {1.0f, 0.0f, 0.0f});
    const Vec3 up = screen_math::Rotate(panel.orientation, {0.0f, 1.0f, 0.0f});
    const Vec3 normal = screen_math::Rotate(panel.orientation, {0.0f, 0.0f, 1.0f});
    const Vec3 direction = screen_math::Rotate(aim.orientation, {0.0f, 0.0f, -1.0f});
    const float denominator = screen_math::Dot(direction, normal);
    if (std::fabs(denominator) < 0.001f || !(width > 0.0f) || !(height > 0.0f)) {
        return hit;
    }
    const Vec3 to_panel{panel.position[0] - aim.position[0], panel.position[1] - aim.position[1],
                        panel.position[2] - aim.position[2]};
    const float t = screen_math::Dot(to_panel, normal) / denominator;
    if (t < kPointerMinDistance || t > kPointerMaxDistance) {
        return hit;
    }
    const Vec3 point = Add(aim.position, Scale(direction, t));
    const Vec3 local{point[0] - panel.position[0], point[1] - panel.position[1], point[2] - panel.position[2]};
    hit.x = 0.5f + screen_math::Dot(local, right) / width;
    hit.y = 0.5f - screen_math::Dot(local, up) / height;
    hit.distance = t;
    hit.valid = hit.x >= 0.0f && hit.x <= 1.0f && hit.y >= 0.0f && hit.y <= 1.0f;
    return hit;
}

// The rotation whose columns are the orthonormal right, up and normal axes.
inline Quat QuatFromAxes(const Vec3& x, const Vec3& y, const Vec3& z) noexcept {
    const float trace = x[0] + y[1] + z[2];
    Quat q;
    if (trace > 0.0f) {
        const float s = 2.0f * std::sqrt(trace + 1.0f);
        q = {(y[2] - z[1]) / s, (z[0] - x[2]) / s, (x[1] - y[0]) / s, 0.25f * s};
    } else if (x[0] > y[1] && x[0] > z[2]) {
        const float s = 2.0f * std::sqrt(1.0f + x[0] - y[1] - z[2]);
        q = {0.25f * s, (y[0] + x[1]) / s, (z[0] + x[2]) / s, (y[2] - z[1]) / s};
    } else if (y[1] > z[2]) {
        const float s = 2.0f * std::sqrt(1.0f + y[1] - x[0] - z[2]);
        q = {(y[0] + x[1]) / s, 0.25f * s, (z[1] + y[2]) / s, (z[0] - x[2]) / s};
    } else {
        const float s = 2.0f * std::sqrt(1.0f + z[2] - x[0] - y[1]);
        q = {(z[0] + x[2]) / s, (z[1] + y[2]) / s, 0.25f * s, (x[1] - y[0]) / s};
    }
    const float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    return {q[0] / length, q[1] / length, q[2] / length, q[3] / length};
}

// The laser: a kLaserWidth ribbon from the aim pose, `length` along the ray.
// PrimedGun laid it flat in the controller's frame; here it turns about the
// ray to face `eye`, so it never shows edge-on.
inline Pose LaserPose(const Pose& aim, float length, const Vec3& eye) noexcept {
    const Vec3 forward = screen_math::Rotate(aim.orientation, {0.0f, 0.0f, -1.0f});
    Pose laser;
    laser.position = Add(aim.position, Scale(forward, 0.5f * length));
    const Vec3 to_eye{eye[0] - laser.position[0], eye[1] - laser.position[1], eye[2] - laser.position[2]};
    Vec3 normal = Add(to_eye, Scale(forward, -screen_math::Dot(to_eye, forward)));
    const float normal_length = std::sqrt(screen_math::Dot(normal, normal));
    if (normal_length < 1.0e-4f) {
        // Looking straight down the ray: PrimedGun's orientation.
        constexpr float h = 0.70710678f;
        laser.orientation = Multiply(aim.orientation, {-h, 0.0f, 0.0f, h});
        return laser;
    }
    normal = Scale(normal, 1.0f / normal_length);
    const Vec3 right{forward[1] * normal[2] - forward[2] * normal[1], forward[2] * normal[0] - forward[0] * normal[2],
                     forward[0] * normal[1] - forward[1] * normal[0]};
    laser.orientation = QuatFromAxes(right, forward, normal);
    return laser;
}

// The hit dot: on the panel where the ray meets it, 2 mm in front of it.
inline Pose DotPose(const Pose& panel, const Pose& aim, float distance) noexcept {
    const Vec3 forward = screen_math::Rotate(aim.orientation, {0.0f, 0.0f, -1.0f});
    Vec3 normal = screen_math::Rotate(panel.orientation, {0.0f, 0.0f, 1.0f});
    if (screen_math::Dot(normal, forward) > 0.0f) {
        normal = Scale(normal, -1.0f); // the side the ray came from
    }
    Pose dot;
    dot.orientation = panel.orientation;
    dot.position = Add(Add(aim.position, Scale(forward, distance)), Scale(normal, kDotLift));
    return dot;
}

// --- The shader compilation toast ---
//
// PrimedGun's compile progress panel (PrimedGunOverlayCommon.h,
// BuildCompileProgressPixels), shown while aurora compiles the pipelines its
// cache and seeds queued at startup: the PC's ImGui toast only reaches the
// desktop window. It uses the menu's panel layer while the menu is closed,
// drawn in the image's top kToastHeight rows, which the layer then shows
// alone: across the top of the virtual screen, or floating ahead of the head
// when no screen is up.

inline constexpr int kToastHeight = 384;
// Its share of the screen's width, and the gap above it, of the screen's height.
inline constexpr float kToastScreenWidth = 0.55f;
inline constexpr float kToastScreenMargin = 0.05f;
// In front of the screen, so the compositor never weighs the two quads' depth.
inline constexpr float kToastLift = 0.005f;
// No screen up: PrimedGun's 0.675 m wide panel 1.35 m ahead, raised clear of the centre of view.
inline constexpr float kToastFloatingWidth = 0.675f;
inline constexpr float kToastFloatingDistance = 1.35f;
inline constexpr float kToastFloatingRaise = 0.25f;

// holding: the boot waits for this compile (PortDebug::ShaderHoldTick), so the last line says
// how to play at once instead.
// loading: binaries the driver built before only load (port_shader_hold.h), a matter of seconds:
// the title says so and the first-launch warning goes.
inline Pixels BuildCompileToastPixels(uint32_t done, uint32_t total, bool holding = false, bool loading = false) {
    Pixels pixels(static_cast<size_t>(kWidth) * kImageHeight, 0u);
    const int width = kWidth;
    const int height = kImageHeight;
    FillRect(pixels, width, height, 0, 0, kWidth, kToastHeight, 0xD0100804u);
    FillRect(pixels, width, height, 0, 0, kWidth, 8, 0xE0FFB030u);
    FillRect(pixels, width, height, 0, kToastHeight - 8, kWidth, 8, 0xE0FFB030u);

    const char* title = loading ? "LOADING SHADERS" : "COMPILING SHADERS";
    DrawString(pixels, width, height, title, (kWidth - TextWidth(title, 5)) / 2, 60, 5, 0xFFFFD8A0u);

    constexpr int bar_x = 112;
    constexpr int bar_y = 160;
    constexpr int bar_w = 800;
    constexpr int bar_h = 56;
    FillRect(pixels, width, height, bar_x - 4, bar_y - 4, bar_w + 8, bar_h + 8, 0xE0FFB030u);
    FillRect(pixels, width, height, bar_x, bar_y, bar_w, bar_h, 0xF0201810u);
    done = std::min(done, total);
    const int filled = total == 0 ? 0 : static_cast<int>(static_cast<uint64_t>(bar_w) * done / total);
    if (filled > 0) {
        FillRect(pixels, width, height, bar_x, bar_y, filled, bar_h, 0xFFFFB030u);
    }

    const std::string count = std::to_string(done) + " / " + std::to_string(total);
    DrawString(pixels, width, height, count.c_str(), (kWidth - TextWidth(count.c_str(), 4)) / 2, 250, 4,
               0xFFFFF0C8u);
    const char* hint = holding   ? "PRESS A TO PLAY NOW"
                       : loading ? nullptr
                                 : "THIS CAN TAKE A FEW MINUTES ON THE FIRST LAUNCH";
    const int hint_scale = holding ? 3 : 2;
    if (hint != nullptr) {
        DrawString(pixels, width, height, hint, (kWidth - TextWidth(hint, hint_scale)) / 2, holding ? 316 : 320,
                   hint_scale, holding ? 0xFFFFF0C8u : 0xFFD8C0A0u);
    }
    return pixels;
}

// Rebuild the image when this changes: PrimedGun's percent granularity, as the
// count moves many times a second, and the hold's line.
inline uint32_t CompileToastKey(uint32_t done, uint32_t total, bool holding = false, bool loading = false) {
    const uint32_t percent =
        total == 0 ? 0u : static_cast<uint32_t>(static_cast<uint64_t>(std::min(done, total)) * 100u / total) + 1u;
    return percent | (holding ? 0x100u : 0u) | (loading ? 0x200u : 0u);
}

inline Pixels BuildResumeToastPixels(const std::string& room, const std::string& saved, bool after_crash,
                                     bool crashed_again) {
    Pixels pixels(static_cast<size_t>(kWidth) * kImageHeight, 0u);
    const int width = kWidth;
    const int height = kImageHeight;
    FillRect(pixels, width, height, 0, 0, kWidth, kToastHeight, 0xD0100804u);
    FillRect(pixels, width, height, 0, 0, kWidth, 8, 0xE0FFB030u);
    FillRect(pixels, width, height, 0, kToastHeight - 8, kWidth, 8, 0xE0FFB030u);
    const auto centred = [&](const std::string& text, int y, int scale, uint32_t color) {
        DrawString(pixels, width, height, text.c_str(), (kWidth - TextWidth(text.c_str(), scale)) / 2, y, scale,
                   color);
    };

    if (crashed_again) {
        centred("IT CLOSED AGAIN AFTER RESUMING HERE", 34, 4, 0xFFFFD8A0u);
        centred("RESUME ANYWAY", 80, 4, 0xFFFFD8A0u);
    } else if (after_crash) {
        centred("THE GAME CLOSED UNEXPECTEDLY", 34, 4, 0xFFFFD8A0u);
        centred("RESUME WHERE YOU LEFT OFF", 80, 4, 0xFFFFD8A0u);
    } else {
        centred("RESUME WHERE YOU LEFT OFF", 50, 5, 0xFFFFD8A0u);
    }
    std::string place = room;
    for (char& ch : place) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    centred(place, 136, TextWidth(place.c_str(), 3) <= kWidth - 64 ? 3 : 2, 0xFFFFF0C8u);
    if (!saved.empty()) {
        centred("SAVED " + saved, 176, 2, 0xFFD8C0A0u);
    }

    constexpr int box_y = 226;
    constexpr int box_w = 360;
    constexpr int box_h = 112;
    constexpr const char* labels[2] = {"A  YES", "B  NO"};
    for (int i = 0; i < 2; ++i) {
        const int box_x = i == 0 ? kWidth / 2 - 24 - box_w : kWidth / 2 + 24;
        FillRect(pixels, width, height, box_x - 4, box_y - 4, box_w + 8, box_h + 8, 0xE0FFB030u);
        FillRect(pixels, width, height, box_x, box_y, box_w, box_h, 0xF0201810u);
        DrawString(pixels, width, height, labels[i], box_x + (box_w - TextWidth(labels[i], 5)) / 2,
                   box_y + (box_h - 7 * 5) / 2, 5, 0xFFFFF0C8u);
    }
    return pixels;
}

struct ToastPlacement {
    Pose pose;
    float width_meters = 0.0f;
    float height_meters = 0.0f;
};

// Across the top of a screen whose centre is `screen` and whose picture is
// 2 * half_width x 2 * half_height metres.
inline ToastPlacement CompileToastOnScreen(const Pose& screen, float half_width, float half_height) noexcept {
    ToastPlacement toast;
    toast.width_meters = 2.0f * half_width * kToastScreenWidth;
    toast.height_meters = toast.width_meters * static_cast<float>(kToastHeight) / static_cast<float>(kWidth);
    const float up = half_height * (1.0f - 2.0f * kToastScreenMargin) - 0.5f * toast.height_meters;
    toast.pose.orientation = screen.orientation;
    toast.pose.position = Add(screen.position, screen_math::Rotate(screen.orientation, {0.0f, up, kToastLift}));
    return toast;
}

// Upright, facing the head's horizontal forward, above its line of sight.
// False when the head looks straight up or down.
inline bool CompileToastFloating(const Pose& head, ToastPlacement& toast) noexcept {
    const Vec3 forward = screen_math::Rotate(head.orientation, {0.0f, 0.0f, -1.0f});
    const float horizontal = std::sqrt(forward[0] * forward[0] + forward[2] * forward[2]);
    if (horizontal < 0.0001f) {
        return false;
    }
    const float half_yaw = 0.5f * std::atan2(-forward[0] / horizontal, -forward[2] / horizontal);
    toast.pose.orientation = {0.0f, std::sin(half_yaw), 0.0f, std::cos(half_yaw)};
    toast.pose.position = Add(head.position, screen_math::Rotate(toast.pose.orientation,
                                                                 {0.0f, kToastFloatingRaise, -kToastFloatingDistance}));
    toast.width_meters = kToastFloatingWidth;
    toast.height_meters = kToastFloatingWidth * static_cast<float>(kToastHeight) / static_cast<float>(kWidth);
    return true;
}

} // namespace PortVr::VrMenu
