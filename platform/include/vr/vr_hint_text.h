// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the game's hints, item boxes and descriptions in the VR controls' words. Their text
// says "Press (picture of a GameCube button) to ...", and the headset's controllers have neither
// those buttons nor that layout: the picture becomes the name of the control that does it there,
// and the words around it are made to fit ("Press" a stick pushed up is "Push"). A few hints that
// describe something else in VR (the free look, the dash) get words of their own here.
//
// vr_hint_table.h lists the messages, by string table and place in it. The rest of the game's text
// is left alone, as is a picture whose control the player's layout lacks. Another language keeps its
// words, and its pictures become those of the headset's controls. vr_pad.cpp's VrHintText runs it.
//
// The prompts the game's menus, map and pause screen show as pictures are MenuControl's.
//
// No game or OpenXR types here: tests/port_vr_hint_text.cpp checks it.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "vr/vr_control_names.h"

namespace PortVr::HintText {

using namespace ControlNames;

// What a picture shows on the GameCube pad.
enum class Button { None, A, B, X, Y, Z, L, R, Start, Stick, CStick, DPad };
struct Picture {
    Button button = Button::None;
    std::optional<Toward> toward; // the C-stick's or the D-pad's way
};
// Which one a texture is, by its asset id.
using PictureOf = Picture (*)(uint32_t texture);

// What a message is about, which decides what A, B, X and Y do.
enum class About : uint8_t {
    Foot,
    Ball,       // Morph Ball
    Jump,       // on foot, naming every control that jumps
    HighAim,    // the free look, to shoot high targets
    LookAround, // the free look, to look around
    Dash,       // the lock-on's sideways dash
    Map,        // how to open and close the map
};

struct Entry {
    uint32_t table;
    uint16_t index;
    About about;
};

// A text mod may have put another language in the English text's place: these messages all have one of
// these words.
inline bool LooksEnglish(std::wstring_view text) noexcept {
    const auto has = [&](std::wstring_view word) { return text.find(word) != std::wstring_view::npos; };
    return has(L" to ") || has(L" the ") || has(L" with ") || has(L"Press ");
}

inline bool EndsWith(std::wstring_view text, std::wstring_view end) noexcept {
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}

// The layout tags a text starts with ("&just=center;"), which its new words keep.
inline std::wstring_view LeadingTags(std::wstring_view text) noexcept {
    size_t end = 0;
    while (end < text.size() && text[end] == L'&' && text.substr(end, 7) != L"&image=") {
        const size_t close = text.find(L';', end);
        if (close == std::wstring_view::npos) break;
        end = close + 1;
    }
    return text.substr(0, end);
}

// "&image=SA,3.0,0.6,0.85,F13452F8,C042EC91": an animation's frames may show the D-pad and then the
// D-pad pushed up, which together are "D-pad up".
inline Picture Read(std::wstring_view tag, PictureOf picture_of) {
    Picture shown;
    size_t at = tag.find(L'=') + 1;
    while (at <= tag.size()) {
        const size_t comma = std::min(tag.find(L',', at), tag.size());
        const std::wstring_view field = tag.substr(at, comma - at);
        uint32_t id = 0;
        bool hex = field.size() == 8;
        for (const wchar_t c : field) {
            const int digit = c >= L'0' && c <= L'9' ? c - L'0' : c >= L'A' && c <= L'F' ? c - L'A' + 10 : -1;
            hex = hex && digit >= 0;
            id = id << 4 | static_cast<uint32_t>(digit & 15);
        }
        if (hex) {
            const Picture frame = picture_of(id);
            if (shown.button == Button::None) shown.button = frame.button;
            if (frame.button == shown.button && frame.toward) shown.toward = frame.toward;
        }
        at = comma + 1;
    }
    return shown;
}

// A control to name, or a whole instruction in place of "press (picture)".
struct Words {
    int control = 0;
    std::wstring name;        // of the control, when it is not its usual one
    std::wstring picture;     // the one after that name, which can stand alone
    std::wstring instruction; // "hold B and point the cannon left"
};

inline Words WordsFor(const Picture& shown, About about, bool again, const Controls& c) {
    const bool ball = about == About::Ball;
    Words words;
    switch (shown.button) {
    case Button::A: words.control = ball ? c.bomb : c.shoot; break;
    case Button::B: words.control = ball ? c.boost : c.jump; break;
    case Button::X: words.control = again ? c.unmorph : c.morph; break;
    case Button::Y: words.control = ball ? c.power_bomb : c.missile; break;
    case Button::Z: words.control = c.map; break;
    case Button::L: words.control = c.lock; break;
    // On foot R is the free look, which has words of its own: this one is the pause screen's R.
    case Button::R: words.control = ball ? c.spider : c.shoot; break;
    case Button::Start: words.control = c.pause; break;
    case Button::Stick: words.name = StickName(!ball && c.move_right, c.labels); break;
    case Button::CStick:
        if (const std::wstring hold = NameAndPicture(c, c.beam); shown.toward && !ball && !hold.empty()) {
            words.instruction = L"hold " + hold + L" and point the cannon " + Name(*shown.toward);
        }
        break;
    case Button::DPad:
        if (shown.toward) {
            words.instruction = PickVisor(c, *shown.toward, L"its icon");
        } else if (c.gesture_hold != 0) {
            words.instruction = L"hold " + NameAndPicture(c, c.gesture_hold) + L" and push " +
                                StickName(c.selector_right, c.labels);
        } else if (c.at_head) {
            words.instruction = L"push " + StickName(c.selector_right, c.labels);
            words.instruction += c.gesture_right == c.selector_right ? L" beside your head" :
                                 c.gesture_right ? L" with your right hand beside your head" :
                                                   L" with your left hand beside your head";
        } else if (c.panel != 0) {
            words.instruction = L"click " + ControlName(c.panel, c.labels);
        }
        break;
    case Button::None: break;
    }
    if (words.name.empty()) {
        words.name = NameAndPicture(c, words.control);
        words.picture = PictureBeside(c, words.control);
    }
    return words;
}

// Puts them where the picture was, at the end of `out`, whose last words may be "Press ". False
// when there are none.
inline bool Put(std::wstring& out, const Words& words, bool starts, bool held) {
    // Takes `verb` off the end, whatever its first letter's case, and says whether that was capital.
    const auto take = [&](std::wstring_view verb, bool& capital) {
        if (!EndsWith(out, verb.substr(1)) || out.size() < verb.size()) return false;
        const wchar_t first = out[out.size() - verb.size()];
        if (first != verb[0] && first != verb[0] - L'a' + L'A') return false;
        capital = first != verb[0];
        out.resize(out.size() - verb.size());
        return true;
    };
    const auto add = [&](const std::wstring& text, bool capital) { out += capital ? Sentence(text) : text; };

    bool capital = false;
    if (!words.instruction.empty()) {
        if (starts) {
            add(words.instruction, true);
        } else if (take(L"press and hold ", capital) || take(L"press ", capital) || take(L"use ", capital)) {
            add(words.instruction, capital);
        } else {
            out += L"(" + words.instruction + L")";
        }
        return true;
    }
    if (words.name.empty()) return false;
    if (IsStickPush(words.control)) {
        if (starts) {
            add((held ? L"hold " : L"push ") + words.name, true);
            return true;
        }
        if (take(L"press and hold ", capital)) {
            add(L"push and hold " + words.name, capital);
            return true;
        }
        if (take(L"press ", capital) || take(L"tap ", capital)) {
            add(L"push " + words.name, capital);
            return true;
        }
        if (EndsWith(out, L"elease ")) {
            out += words.name.substr(0, words.name.rfind(L' ')); // "Release the left stick"
            return true;
        }
    }
    if (IsStickClick(words.control) && !held) {
        if (starts) {
            add(L"click " + words.name, true);
            return true;
        }
        if (take(L"press ", capital) || take(L"tap ", capital)) {
            add(L"click " + words.name, capital);
            return true;
        }
    }
    if (starts) {
        out += (held ? L"Hold " : L"Press ") + words.name;
        return true;
    }
    for (const std::wstring_view verb : {L"ress ", L"old ", L"olding ", L"ap ", L"elease ", L"se ", L"with ", L"or ",
                                         L"and ", L"move ", L"pressing "}) {
        if (EndsWith(out, verb)) {
            out += words.name;
            return true;
        }
    }
    const std::wstring_view the = L"the ";
    if (words.name.front() == L'&' || (!words.picture.empty() && !EndsWith(out, the))) {
        out += words.picture.empty() ? words.name : words.picture; // as the game had one here
        return true;
    }
    const std::wstring_view name = words.name;
    const std::wstring_view bare = name.substr(0, the.size()) == the ? name.substr(the.size()) : name;
    if (EndsWith(out, the)) { // "Use the (stick)"
        out += bare;
    } else { // "Use the Beam (picture) to open doors."
        out += L"(" + std::wstring(bare) + L")";
    }
    return true;
}

// The messages with words of their own; empty for the others, and where a control they need is
// missing. The HUD has room for three lines of some 25 letters.
inline std::wstring OwnWords(About about, const Controls& c) {
    switch (about) {
    case About::HighAim: return L"Point the cannon up to shoot high targets.";
    case About::LookAround: return L"Turn your head to look around, and aim by pointing the cannon.";
    case About::Dash:
        if (!c.flick) return {};
        return L"Locked on, push " + StickName(c.move_right, c.labels) + L" to a side and flick " +
               (c.move_right == c.off_right ? L"that" : L"your " + Side(c.off_right)) + L" hand to dash.";
    case About::Map: {
        std::wstring open = NameAndPicture(c, c.map);
        if (!open.empty()) {
            open = (IsStickPush(c.map) ? L"push " : IsStickClick(c.map) ? L"click " : L"press ") + open;
        } else if (c.panel != 0) {
            open = L"click " + ControlName(c.panel, c.labels) + L" and touch the Map icon with your " +
                   Side(c.off_right) + L" hand";
        }
        if (IsStickClick(c.map) && !open.empty()) { // in the game's own words: the same button is the way out
            return Sentence(open) + L" to access the map. When you're finished, click it again to resume play.";
        }
        const std::wstring back = NameAndPicture(c, c.back);
        if (open.empty() || back.empty()) return {};
        return Sentence(open) + L" to access the map. " + (IsStickPush(c.back) ? L"Push " : L"Press ") + back +
               L" to resume play.";
    }
    default: break;
    }
    return {};
}

// A stick, or a stick pushed one way, by the numbers of vr_controller_layout.h and PromptIcons'.
inline int StickControl(bool right, const std::optional<Toward>& toward) noexcept {
    if (!toward) return right ? PromptIcons::kRightStick : PromptIcons::kLeftStick;
    constexpr std::array<int, 4> kPush{8, 11, 9, 10}; // by Toward
    return kPush[static_cast<size_t>(*toward)] + (right ? 16 : 0);
}

// The control that does what one of the game's own pictures asks for in its menus, on its map and
// pause screen and in its boxes (vr_pad.cpp's ApplyClassic); 0 for none.
inline int MenuControl(const Picture& shown, const Controls& c) noexcept {
    switch (shown.button) {
    case Button::A: return c.confirm;
    case Button::B: return c.back;
    case Button::X: return c.mark;
    case Button::Y: return c.missile;
    case Button::Z:
        if (c.exit && c.back != 0) return c.back;
        return c.map != 0 ? c.map : c.title ? c.panel : c.back; // the map's Exit: B leaves it as well
    case Button::L: return c.lock;
    case Button::R: return c.shoot;
    case Button::Start: return c.start;
    case Button::Stick: return StickControl(false, shown.toward);
    case Button::CStick: return StickControl(true, shown.toward);
    case Button::DPad:
    case Button::None: break;
    }
    return 0;
}

// The one control to picture for a button of a message in another language; 0 for none. A beam's is
// the one to hold while pointing the cannon, and a visor's the stick of the gesture at the head.
inline int PicturedControl(const Picture& shown, About about, bool again, const Controls& c) {
    const bool ball = about == About::Ball;
    switch (shown.button) {
    case Button::Stick: return StickControl(!ball && c.move_right, shown.toward);
    case Button::CStick: return ball ? 0 : c.beam;
    case Button::DPad:
        if (const int direct = shown.toward ? c.visors[static_cast<size_t>(*shown.toward)] : 0; direct != 0) return direct;
        if (c.at_head || c.gesture_hold != 0) return StickControl(c.selector_right, shown.toward);
        return c.panel;
    default: return WordsFor(shown, about, again, c).control;
    }
}

// A message in another language with the controls' pictures in place of the GameCube's; empty when
// there is nothing to change.
inline std::wstring Repicture(std::wstring_view text, About about, const Controls& c, PictureOf picture_of) {
    if (!c.pictures) return {};
    constexpr std::wstring_view kImage = L"&image=";
    constexpr std::wstring_view kStart = L"START"; // the game writes this button's name in every language
    std::wstring out;
    bool changed = false;
    bool curled = false; // past the Morph Ball's first X: the next one leaves it
    size_t at = 0;
    while (at < text.size()) {
        const size_t start = std::min(text.find(kImage, at), text.size());
        const size_t end = std::min(text.find(L';', start), text.size());
        std::wstring words(text.substr(at, start - at));
        if (const size_t found = words.find(kStart);
            found != std::wstring::npos && !PromptIcons::IconOf(c.pause, c.labels).empty()) {
            words.replace(found, kStart.size(), PromptIcons::TextTag(c.pause, c.labels));
            changed = true;
        }
        out += words;
        if (end == text.size()) {
            out += text.substr(start);
            break;
        }
        const std::wstring_view tag = text.substr(start, end - start);
        const Picture shown = Read(tag, picture_of);
        const int control = PicturedControl(shown, about, curled, c);
        curled = curled || shown.button == Button::X;
        if (OnController(control, c.labels) && !PromptIcons::IconOf(control, c.labels).empty()) {
            out += PromptIcons::TextTag(control, c.labels);
            changed = true;
        } else {
            out += text.substr(start, end + 1 - start);
        }
        at = end + 1;
    }
    return changed ? out : std::wstring();
}

// The message in these controls' words; empty when there is nothing to change. `english` is whether
// the game is showing its English text.
inline std::wstring Rewrite(std::wstring_view text, About about, const Controls& c, PictureOf picture_of,
                            bool english = true) {
    if (!english || !LooksEnglish(text)) return Repicture(text, about, c, picture_of);
    const std::wstring_view tags = LeadingTags(text);
    if (const std::wstring own = OwnWords(about, c); !own.empty()) return std::wstring(tags) + own;

    constexpr std::wstring_view kImage = L"&image=";
    constexpr std::wstring_view kStart = L"START";
    constexpr std::wstring_view kStick = L"the Control Stick";
    std::wstring out(tags);
    bool changed = false;
    std::wstring named; // the pictures that stood after a name: from then on they stand alone
    size_t at = tags.size();
    while (at < text.size()) {
        const std::wstring_view rest = text.substr(at);
        const bool starts = out.size() == tags.size();
        if (rest.substr(0, kImage.size()) == kImage) {
            const size_t end = rest.find(L';');
            if (end == std::wstring_view::npos) break;
            const Picture shown = Read(rest.substr(0, end), picture_of);
            const std::wstring_view after = rest.substr(end + 1);
            Words words = WordsFor(shown, about, after.substr(0, 15) == L" again to leave", c);
            if (!words.picture.empty()) {
                if (named.find(words.picture) != std::wstring::npos) words.name = words.picture;
                named += words.picture;
            }
            if (about == About::Jump && shown.button == Button::B && !words.name.empty() &&
                !NameOf(c, c.jump_too).empty()) {
                words.name += (IsStickPush(c.jump_too) ? L" or push " : L" or ") + NameOf(c, c.jump_too);
            }
            if (Put(out, words, starts, shown.button == Button::L || shown.button == Button::R)) {
                changed = true;
            } else {
                out += rest.substr(0, end + 1);
            }
            at += end + 1;
        } else if (rest.substr(0, kStart.size()) == kStart && EndsWith(out, L"ress ") &&
                   Put(out, WordsFor({Button::Start, {}}, about, false, c), false, false)) {
            changed = true;
            at += kStart.size();
        } else if (rest.substr(0, kStick.size()) == kStick) {
            out += StickName(about != About::Ball && c.move_right, c.labels);
            changed = true;
            at += kStick.size();
        } else {
            out += text[at++];
        }
    }
    return changed ? out : std::wstring();
}

} // namespace PortVr::HintText
