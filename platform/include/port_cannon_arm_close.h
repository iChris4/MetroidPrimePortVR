// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>
#include <vector>

// Closes the mirrored suit forearm behind the arm cannon. The game never shows it from behind or
// from below, so its artists left it open there: a slit along the underside, and nothing across the
// front, where the cannon plugs in. In VR both can be looked into.
//
// Everything is derived from the loaded model, which is symmetric in X and runs along Y (+Y toward
// the cannon, +Z up). `Face` is the caller's triangle: `.v[3]`, each with `.p` and `.n` (x, y, z) and
// `.uv[channel][2]`. A new face starts as a copy of its neighbour, so it keeps the material.
namespace PortCannonArm {
struct Closed {
  size_t strips = 0; // slits closed along the underside
  size_t fills = 0;  // pinholes filled
  size_t notches = 0; // cuts between two plates closed, at the elbow end
  size_t caps = 0;   // fronts closed, two layers each
};

template < class Face >
class Closer {
  using Corner = std::decay_t< decltype(std::declval< Face& >().v[0]) >;
  using Point = decltype(Corner::p);
  using Uv = decltype(Corner::uv);
  struct Edge {
    size_t from, to; // point ids, in the direction of the face that owns the edge
    size_t face, corner;
  };
  using Loop = std::vector< Edge >;

  static constexpr float kPinhole = 0.05f;    // perimeter of a hole that is simply filled
  static constexpr float kNotchMouth = 0.012f; // the widest opening of a cut between two plates
  static constexpr float kNotchDepth = 3.f;    // its edges are longer than that many openings
  static constexpr float kShortSlit = 0.03f;  // shorter chains are notches, not the slit
  static constexpr float kHairline = 0.003f;  // half width that needs no columns
  static constexpr size_t kColumns = 6;       // across a wide slit; even, so one is the middle
  static constexpr float kUvReach = 0.015f;   // how far the texture is continued into a slit
  static constexpr float kMaxSlope = 0.6f;    // of the strip where it leaves the mesh
  static constexpr float kPlugDepth = 0.012f; // of the layer seen from the elbow, inside the arm
  static constexpr float kPlugClear = 0.0005f; // between its floor and the arm's skin
  static constexpr float kPlugNarrowest = 0.6f; // of the rim's width; nearer to the axis is no skin
  static constexpr float kCollarOut = 0.012f; // the collar that reaches into the cannon: outward
  static constexpr float kCollarIn = 0.014f;  // and toward the cannon

  std::vector< Face >& m_faces;
  std::map< std::array< int64_t, 3 >, size_t > m_ids;
  std::vector< Point > m_points;

