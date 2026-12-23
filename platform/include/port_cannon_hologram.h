// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// The hologram a beam change draws in place of the arm cannon has a forearm of its own behind the
// cannon. In VR the suit's real forearm is there, drawn solid, and the two showed through each other.
// Takes the hologram's away: what is left is the cannon, ending where the solid one does.
//
// The forearm is every triangle on the elbow bone; no triangle is shared with the cannon. The vertices
// stay, so the model still matches its skin.
namespace PortCannonHologram {
struct Layout {
  uint32_t elbow;       // the bone
  size_t surfaceHeader; // of a surface, plus 31: 0x4b in Prime 1, 0x4f in Echoes
  size_t matrixBytes;   // before a corner's position index: none in Prime 1, two in Echoes
};
struct Trimmed {
  size_t kept = 0, dropped = 0; // triangles, in both of the hologram's materials
};

// False, with the model unusable, when it is not laid out as expected.
inline bool Trim(std::vector< uint8_t >& model, const std::vector< uint8_t >& skin, const Layout& layout,
                 Trimmed& trimmed) {
  const auto word = [](const std::vector< uint8_t >& d, size_t at) {
    return at + 4 > d.size() ? 0u
                             : uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 |
                                   uint32_t(d[at + 2]) << 8 | d[at + 3];
  };
  // The skin: runs of vertices, each with its bones and their weights.
  std::vector< bool > forearm;
  size_t at = 4;
  for (uint32_t group = 0; group < word(skin, 0); ++group) {
    const uint32_t bones = word(skin, at);
    if (bones == 0 || bones > 4)
      return false;
    const bool elbow = bones == 1 && word(skin, at + 4) == layout.elbow;
    at += 4 + bones * 8;
    const uint32_t count = word(skin, at);
    at += 4;
    if (at > skin.size() || count > 0xffff)
      return false;
    forearm.insert(forearm.end(), count, elbow);
  }

  const uint32_t parts = word(model, 36), sets = word(model, 40);
  const size_t table = sets + 4 + ((word(model, 8) & 4) != 0);
  size_t part = (44 + size_t(parts) * 4 + 31) & ~size_t(31);
  for (size_t i = 0; i < parts; ++i) {
    const size_t start = part, size = word(model, 44 + i * 4);
    part += size;
    if (part > model.size())
      return false;
    if (i <= table)
      continue;
    // Position, normal and one texture coordinate, all indexed.
    const size_t corner = layout.matrixBytes + 6;
    const size_t list = start + ((layout.surfaceHeader + word(model, start + 28)) & ~size_t(31));
    const size_t end = list + (word(model, start + 16) & 0x7fffffff);
    if (list > end || end > part)
      return false;
    size_t read = list, write = list;
    while (read < end && model[read] != 0) {
      const uint8_t opcode = model[read], shape = opcode & 0xf8; // read before anything moves over it
      if (read + 3 > end || (shape != 0x90 && shape != 0x98 && shape != 0xa0))
        return false;
      const size_t count = size_t(model[read + 1]) << 8 | model[read + 2];
      if (count < 3 || read + 3 + count * corner > end)
        return false;
      // Strips and fans hang together, so all of one is the forearm or none of it; the list's
      // triangles go one by one.
      const size_t step = shape == 0x90 ? 3 : count;
      const size_t command = write;
      size_t source = read + 3, target = write + 3, stay = 0;
      for (size_t first = 0; first + step <= count; first += step, source += step * corner) {
        size_t onForearm = 0;
        for (size_t j = 0; j < step; ++j) {
          const size_t p = source + j * corner + layout.matrixBytes;
          const size_t vertex = size_t(model[p]) << 8 | model[p + 1];
          if (vertex >= forearm.size())
            return false;
          onForearm += forearm[vertex];
        }
        if (onForearm != 0 && onForearm != step)
          return false;
        (onForearm != 0 ? trimmed.dropped : trimmed.kept) += step - 2;
        if (onForearm != 0)
          continue;
        // Never past what was read: what stays only moves toward the start.
        for (size_t j = 0; j < step * corner; ++j)
          model[target + j] = model[source + j];
        target += step * corner;
        stay += step;
      }
      if (stay != 0) {
        model[command] = opcode;
        model[command + 1] = uint8_t(stay >> 8);
        model[command + 2] = uint8_t(stay);
        write = target;
      }
      read += 3 + count * corner;
    }
    while (write < end)
      model[write++] = 0;
  }
  return trimmed.kept != 0 && trimmed.dropped != 0;
}
} // namespace PortCannonHologram
