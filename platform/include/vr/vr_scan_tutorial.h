// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the first room's scan tutorial in the VR controls' words (Prime 1's frigate, Echoes'
// Hive Access Tunnel). The game's own messages show the GameCube pad's D-pad, L and A, which the
// headset's controllers do not have: a player there scans with the off hand's trigger at the head
// (vr_quick_scan.h), or picks the Scan Visor on the quick panel (vr_wrist_visor.h) or with a custom
// layout's own controls. The games' other hints are vr_hint_text.h's.
//
// Which message it is comes from its string table's id; both games' are here. The wording is the
// port's; the game keeps its own text where this has none, and in every language but English.
//
// No game or OpenXR types here: tests/port_vr_scan_tutorial.cpp checks it.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "vr/vr_control_names.h"

namespace PortVr::ScanTutorial {

using namespace ControlNames;

enum class Message {
    None,
    PickScanVisor,   // how to switch to the Scan Visor
    HoldToScan,      // how to scan a target with it
    ActivateObjects, // that it works some objects
    GatherData,      // that it tells about a room
    ReturnToCombat,  // how to get back to the Combat Visor
};

inline Message MessageFor(uint32_t string_table) noexcept {
    switch (string_table) {
    case 0x6BA6A287: // Prime 1
    case 0xE6615475: // Echoes
        return Message::PickScanVisor;
    case 0x75577B26:
    case 0x3038B768:
        return Message::HoldToScan;
    case 0x74F5DDD1: return Message::ActivateObjects;
    case 0xCB65253D: return Message::GatherData;
    case 0x3E1F6F37:
    case 0xFB6464CD:
        return Message::ReturnToCombat;
    default: return Message::None;
    }
}

// The message in English, told by its last words: a disc or a text mod in another language keeps
// what it says.
inline bool InEnglish(Message message, std::wstring_view text) noexcept {
    const auto has = [&](std::wstring_view words) { return text.find(words) != std::wstring_view::npos; };
    switch (message) {
    case Message::PickScanVisor: return has(L"to switch to the Scan Visor");
    case Message::HoldToScan: return has(L"to scan a target");
    case Message::ActivateObjects: return has(L"Use the Scan Visor") && has(L"to activate");
    case Message::GatherData: return has(L"Use the Scan Visor") && has(L"to gather data");
    case Message::ReturnToCombat: return has(L"to return to the Combat Visor");
    case Message::None: break;
    }
    return false;
}

// What the game is doing when the message comes up.
struct Now {
    bool combat = false;       // the Combat Visor is up, or on its way
    bool quick_scan = false;   // the off hand's trigger holds the Scan Visor (vr_quick_scan.h)
    bool shot_leaves = true;   // a shot puts the Combat Visor back (off with the Scan Visor's
                               // cannon kept out, PortDebug::ScanShoot)
    bool scanned = false;      // a scan's text was up in the last kScannedSeconds
};

// The tutorial asks for the Scan Visor again half a second after the Combat Visor is back, unless
// the pillar's scan has moved it on, which takes it two seconds. With the quick scan the Combat
// Visor is back the moment the scan is read, so it would ask right after a scan that worked.
inline constexpr double kScannedSeconds = 1.5;

// The scan starts with the trigger alone, at the head (vr_quick_scan.h).
inline bool QuickScan(const Controls& c) noexcept { return c.at_head && c.lock != 0; }

inline constexpr Toward TowardVisor(bool scan) noexcept { return scan ? Toward::Left : Toward::Up; }

// How to put one of the two visors up without the quick scan, as an instruction. Empty when no
// control does.
inline std::wstring PickVisor(const Controls& c, bool scan) {
    return ControlNames::PickVisor(c, TowardVisor(scan), scan ? L"the Scan Visor icon" : L"the Combat Visor icon");
}

// A custom layout's own control for the visor.
inline bool HasDirect(const Controls& c, bool scan) noexcept {
    return OnController(c.visors[static_cast<size_t>(TowardVisor(scan))], c.labels);
}

// The quick panel's instruction names the visor itself.
inline bool NamesVisor(const Controls& c, bool scan) noexcept {
    return !HasDirect(c, scan) && c.gesture_hold == 0 && !c.at_head;
}

// The same for the Scan Visor in the few words a reminder has room for.
inline std::wstring PickScanBriefly(const Controls& c) {
    if (!NamesVisor(c, true)) return PickVisor(c, true);
    return c.panel != 0 ? L"click " + ControlName(c.panel, c.labels) : std::wstring();
}

// Told to return to the Combat Visor with it already up, as letting go of the quick scan leaves it,
// or how to scan right after a scan.
inline bool Pointless(Message message, const Now& now) noexcept {
    return (message == Message::ReturnToCombat && now.combat) || (message == Message::PickScanVisor && now.scanned);
}

// The message in these controls' words, without the game's layout tags; empty where there are no
// words for it, and the game's own text stays. The HUD has room for three lines of some 25 letters;
// a fourth reaches into the energy bar.
inline std::wstring Text(Message message, const Controls& c, const Now& now) {
    const bool quick = QuickScan(c);
    const std::wstring lock = NameAndPicture(c, c.lock);
    // The gesture hand's trigger is the one that locks: "its trigger" in the same breath.
    const std::wstring own_name = c.gesture_right ? L"the right trigger" : L"the left trigger";
    const bool same_hand = lock.compare(0, own_name.size(), own_name) == 0;
    switch (message) {
    case Message::PickScanVisor: {
        if (quick) {
            return L"Raise the " + Side(c.gesture_right) + L" controller beside your head and hold " +
                   (same_hand ? L"its trigger" + lock.substr(own_name.size()) : lock) + L" to scan.";
        }
        const std::wstring pick = PickVisor(c, true);
        return pick.empty() ? pick : Sentence(pick) + (NamesVisor(c, true) ? L"." : L" for the Scan Visor.");
    }
    case Message::HoldToScan:
        if (lock.empty()) return {};
        return (now.quick_scan ? L"Keep holding " : L"Hold ") + lock + L" to scan a target.";
    case Message::ActivateObjects:
    case Message::GatherData: {
        const bool objects = message == Message::ActivateObjects;
        if (quick) {
            return (objects ? L"Scan certain objects to activate them: hold " : L"Scan to gather data in this area: hold ") +
                   lock + L" at your head.";
        }
        const std::wstring pick = PickScanBriefly(c);
        if (pick.empty()) return {};
        return L"Use the Scan Visor (" + pick + L") to " +
               (objects ? L"activate certain objects." : L"gather data in this area.");
    }
    case Message::ReturnToCombat: {
        const std::wstring back = L" to return to the Combat Visor.";
        if (now.quick_scan) return L"Let go of " + lock + back;
        if (now.shot_leaves && c.shoot != 0) return L"Press " + NameAndPicture(c, c.shoot) + back;
        const std::wstring pick = PickVisor(c, false);
        return pick.empty() ? pick : Sentence(pick) + (NamesVisor(c, false) ? L"." : L" for the Combat Visor.");
    }
    case Message::None: break;
    }
    return {};
}

} // namespace PortVr::ScanTutorial