  static Point Make(float x, float y, float z) {
    Point p{};
    p.x = x, p.y = y, p.z = z;
    return p;
  }
  static Point Sub(Point a, Point b) { return Make(a.x - b.x, a.y - b.y, a.z - b.z); }
  static Point Mix(Point a, Point b, float t) {
    return Make(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
  }
  static float Dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
  static float Length(Point a) { return std::sqrt(Dot(a, a)); }
  static Point Unit(Point a, Point fallback) {
    const float length = Length(a);
    return length > 1.e-6f ? Make(a.x / length, a.y / length, a.z / length) : fallback;
  }
  static Point Flip(Point a) { return Make(-a.x, a.y, a.z); }
  static Point Cross(Point a, Point b) {
    return Make(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
  }

  size_t Id(Point p) {
    const std::array< int64_t, 3 > key{std::llround(p.x * 10000.f), std::llround(p.y * 10000.f),
                                       std::llround(p.z * 10000.f)};
    const auto found = m_ids.emplace(key, m_points.size());
    if (found.second)
      m_points.push_back(p);
    return found.first->second;
  }
  const Corner& From(const Edge& e) const { return m_faces[e.face].v[e.corner]; }
  const Corner& To(const Edge& e) const { return m_faces[e.face].v[(e.corner + 1) % 3]; }
  const Corner& Apex(const Edge& e) const { return m_faces[e.face].v[(e.corner + 2) % 3]; }

  // The edges that belong to one face only, chained into loops.
  std::vector< Loop > Loops() {
    std::map< std::pair< size_t, size_t >, Edge > edges;
    for (size_t f = 0; f < m_faces.size(); ++f) {
      std::array< size_t, 3 > id;
      for (size_t i = 0; i < 3; ++i)
        id[i] = Id(m_faces[f].v[i].p);
      if (id[0] == id[1] || id[1] == id[2] || id[2] == id[0])
        continue;
      for (size_t i = 0; i < 3; ++i)
        edges.emplace(std::make_pair(id[i], id[(i + 1) % 3]), Edge{id[i], id[(i + 1) % 3], f, i});
    }
    std::multimap< size_t, Edge > open;
    for (const auto& item : edges)
      if (edges.count({item.first.second, item.first.first}) == 0)
        open.emplace(item.first.first, item.second);
    std::vector< Loop > loops;
    while (!open.empty()) {
      Loop loop{open.begin()->second};
      open.erase(open.begin());
      while (loop.back().to != loop.front().from) {
        const auto next = open.find(loop.back().to);
        if (next == open.end())
          break;
        loop.push_back(next->second);
        open.erase(next);
      }
      if (loop.back().to == loop.front().from)
        loops.push_back(std::move(loop));
    }
    return loops;
  }
  float Perimeter(const Loop& loop) const {
    float sum = 0.f;
    for (const auto& e : loop)
      sum += Length(Sub(m_points[e.to], m_points[e.from]));
    return sum;
  }
  void Add(const Face& like, const Corner& a, const Corner& b, const Corner& c) {
    if (Length(Cross(Sub(b.p, a.p), Sub(c.p, a.p))) < 1.e-9f)
      return;
    Face face = like;
    face.v[0] = a, face.v[1] = b, face.v[2] = c;
    m_faces.push_back(face);
  }

  void Fill(const Loop& loop) {
    Corner middle = From(loop.front());
    middle.p = middle.n = Make(0, 0, 0);
    for (auto& channel : middle.uv)
      channel[0] = channel[1] = 0.f;
    const float share = 1.f / float(loop.size());
    for (const auto& e : loop) {
      const Corner& c = From(e);
      middle.p = Make(middle.p.x + c.p.x * share, middle.p.y + c.p.y * share,
                      middle.p.z + c.p.z * share);
      middle.n = Make(middle.n.x + c.n.x, middle.n.y + c.n.y, middle.n.z + c.n.z);
      for (size_t i = 0; i < middle.uv.size(); ++i)
        for (size_t j = 0; j < 2; ++j)
          middle.uv[i][j] += c.uv[i][j] * share;
    }
    middle.n = Unit(middle.n, From(loop.front()).n);
    for (const auto& e : loop) {
      const Corner from = From(e), to = To(e);
      const Face like = m_faces[e.face];
      Add(like, to, from, middle);
    }
  }

  // The slit's edge on the -X side: it runs from the cannon toward the elbow, low, without turning
  // sideways. Its other edge is its mirror image.
  Loop Slit(const Loop& loop) const {
    const auto along = [&](const Edge& e) {
      const Point a = m_points[e.from], b = m_points[e.to];
      const float dx = b.x - a.x, dy = b.y - a.y;
      const bool away = -dx > 0.003f && -dx > 2.f * std::abs(dy);
      const bool closing = dx > 0.003f && dx > std::abs(dy);
      return a.x <= 0.f && b.x <= 0.f && a.x + b.x < 0.f && a.z < 0.f && b.z < 0.f &&
             dy <= 0.002f && !away && !closing;
    };
    const size_t n = loop.size();
    size_t start = 0;
    while (start < n && along(loop[start]))
      ++start;
    if (start == n)
      return {};
    Loop best, run;
    float bestX = 0.f;
    const auto finish = [&] {
      if (!run.empty()) {
        float x = 0.f;
        for (const auto& e : run)
          x += std::abs(m_points[e.from].x) / float(run.size());
        if (m_points[run.front().from].y - m_points[run.back().to].y >= kShortSlit &&
            (best.empty() || x < bestX))
          best = run, bestX = x;
      }
      run.clear();
    };
    for (size_t i = 1; i <= n; ++i) {
      const Edge& e = loop[(start + i) % n];
      if (along(e))
        run.push_back(e);
      else
        finish();
    }
    finish();
    return best;
  }

  // How the mesh leaves an edge: the direction in its face's plane, and the UV change per unit.
  struct Leaving {
    Point direction;
    Uv uv{};
  };
  Leaving Leave(const Edge& e) const {
    const Corner &a = From(e), &b = To(e), &c = Apex(e);
    const Point along = Sub(b.p, a.p), in = Sub(c.p, a.p);
    const float t = Dot(in, along) / std::max(Dot(along, along), 1.e-12f);
    const Point foot = Mix(a.p, b.p, t);
    const Point out = Sub(foot, c.p);
    const float height = Length(out);
    Leaving leaving{Unit(out, Make(1, 0, 0))};
    if (height > 1.e-5f)
      for (size_t i = 0; i < leaving.uv.size(); ++i)
        for (size_t j = 0; j < 2; ++j)
          leaving.uv[i][j] = (a.uv[i][j] + (b.uv[i][j] - a.uv[i][j]) * t - c.uv[i][j]) / height;
    return leaving;
  }
  static bool SameUv(const Corner& a, const Corner& b) {
    for (size_t i = 0; i < a.uv.size(); ++i)
      for (size_t j = 0; j < 2; ++j)
        if (std::abs(a.uv[i][j] - b.uv[i][j]) > 1.e-4f)
          return false;
    return true;
  }
  static float Slope(Point direction) {
    return std::clamp(direction.z / std::max(direction.x, 0.1f), -kMaxSlope, kMaxSlope);
  }

  void Strip(const Loop& slit) {
    float half = 0.f;
    std::vector< Leaving > leaving;
    for (const auto& e : slit) {
      half = std::max({half, -From(e).p.x, -To(e).p.x});
      leaving.push_back(Leave(e));
    }
    const size_t columns = half < kHairline ? 1 : kColumns;
    // One value per chain vertex, so that neighbouring rows meet.
    std::vector< float > slope;
    for (size_t i = 0; i <= slit.size(); ++i) {
      const float before = Slope(leaving[i == 0 ? 0 : i - 1].direction);
      const float after = Slope(leaving[std::min(i, slit.size() - 1)].direction);
      slope.push_back((before + after) * .5f);
    }
    std::vector< std::array< Uv, 2 > > step(slit.size());
    for (size_t i = 0; i < slit.size(); ++i)
      step[i] = {leaving[i].uv, leaving[i].uv};
    for (size_t i = 0; i + 1 < slit.size(); ++i)
      if (SameUv(To(slit[i]), From(slit[i + 1])))
        for (size_t c = 0; c < step[i][1].size(); ++c)
          for (size_t j = 0; j < 2; ++j)
            step[i][1][c][j] = step[i + 1][0][c][j] =
                (leaving[i].uv[c][j] + leaving[i + 1].uv[c][j]) * .5f;

    const auto corner = [&](const Corner& edge, float slopeHere, const Uv& uvStep, size_t column) {
      if (column == 0)
        return edge;
      Corner out = edge;
      if (column == columns) {
        out.p = Flip(edge.p), out.n = Flip(edge.n);
        return out;
      }
      const float x = edge.p.x + 2.f * -edge.p.x * float(column) / float(columns);
      const float width = -edge.p.x;
      out.p.x = column * 2 == columns ? 0.f : x;
      if (width > 1.e-6f)
        out.p.z = edge.p.z + slopeHere * (width * width - out.p.x * out.p.x) / (2.f * width);
      out.n = Unit(Mix(edge.n, Flip(edge.n), float(column) / float(columns)), Make(0, 0, -1));
      // Beyond that the image may hold another part of the suit: keep the last colour instead.
      const float distance = std::min(width - std::abs(out.p.x), kUvReach);
      for (size_t i = 0; i < out.uv.size(); ++i)
        for (size_t j = 0; j < 2; ++j)
          out.uv[i][j] += uvStep[i][j] * distance;
      return out;
    };
    for (size_t row = 0; row < slit.size(); ++row) {
      const Corner from = From(slit[row]), to = To(slit[row]);
      const Face like = m_faces[slit[row].face];
      for (size_t c = 0; c < columns; ++c) {
        const Corner a = corner(from, slope[row], step[row][0], c),
                     b = corner(from, slope[row], step[row][0], c + 1),
                     d = corner(to, slope[row + 1], step[row][1], c),
                     e = corner(to, slope[row + 1], step[row][1], c + 1);
        // The neighbour runs from -> to along column 0, so the strip runs to -> from. Split every
        // quad along the diagonal that keeps the two halves mirror images.
        if (c * 2 < columns) {
          Add(like, d, a, b);
          Add(like, d, b, e);
        } else {
          Add(like, d, a, e);
          Add(like, a, b, e);
        }
      }
    }
  }

  // Cuts between two plates run from the elbow end toward the cannon: the ring goes in along one
  // plate and comes back along the other. Joins the two, from the mouth to the bottom.
  size_t Notches(const Loop& ring) {
    const size_t n = ring.size();
    // From the corner nearest the elbow, which is not inside a cut.
    size_t start = 0;
    for (size_t i = 1; i < n; ++i)
      if (m_points[ring[i].from].y < m_points[ring[start].from].y)
        start = i;
    const auto at = [&](size_t i) -> const Edge& { return ring[(start + i) % n]; };
    const auto point = [&](size_t i) { return m_points[at(i).from]; };
    size_t closed = 0;
    // Edges first .. first + count - 1; the longest cut from each corner on.
    for (size_t first = 0, done = 0; first < n; ++first) {
      if (first < done)
        continue;
      size_t best = 0;
      float path = 0.f;
      const float whole = Perimeter(ring);
      for (size_t count = 1; count < n - 1 && path < whole * .5f; ++count) {
        path += Length(Sub(point(first + count), point(first + count - 1)));
        const float mouth = Length(Sub(point(first + count), point(first)));
        if (count > 2 && mouth < kNotchMouth && path > kNotchDepth * mouth)
          best = count;
      }
      if (best == 0)
        continue;
      size_t low = first, high = first + best;
      while (high - low > 1) {
        // Take the edge that leaves the shorter rung.
        const bool fromLow = high - low == 2 || Length(Sub(point(low + 1), point(high))) <=
                                                    Length(Sub(point(low), point(high - 1)));
        const Edge edge = at(fromLow ? low : high - 1);
        const Corner from = From(edge), to = To(edge);
        // Colour and light of the plate the edge belongs to.
        Corner across = fromLow ? from : to;
        across.p = point(fromLow ? high : low);
        Add(Face(m_faces[edge.face]), to, from, across);
        fromLow ? ++low : --high;
      }
      ++closed;
      done = first + best;
    }
    return closed;
  }

  // How far the arm's skin, the first `skin` faces, lies on the way from the axis to a point: 1 when
  // there is none before it.
  float SkinBefore(Point axis, Point point, size_t skin) const {
    const Point way = Sub(point, axis);
    float nearest = 1.f;
    for (size_t f = 0; f < skin; ++f) {
      const auto& v = m_faces[f].v;
      const Point ab = Sub(v[1].p, v[0].p), ac = Sub(v[2].p, v[0].p), to = Sub(axis, v[0].p);
      const Point across = Cross(way, ac);
      const float det = Dot(ab, across);
      if (std::abs(det) < 1.e-12f)
        continue;
      const Point up = Cross(to, ab);
      const float a = Dot(to, across) / det, b = Dot(way, up) / det, t = Dot(ac, up) / det;
      if (a >= -1.e-4f && b >= -1.e-4f && a + b <= 1.0002f && t > kPlugNarrowest)
        nearest = std::min(nearest, t);
    }
    return nearest;
  }
  // The width of the cup's floor at each corner of the rim, of the rim's: the wall between the two
  // stays inside the skin, or it shows as black patches on the arm.
  std::vector< float > Narrowing(const Loop& ring, Point middle, size_t skin) const {
    constexpr int kAcross = 4, kDown = 3;
    std::vector< float > width(ring.size(), 1.f);
    for (size_t i = 0; i < ring.size(); ++i)
      for (int s = 0; s <= kAcross; ++s)
        for (int k = 1; k <= kDown; ++k) {
          const float down = float(k) / float(kDown);
          Point rim = Mix(From(ring[i]).p, To(ring[i]).p, float(s) / float(kAcross));
          rim.y -= kPlugDepth * down;
          const Point axis = Make(middle.x, rim.y, middle.z);
          const float clear = kPlugClear * down / std::max(Length(Sub(rim, axis)), kPlugClear);
          const float floor = 1.f - (1.f - SkinBefore(axis, rim, skin) + clear) / down;
          for (const size_t corner : {i, (i + 1) % ring.size()})
            width[corner] = std::max(kPlugNarrowest, std::min(width[corner], floor));
        }
    return width;
  }

  // Two layers with their inner sides outward: each is seen only as the inside of the arm, which is
  // drawn black, whether one looks from the elbow or through the cannon. The one seen from the elbow
  // is a cup, open toward the cannon: its floor lies clear of the other layer and of the cannon's own
  // edge at the rim, which would flicker through it. The arm narrows behind its rim, so the cup does.
  //
  // `collar`: the rim plugs into the cannon, whose throat has the same size, so when a shot kicks the
  // cannon back a hairline opens between the two. A black collar behind the throat fills it.
  void Cap(const Loop& ring, bool collar, size_t skin) {
    Point middle = Make(0, 0, 0);
    for (const auto& e : ring) {
      const Point p = From(e).p;
      const float share = 1.f / float(ring.size());
      middle = Make(middle.x + p.x * share, middle.y + p.y * share, middle.z + p.z * share);
    }
    const auto at = [](Corner corner, Point p, float facing) {
      corner.p = p;
      corner.n = Make(0, facing, 0);
      return corner;
    };
    const std::vector< float > narrowing = Narrowing(ring, middle, skin);
    const auto cup = [&](const Corner& c, float width) {
      return at(c, Make(middle.x + (c.p.x - middle.x) * width, c.p.y - kPlugDepth,
                        middle.z + (c.p.z - middle.z) * width), 1.f);
    };
    const auto reach = [&](const Corner& c) {
      const Point out = Unit(Make(c.p.x - middle.x, 0, c.p.z - middle.z), Make(0, 0, 1));
      return at(c, Make(c.p.x + out.x * kCollarOut, c.p.y + kCollarIn, c.p.z + out.z * kCollarOut), 1.f);
    };
    for (size_t i = 0; i < ring.size(); ++i) {
      const Edge& e = ring[i];
      const Face like = m_faces[e.face];
      const Corner from = at(From(e), From(e).p, 1.f), to = at(To(e), To(e).p, 1.f);
      const Corner cupFrom = cup(from, narrowing[i]), cupTo = cup(to, narrowing[(i + 1) % ring.size()]);
      Add(like, to, from, cupFrom);
      Add(like, to, cupFrom, cupTo);
      Add(like, cupTo, cupFrom, at(from, Make(middle.x, middle.y - kPlugDepth, middle.z), 1.f));
      if (!collar) {
        Add(like, at(from, from.p, -1.f), at(to, to.p, -1.f), at(from, middle, -1.f));
        continue;
      }
      const Corner outFrom = reach(from), outTo = reach(to);
      Add(like, from, to, outTo);
      Add(like, from, outTo, outFrom);
      Add(like, at(outFrom, outFrom.p, -1.f), at(outTo, outTo.p, -1.f),
          at(from, Make(middle.x, middle.y + kCollarIn, middle.z), -1.f));
    }
  }

public:
  explicit Closer(std::vector< Face >& faces) : m_faces(faces) {}

  Closed Run() {
    Closed closed;
    for (const auto& loop : Loops()) {
      if (Perimeter(loop) < kPinhole) {
        Fill(loop);
        ++closed.fills;
        continue;
      }
      const Loop slit = Slit(loop);
      if (!slit.empty()) {
        Strip(slit);
        ++closed.strips;
      }
    }
    for (const auto& loop : Loops())
      closed.notches += Notches(loop);
    // What is left are the ends of each separate shell: close the one toward the cannon.
    const auto loops = Loops();
    std::vector< size_t > shell(m_points.size());
    for (size_t i = 0; i < shell.size(); ++i)
      shell[i] = i;
    const auto root = [&](size_t i) {
      while (shell[i] != i)
        i = shell[i] = shell[shell[i]];
      return i;
    };
    for (const auto& face : m_faces) {
      const size_t a = root(Id(face.v[0].p));
      shell[root(Id(face.v[1].p))] = a;
      shell[root(Id(face.v[2].p))] = a;
    }
    struct End {
      const Loop* ring = nullptr;
      float y = 0.f;
      size_t count = 0;
    };
    std::map< size_t, End > fronts;
    for (const auto& loop : loops) {
      if (Perimeter(loop) < kPinhole)
        continue;
      float y = 0.f;
      for (const auto& e : loop)
        y += m_points[e.from].y / float(loop.size());
      End& end = fronts[root(loop.front().from)];
      if (++end.count == 1 || y > end.y)
        end.ring = &loop, end.y = y;
    }
    // The Power Suit's arm is two shells, one in the other: the foremost plugs into the cannon.
    float foremost = -std::numeric_limits< float >::max();
    for (const auto& item : fronts)
      if (item.second.count > 1)
        foremost = std::max(foremost, item.second.y);
    const size_t skin = m_faces.size();
    for (const auto& item : fronts)
      if (item.second.count > 1) {
        Cap(*item.second.ring, item.second.y == foremost, skin);
        ++closed.caps;
      }
    return closed;
  }
};

template < class Face >
Closed Close(std::vector< Face >& faces) {
  return Closer< Face >(faces).Run();
}
} // namespace PortCannonArm
