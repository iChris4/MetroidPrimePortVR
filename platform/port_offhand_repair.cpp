// SPDX-License-Identifier: GPL-3.0-or-later
#include "port_offhand_repair.h"
#include "port_offhand_plug.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
namespace PortOffhandRepair {
namespace {
using Bytes = std::vector< uint8_t >;
using Key = std::array< int64_t, 3 >;
struct Vec {
  double x, y, z;
};
uint32_t U32(const Bytes& d, size_t p) {
  if (p > d.size() || d.size() - p < 4)
    throw std::runtime_error("arm bounds");
  return uint32_t(d[p]) << 24 | uint32_t(d[p + 1]) << 16 | uint32_t(d[p + 2]) << 8 | d[p + 3];
}
uint16_t U16(const Bytes& d, size_t p) {
  if (p > d.size() || d.size() - p < 2)
    throw std::runtime_error("arm index");
  return uint16_t(d[p]) << 8 | d[p + 1];
}
float F32(const Bytes& d, size_t p) {
  auto u = U32(d, p);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
void Put32(Bytes& d, size_t p, uint32_t u) {
  if (p > d.size() || d.size() - p < 4)
    throw std::runtime_error("arm output");
  for (unsigned i = 0; i < 4; ++i)
    d[p + i] = uint8_t(u >> (24 - 8 * i));
}
uint64_t Hash(const Bytes& d) {
  uint64_t h = UINT64_C(14695981039346656037);
  for (auto b : d)
    h = (h ^ b) * UINT64_C(1099511628211);
  return h;
}
const std::map< uint32_t, uint64_t > hashes = {
    {0xbf05b77e, UINT64_C(0xb8403fe72b7facb2)}, {0xcbfa3ff6, UINT64_C(0x3e57f767bf8d93d0)},
    {0x00a6ec53, UINT64_C(0x1a843e034931f3c8)}, {0xd6ff0f4e, UINT64_C(0x30d002d7c02c5797)},
    {0x1da3dceb, UINT64_C(0xa31dae1b06e36707)}, {0x506b7de0, UINT64_C(0x83d1c3b2f4ca2076)},
    {0x9b37ae45, UINT64_C(0x3999185145dceccf)}, {0xa13dcf35, UINT64_C(0x903ba51108414de7)}};
struct Corner {
  Bytes bytes;
  Vec p;
  Key key;
  size_t surface;
  uint8_t format;
};
struct Edge {
  unsigned count = 0;
  Corner a, b;
};
struct P2 {
  double x, y;
};
double Cross(P2 a, P2 b, P2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
bool Triangulate(const std::vector< Corner >& loop,
                 std::vector< std::array< size_t, 3 > >& triangles) {
  Vec normal{};
  for (size_t i = 0; i < loop.size(); ++i) {
    auto a = loop[i].p, b = loop[(i + 1) % loop.size()].p;
    normal.x += (a.y - b.y) * (a.z + b.z);
    normal.y += (a.z - b.z) * (a.x + b.x);
    normal.z += (a.x - b.x) * (a.y + b.y);
  }
  int axis = 0;
  if (std::abs(normal.y) > std::abs(normal.x))
    axis = 1;
  if (std::abs(normal.z) > (axis == 0 ? std::abs(normal.x) : std::abs(normal.y)))
    axis = 2;
  std::vector< P2 > projected;
  for (auto& c : loop)
    projected.push_back(axis == 0   ? P2{c.p.y, c.p.z}
                        : axis == 1 ? P2{c.p.x, c.p.z}
                                    : P2{c.p.x, c.p.y});
  double area = 0;
  for (size_t i = 0; i < loop.size(); ++i) {
    auto a = projected[i], b = projected[(i + 1) % loop.size()];
    area += a.x * b.y - a.y * b.x;
  }
  if (std::abs(area) < 1e-12)
    return false;
  const double sign = area > 0 ? 1 : -1;
  std::vector< size_t > remaining;
  for (size_t i = 0; i < loop.size(); ++i)
    remaining.push_back(i);
  while (remaining.size() > 3) {
    bool found = false;
    for (size_t i = 0; i < remaining.size(); ++i) {
      size_t a = remaining[(i + remaining.size() - 1) % remaining.size()], b = remaining[i],
             c = remaining[(i + 1) % remaining.size()];
      if (sign * Cross(projected[a], projected[b], projected[c]) <= 1e-12)
        continue;
      bool inside = false;
      for (auto p : remaining)
        if (p != a && p != b && p != c &&
            sign * Cross(projected[a], projected[b], projected[p]) >= -1e-12 &&
            sign * Cross(projected[b], projected[c], projected[p]) >= -1e-12 &&
            sign * Cross(projected[c], projected[a], projected[p]) >= -1e-12) {
          inside = true;
          break;
        }
      if (inside)
        continue;
      triangles.push_back({a, b, c});
      remaining.erase(remaining.begin() + i);
      found = true;
      break;
    }
    if (!found)
      return false;
  }
  triangles.push_back({remaining[0], remaining[1], remaining[2]});
  return true;
}
std::mutex mutex;
std::map< uint32_t, Result > cache;
} // namespace
bool PatchElbowBoundaries(const Bytes& model, Result& out, bool bridgeWrist) {
  out = {};
  try {
    const size_t count = U32(model, 36), materials = U32(model, 40);
    if (count < 6 || count > 1024 || materials != 1 || U32(model, 8) != 5)
      return false;
    size_t offset = (44 + count * 4 + 31) & ~size_t(31);
    std::vector< Bytes > sections;
    for (size_t i = 0; i < count; ++i) {
      size_t len = U32(model, 44 + i * 4);
      if (offset > model.size() || len > model.size() - offset)
        return false;
      sections.emplace_back(model.begin() + offset, model.begin() + offset + len);
      offset += len;
    }
    const size_t si = materials + 5, ns = U32(sections.at(si), 0);
    if (ns == 0 || si + 1 + ns != count)
      return false;
    const auto& mat = sections[0];
    size_t mp = 4 + U32(mat, 0) * 4;
    const size_t nm = U32(mat, mp);
    mp += 4;
    const size_t ends = mp;
    mp += nm * 4;
    if (nm == 0 || nm > 256)
      return false;
    std::vector< uint32_t > descs;
    for (size_t i = 0; i < nm; ++i) {
      size_t start = mp + (i ? U32(mat, ends + (i - 1) * 4) : 0);
      descs.push_back(U32(mat, start + 8 + U32(mat, start + 4) * 4));
    }
    std::map< std::pair< Key, Key >, Edge > edges;
    std::vector< std::array< Corner, 3 > > originalTriangles;
    std::vector< size_t > used(ns), starts(ns), strides(ns);
    for (size_t surf = 0; surf < ns; ++surf) {
      const auto& data = sections[si + 1 + surf];
      const size_t mi = U32(data, 12);
      if (mi >= descs.size())
        return false;
      uint32_t desc = descs[mi];
      size_t stride = 0, width = 0;
      for (unsigned i = 0; i < 11; ++i) {
        unsigned type = (desc >> (2 * i)) & 3;
        if (type == 1)
          return false;
        size_t w = type == 0 ? 0 : type == 2 ? 1 : 2;
        if (i == 0)
          width = w;
        stride += w;
      }
      if (width == 0 || stride == 0)
        return false;
      starts[surf] = (0x4b + U32(data, 28)) & ~size_t(31);
      strides[surf] = stride;
      size_t at = starts[surf], len = U32(data, 16) & 0x7fffffff;
      if (at > data.size() || len > data.size() - at)
        return false;
      const size_t end = at + len;
      while (at < end && data[at]) {
        if (end - at < 3)
          return false;
        const uint8_t op = data[at++];
        const size_t nv = U16(data, at);
        at += 2;
        if (nv > (end - at) / stride)
          return false;
        std::vector< Corner > corners;
        for (size_t i = 0; i < nv; ++i) {
          const size_t v = width == 1 ? data[at] : U16(data, at);
          const size_t p = v * 12;
          Vec pos{F32(sections[materials], p), F32(sections[materials], p + 4),
                  F32(sections[materials], p + 8)};
          if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) ||
              std::abs(pos.x) > 10000 || std::abs(pos.y) > 10000 || std::abs(pos.z) > 10000)
            return false;
          Key key{std::llround(pos.x * 100000), std::llround(pos.y * 100000),
                  std::llround(pos.z * 100000)};
          corners.push_back({Bytes(data.begin() + at, data.begin() + at + stride), pos, key, surf,
                             uint8_t(op & 7)});
          at += stride;
        }
        const auto triangle = [&](size_t a, size_t b, size_t c) {
          if (corners[a].key == corners[b].key || corners[b].key == corners[c].key ||
              corners[a].key == corners[c].key)
            return;
          originalTriangles.push_back({corners[a], corners[b], corners[c]});
        };
        switch (op & 0xf8) {
        case 0x90:
          if (nv % 3)
            return false;
          for (size_t i = 0; i < nv; i += 3)
            triangle(i, i + 1, i + 2);
          break;
        case 0x98:
          for (size_t i = 0; i + 2 < nv; ++i)
            triangle(i + (i & 1), i + 1 - (i & 1), i + 2);
          break;
        case 0xa0:
          for (size_t i = 1; i + 1 < nv; ++i)
            triangle(0, i, i + 1);
          break;
        case 0x80:
          if (nv % 4)
            return false;
          for (size_t i = 0; i < nv; i += 4) {
            triangle(i, i + 1, i + 2);
            triangle(i, i + 2, i + 3);
          }
          break;
        default:
          return false;
        }
      }
      used[surf] = at;
    }
    // Power's forearm has an end cap instead of an open cuff. Open only that
    // pinned retail cap so the connector can share a proper boundary, rather
    // than layering a branching sleeve over a closed surface.
    if (bridgeWrist && Hash(model) == UINT64_C(0xb8403fe72b7facb2)) {
      std::map< Key, Key > parent;
      for (auto& tri : originalTriangles)
        for (auto& c : tri)
          parent.emplace(c.key, c.key);
      const auto root = [&](Key k) {
        while (parent.at(k) != k)
          k = parent.at(k);
        return k;
      };
      for (auto& tri : originalTriangles)
        for (int i = 1; i < 3; ++i)
          parent[root(tri[i].key)] = root(tri[0].key);
      std::set< Key > forearm;
      for (auto& tri : originalTriangles)
        for (auto& c : tri)
          if (c.p.y < .22)
            forearm.insert(root(c.key));
      const size_t before = originalTriangles.size();
      originalTriangles.erase(std::remove_if(originalTriangles.begin(), originalTriangles.end(),
                                             [&](auto& tri) {
                                               return forearm.count(root(tri[0].key)) &&
                                                      std::all_of(
                                                          tri.begin(), tri.end(),
                                                          [](auto& c) { return c.p.y > .2763; });
                                             }),
                              originalTriangles.end());
      out.removedTriangles = before - originalTriangles.size();
    }
    for (auto& tri : originalTriangles)
      for (unsigned i = 0; i < 3; ++i) {
        auto& x = tri[i];
        auto& y = tri[(i + 1) % 3];
        auto& edge = edges[std::minmax(x.key, y.key)];
        if (edge.count++ == 0) {
          edge.a = x;
          edge.b = y;
        }
      }
    std::map< Key, std::vector< Key > > adjacent;
    std::map< Key, Corner > vertices;
    for (const auto& [key, edge] : edges)
      if (edge.count == 1) {
        adjacent[edge.a.key].push_back(edge.b.key);
        adjacent[edge.b.key].push_back(edge.a.key);
        vertices.emplace(edge.a.key, edge.a);
        vertices.emplace(edge.b.key, edge.b);
      }
    std::set< Key > seen;
    std::vector< Bytes > patches(ns);
    const auto emit = [&](size_t surf, const Corner& a, const Corner& b, const Corner& c) {
      auto& bytes = patches[surf];
      bytes.push_back(uint8_t(0x90 | a.format));
      bytes.push_back(0);
      bytes.push_back(3);
      for (const auto* v : {&a, &b, &c})
        bytes.insert(bytes.end(), v->bytes.begin(), v->bytes.end());
    };
    for (auto& tri : originalTriangles)
      emit(tri[0].surface, tri[0], tri[1], tri[2]);
    std::vector< std::vector< Corner > > wristRings;
    for (const auto& [start, neighbors] : adjacent) {
      if (seen.count(start))
        continue;
      std::vector< Key > component, todo{start};
      bool closed = true;
      while (!todo.empty()) {
        Key k = todo.back();
        todo.pop_back();
        if (!seen.insert(k).second)
          continue;
        component.push_back(k);
        if (adjacent[k].size() != 2)
          closed = false;
        for (auto& next : adjacent[k])
          if (!seen.count(next))
            todo.push_back(next);
      }
      if (!closed || component.size() < 3 || component.size() > 64)
        continue;
      const auto& first = edges.at(std::minmax(start, neighbors[0]));
      Key a = first.a.key, b = first.b.key;
      std::vector< Corner > loop{vertices.at(a)};
      Key previous = a, current = b;
      while (current != a && loop.size() <= component.size()) {
        loop.push_back(vertices.at(current));
        const auto& next = adjacent.at(current);
        Key following = next[0] == previous ? next[1] : next[0];
        previous = current;
        current = following;
      }
      if (current != a || loop.size() != component.size())
        continue;
      const bool atWrist =
          std::all_of(loop.begin(), loop.end(), [](auto& c) { return c.p.y > .25 && c.p.y < .31; });
      double lowX = loop[0].p.x, highX = lowX, lowZ = loop[0].p.z, highZ = lowZ;
      for (auto& c : loop) {
        lowX = std::min(lowX, c.p.x);
        highX = std::max(highX, c.p.x);
        lowZ = std::min(lowZ, c.p.z);
        highZ = std::max(highZ, c.p.z);
      }
      if (bridgeWrist && atWrist && highX - lowX > .025 && highZ - lowZ > .025) {
        wristRings.push_back(loop);
        continue;
      }
      // Fusion's wrist is already continuous. Keep other finger openings alone;
      // the small retail Power wrist pinhole can use the same weighted corners.
      if (std::any_of(loop.begin(), loop.end(), [](auto& c) { return c.p.y >= .22; }) &&
          !(bridgeWrist && atWrist && loop.size() <= 8))
        continue;
      std::reverse(loop.begin() + 1, loop.end()); // opposite winding to the existing boundary
      std::vector< std::array< size_t, 3 > > triangles;
      if (!Triangulate(loop, triangles))
        continue;
      const size_t surf = first.a.surface;
      if (std::any_of(loop.begin(), loop.end(), [&](auto& c) {
            return c.bytes.size() != strides[surf] || c.format != first.a.format;
          }))
        continue;
      for (auto& tri : triangles)
        emit(surf, loop[tri[0]], loop[tri[1]], loop[tri[2]]);
      out.triangles += triangles.size();
      ++out.loops;
    }
    if (bridgeWrist && !wristRings.empty()) {
      if (wristRings.size() != 2)
        return false;
      auto& a = wristRings[0];
      auto& nativeB = wristRings[1];
      const size_t n = a.size(), m = nativeB.size(), surf = a[0].surface;
      if (std::any_of(nativeB.begin(), nativeB.end(), [&](auto& c) {
            return c.bytes.size() != strides[surf] || c.format != a[0].format;
          }))
        return false;
      // Reverse the other boundary and choose the phase with the least twist.
      size_t bestStart = 0;
      double best = 1e30;
      for (size_t start = 0; start < m; ++start) {
        double score = 0;
        for (size_t i = 0; i < n; ++i) {
          const auto& p = a[i].p;
          const auto& q = nativeB[(start + m - (i * m / n) % m) % m].p;
          score += (p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z);
        }
        if (score < best) {
          best = score;
          bestStart = start;
        }
      }
      std::vector< Corner > b;
      for (size_t j = 0; j < m; ++j)
        b.push_back(nativeB[(bestStart + m - j) % m]);
      size_t i = 0, j = 0;
      while (i < n || j < m) {
        if (i < n && (j == m || double(i + 1) / n < double(j + 1) / m)) {
          emit(surf, a[(i + 1) % n], a[i % n], b[j % m]);
          ++i;
        } else {
          emit(surf, a[i % n], b[j % m], b[(j + 1) % m]);
          ++j;
        }
        ++out.triangles;
      }
      ++out.wristBridges;
    }
    if (bridgeWrist) {
      const auto ring = PlugRing(originalTriangles);
      const auto corners = PlugCorners(originalTriangles, ring);
      std::vector< std::array< size_t, 3 > > triangles;
      std::vector< std::pair< size_t, std::array< Corner, 3 > > > plug;
      const auto add = [&](const std::array< size_t, 3 >& t) {
        for (const auto& a : corners[t[0]])
          for (const auto& b : corners[t[1]])
            for (const auto& c : corners[t[2]])
              if (a.surface == b.surface && b.surface == c.surface && a.format == b.format &&
                  b.format == c.format) {
                plug.push_back({a.surface, {a, b, c}});
                return true;
              }
        return false;
      };
      if (ring.size() >= 3 && Triangulate(ring, triangles) &&
          std::all_of(triangles.begin(), triangles.end(), add)) {
        for (const auto& [surf, t] : plug)
          emit(surf, t[0], t[1], t[2]);
        out.plugTriangles = plug.size();
      }
    }
    if (!out.triangles)
      return false;
    size_t cumulative = 0;
    for (size_t i = 0; i < ns; ++i) {
      auto& data = sections[si + 1 + i];
      data.resize(starts[i]);
      data.insert(data.end(), patches[i].begin(), patches[i].end());
      data.resize((data.size() + 31) & ~size_t(31), 0);
      Put32(data, 16, uint32_t(data.size() - starts[i]));
      cumulative += data.size();
      Put32(sections[si], 4 + i * 4, uint32_t(cumulative));
    }
    Bytes rebuilt(model.begin(), model.begin() + ((44 + count * 4 + 31) & ~size_t(31)));
    for (size_t i = 0; i < count; ++i) {
      Put32(rebuilt, 44 + i * 4, uint32_t(sections[i].size()));
      rebuilt.insert(rebuilt.end(), sections[i].begin(), sections[i].end());
    }
    out.model = {0x434d444c, std::move(rebuilt)};
    return true;
  } catch (const std::exception&) {
    out = {};
    return false;
  }
}
bool IsResource(uint32_t id) { return hashes.count(id) != 0; }
bool Build(uint32_t id, const Bytes& model, Result& out) {
  out = {};
  auto it = hashes.find(id);
  return it != hashes.end() && Hash(model) == it->second && PatchElbowBoundaries(model, out, true);
}
const PortCustomRes::Resource* Find(uint32_t id, const PortCustomRes::DiscReader& read) {
  if (!IsResource(id))
    return nullptr;
  std::lock_guard< std::mutex > lock(mutex);
  auto it = cache.find(id);
  if (it == cache.end()) {
    Result result;
    Bytes bytes;
    if (read(id, bytes))
      Build(id, bytes, result);
    it = cache.emplace(id, std::move(result)).first;
  }
  return it->second.model.data.empty() ? nullptr : &it->second.model;
}
void Reset() {
  std::lock_guard< std::mutex > lock(mutex);
  cache.clear();
}
} // namespace PortOffhandRepair
