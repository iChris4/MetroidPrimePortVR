// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <map>
#include <utility>
#include <vector>

// A plug across the inside of the free arm's forearm, for the headset. The arm is black inside where
// it has dissolved toward the elbow, and a bent wrist pushes the back of the hand into the forearm:
// the plug keeps it out of sight. It faces the hand, so the pass that draws the inside in black shows
// it from the elbow. The same code in both PrimedGun forks.
namespace PortOffhandRepair {
// Where the forearm may be parted, in centimetres of the model from the elbow. The wrist is at 28,
// and the arm has stopped dissolving at 13.
inline constexpr int kPlugFirst = 16, kPlugLast = 24;

// The flattest closed ring of the model's own edges round the forearm, in the order of a face that
// looks toward the hand. Empty if there is none. `Corner` has a position `p` and its rounded `key`.
template <class Corner>
std::vector< Corner > PlugRing(const std::vector< std::array< Corner, 3 > >& triangles) {
  using Key = decltype(Corner::key);
  std::vector< Corner > best;
  double flattest = 1e30;
  for (int cut = kPlugFirst; cut <= kPlugLast; ++cut) {
    // The edges between the triangles on the elbow's side of the cut and those on the hand's side.
    const auto near = [&](const std::array< Corner, 3 >& t) {
      return t[0].p.y + t[1].p.y + t[2].p.y < .03 * cut;
    };
    std::map< std::pair< Key, Key >, bool > far;
    for (const auto& t : triangles)
      if (!near(t))
        for (size_t i = 0; i < 3; ++i)
          far[{t[i].key, t[(i + 1) % 3].key}] = true;
    std::multimap< Key, std::pair< Corner, Corner > > next;
    for (const auto& t : triangles)
      if (near(t))
        for (size_t i = 0; i < 3; ++i) {
          const auto &a = t[i], &b = t[(i + 1) % 3];
          if (far.count({b.key, a.key}))
            next.emplace(a.key, std::make_pair(a, b));
        }
    // Walk them. The arm itself gives one ring; small ones belong to plates that lie on it.
    std::vector< Corner > ring;
    size_t rings = 0;
    while (!next.empty()) {
      std::vector< Corner > loop;
      const Key start = next.begin()->first;
      Key at = start;
      do {
        const auto step = next.find(at);
        if (step == next.end())
          break;
        loop.push_back(step->second.first);
        at = step->second.second.key;
        next.erase(step);
      } while (at != start);
      const auto span = [&](double decltype(Corner::p)::*axis) {
        const auto [low, high] =
            std::minmax_element(loop.begin(), loop.end(), [&](const Corner& a, const Corner& b) {
              return a.p.*axis < b.p.*axis;
            });
        return high->p.*axis - low->p.*axis;
      };
      using Point = decltype(Corner::p);
      if (span(&Point::x) < .04 || span(&Point::z) < .04)
        continue;
      ++rings;
      if (at == start && span(&Point::y) < flattest - 1e-6)
        ring = std::move(loop);
    }
    if (rings != 1 || ring.size() < 3)
      continue;
    const auto [low, high] =
        std::minmax_element(ring.begin(), ring.end(),
                            [](const Corner& a, const Corner& b) { return a.p.y < b.p.y; });
    if (low->p.y < .01 * kPlugFirst - 1e-6)
      continue; // it would reach into the part that dissolves
    flattest = high->p.y - low->p.y;
    best.assign(ring.rbegin(), ring.rend());
  }
  return best;
}

// Every corner the model has at each place of the ring: one a surface, at least.
template <class Corner>
std::vector< std::vector< Corner > >
PlugCorners(const std::vector< std::array< Corner, 3 > >& triangles, const std::vector< Corner >& ring) {
  std::vector< std::vector< Corner > > corners(ring.size());
  for (size_t i = 0; i < ring.size(); ++i)
    for (const auto& t : triangles)
      for (const auto& c : t)
        if (c.key == ring[i].key &&
            std::none_of(corners[i].begin(), corners[i].end(),
                         [&](const Corner& o) { return o.surface == c.surface; }))
          corners[i].push_back(c);
  return corners;
}
} // namespace PortOffhandRepair
