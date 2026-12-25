// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the messages vr_hint_text.h puts in the VR controls' words, by string table and place
// in it: the frigate's hints, the item boxes, two scans, the inventory's
// descriptions and the frozen message. The scan tutorial's five are vr_scan_tutorial.h's.
//
// Sorted by table and place.

#pragma once

#include <algorithm>
#include <iterator>

#include "vr/vr_hint_text.h"

namespace PortVr::HintText {

inline constexpr Entry kEntries[] = {
    {0x0552A456, 19, About::Foot}, {0x08D35A3E, 0, About::Foot}, {0x0D1F9C75, 1, About::Foot},
    {0x0D1F9C75, 2, About::Foot}, {0x11BEB861, 2, About::Foot}, {0x136653D6, 0, About::Foot},
    {0x350B1882, 0, About::Ball}, {0x43A48295, 1, About::Ball}, {0x43A48295, 2, About::Foot},
    {0x480FE92F, 1, About::Map}, {0x49643F4F, 1, About::Foot}, {0x49643F4F, 2, About::Foot},
    {0x4A45EB12, 0, About::Foot}, {0x500EC6A0, 66, About::Foot}, {0x500EC6A0, 67, About::Foot},
    {0x500EC6A0, 68, About::Foot}, {0x500EC6A0, 69, About::Foot}, {0x500EC6A0, 70, About::Foot},
    {0x500EC6A0, 72, About::Foot}, {0x500EC6A0, 74, About::Foot}, {0x500EC6A0, 76, About::Foot},
    {0x500EC6A0, 79, About::Foot}, {0x500EC6A0, 80, About::Foot}, {0x500EC6A0, 81, About::Foot},
    {0x500EC6A0, 87, About::Ball}, {0x500EC6A0, 88, About::Ball}, {0x500EC6A0, 89, About::Ball},
    {0x500EC6A0, 90, About::Ball}, {0x500EC6A0, 91, About::Ball}, {0x500EC6A0, 92, About::Foot},
    {0x500EC6A0, 93, About::Foot}, {0x50AC3B9A, 2, About::Foot}, {0x5173D682, 0, About::Foot},
    {0x6233C325, 0, About::Foot}, {0x657E3425, 0, About::Jump}, {0x69152AF7, 1, About::Foot},
    {0x69152AF7, 2, About::Foot}, {0x6CB4CD9A, 2, About::Foot}, {0x74DB3935, 2, About::Foot},
    {0x81FE6A8B, 0, About::Dash}, {0x824FA176, 1, About::Ball}, {0x824FA176, 2, About::Foot},
    {0x8437E252, 1, About::Foot}, {0x8437E252, 2, About::Foot}, {0x86B2A6B9, 0, About::HighAim},
    {0x8999CBAD, 0, About::Foot}, {0x9A193171, 1, About::Ball}, {0x9A193171, 2, About::Foot},
    {0x9A907276, 0, About::Foot}, {0x9E6F9F49, 1, About::Ball}, {0x9E6F9F49, 2, About::Foot},
    {0xA32EDC44, 2, About::Ball}, {0xA5A3525D, 1, About::Foot}, {0xA5A3525D, 2, About::Foot},
    {0xB24B4024, 0, About::Foot}, {0xB3A2C79E, 1, About::Foot}, {0xB3A2C79E, 2, About::Foot},
    {0xB83C37AF, 1, About::Foot}, {0xB83C37AF, 2, About::Foot}, {0xBFF94180, 0, About::Foot},
    {0xC132AB74, 1, About::Foot}, {0xC132AB74, 2, About::Foot}, {0xC58B5A5B, 1, About::Ball},
    {0xC58B5A5B, 2, About::Foot}, {0xD49E8E6E, 0, About::Ball}, {0xD92A9D3D, 1, About::Foot},
    {0xD92A9D3D, 2, About::Foot}, {0xDAC325BE, 1, About::Foot}, {0xDAC325BE, 2, About::Foot},
    {0xDC2EE01E, 1, About::Foot}, {0xDC2EE01E, 2, About::Foot}, {0xE6C38392, 1, About::Foot},
    {0xE6C38392, 2, About::Foot}, {0xE9849F11, 0, About::Foot}, {0xF2374317, 0, About::Foot},
    {0xFDE81773, 1, About::Foot}, {0xFDE81773, 2, About::Foot},
};

inline constexpr bool Before(const Entry& a, const Entry& b) noexcept {
    return a.table != b.table ? a.table < b.table : a.index < b.index;
}

inline constexpr bool Sorted() noexcept {
    for (size_t i = 1; i < std::size(kEntries); ++i) {
        if (!Before(kEntries[i - 1], kEntries[i])) return false;
    }
    return true;
}
static_assert(Sorted(), "kEntries must be sorted by table and place");

// The message, or null when it is not one of these.
inline const Entry* Find(uint32_t table, int index) noexcept {
    if (index < 0 || index > 0xffff) return nullptr;
    const Entry wanted{table, static_cast<uint16_t>(index), About::Foot};
    const Entry* const found = std::lower_bound(std::begin(kEntries), std::end(kEntries), wanted, Before);
    return found != std::end(kEntries) && !Before(wanted, *found) ? found : nullptr;
}

// Whether a table has any of them.
inline bool HasEntries(uint32_t table) noexcept {
    const Entry* const found = std::lower_bound(std::begin(kEntries), std::end(kEntries), Entry{table, 0, About::Foot}, Before);
    return found != std::end(kEntries) && found->table == table;
}

} // namespace PortVr::HintText
