// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the rest of Samus's helmet, for the headset's full helmet view (VISOR HELMET).
//
// The games model only the strips of the helmet a television shows: the brow with its rim, and the
// two cheek pieces, all cut off a little past the edges of a 4:3 picture. A headset sees past the
// cuts, so the strips end in mid-air. This builds what is missing out of the loaded models
// themselves, with their own materials: the rims and everything else cut off at the sides go on
// round the head, the brow closes into a dome over it, the cheek pieces go on down and close below
// the chin. The openings stay open: the visor's sides and the gap between the cheek pieces.
//
// Both games' helmets are the same strip of a cylinder standing about the head (x to the right, y
// ahead, z up), cut level at the top and the bottom, so the work is done in the shell's own
// coordinates: the angle about the axis (0 ahead), the distance from it, and the height. The panels'
// painted outline ends at the cuts too; it is drawn on, from where the texture leaves it. The pieces
// share their corners with each other and with the model, so that nothing shows between them and
// nothing is drawn twice, which a see-through helmet (Helmet Opacity) would show as lines.
//
// A model that is not that helmet (a mod's) gives nothing, and is left as it is.
//
// No game types here: tests/port_vr_helmet_shell.cpp checks it. The same code in both PrimedGun
// forks, under each fork's own license line.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace PortVr::HelmetShell {

constexpr float kPi = 3.14159265f;

struct Vertex {
    std::array<float, 3> pos{};
    std::array<float, 3> nrm{};
    std::array<float, 2> uv{};
};

struct Triangle {
    int material = 0;
    std::array<Vertex, 3> v{};
};

using Mesh = std::vector<Triangle>;

// The upright cylinder the helmet's strips lie on, its axis at x = 0, and the height the dome or
// the bowl begins at.
struct Shell {
    float axis_y = 0.0f;
    float radius = 0.0f;
    float start = 0.0f;
};

enum class Half { Brow, Cheeks };

namespace detail {

constexpr float kDegrees = kPi / 180.0f;
constexpr float kLevel = 0.06f;       // how far a cut's vertices are from level
// How much of the painted panels is taken off at the cut and drawn anew: the cheeks' border line
// along it, and on the brow the upper part of the outline too, which leans in for the cut.
constexpr float kBrowRedrawn = 2.65f, kCheekRedrawn = 0.45f;
constexpr float kBowlHeight = 14.0f;  // the dome's and the bowl's height over the cut, at the axis
constexpr float kRowStep = 2.0f;
constexpr float kColumnStep = 3.3f;
constexpr float kSame = 1e-3f; // corners this near are one
constexpr float kBehind = 9.0f; // nothing farther behind the axis: the camera is some 4 units behind it
constexpr float kSurroundTiles = 0.2f; // the near-black surround's repeats per unit
constexpr float kEndAngle = 82.0f * kDegrees; // the bowl's end, past straight down

// Where the panels' textures have their outline, the same art in both games: a line one texel wide,
// from grey to near-black. They lean in toward the cut (their place and lean at the starts); the
// panel's straight left border is what the new outline is cut from.
struct TextureLine {
    float u, v, lean; // lean: u per v
};
constexpr TextureLine kBrowLine{0.958f, 0.42f, -0.155f};
constexpr TextureLine kCheekLine{0.876f, 0.833f, -0.25f};
constexpr TextureLine kInnerLine{0.108f, 0.114f, 0.17f};
constexpr float kBorderDarkU = 0.016f, kBorderEdgeU = 0.023f, kBorderLineU = 0.031f, kBorderPanelU = 0.055f;
constexpr float kPanelTopV = 0.42f, kPanelBottomV = 0.83f; // plain panel, clear of its corners
constexpr float kInnerPlainU = 0.65f; // the inner one, as dark as the other from here

struct Polar {
    float angle = 0.0f;
    float distance = 0.0f;
    float height = 0.0f;
};

struct Point {
    float along = 0.0f; // round the shell from straight ahead, in units at the shell's radius
    float out = 0.0f;   // away from the cut, along the shell
};

inline Polar ToPolar(const Shell& shell, const std::array<float, 3>& p) {
    return {std::atan2(p[0], p[1] - shell.axis_y), std::hypot(p[0], p[1] - shell.axis_y), p[2]};
}

inline std::array<float, 3> ToPosition(const Shell& shell, const Polar& p) {
    return {p.distance * std::sin(p.angle), shell.axis_y + p.distance * std::cos(p.angle), p.height};
}

inline std::array<float, 3> Turned(const std::array<float, 3>& n, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    return {n[0] * c + n[1] * s, n[1] * c - n[0] * s, n[2]};
}

// The texture coordinates of a flat piece as a plain function of the place on the shell.
struct Mapping {
    float along = 0.0f, height = 0.0f; // the reference vertex
    std::array<float, 2> uv{}, per_along{}, per_height{};
    std::array<float, 2> At(float a, float h) const {
        return {uv[0] + per_along[0] * (a - along) + per_height[0] * (h - height),
                uv[1] + per_along[1] * (a - along) + per_height[1] * (h - height)};
    }
};

inline std::optional<Mapping> Map(const Shell& shell, const Triangle& t) {
    std::array<Polar, 3> p;
    for (int i = 0; i < 3; ++i) p[i] = ToPolar(shell, t.v[i].pos);
    const float a1 = (p[1].angle - p[0].angle) * shell.radius, a2 = (p[2].angle - p[0].angle) * shell.radius;
    const float h1 = p[1].height - p[0].height, h2 = p[2].height - p[0].height;
    const float det = a1 * h2 - a2 * h1;
    if (std::fabs(det) < 1e-4f) return std::nullopt;
    Mapping m{p[0].angle * shell.radius, p[0].height, t.v[0].uv, {}, {}};
    for (int k = 0; k < 2; ++k) {
        const float u1 = t.v[1].uv[k] - t.v[0].uv[k], u2 = t.v[2].uv[k] - t.v[0].uv[k];
        m.per_along[k] = (u1 * h2 - u2 * h1) / det;
        m.per_height[k] = (a1 * u2 - a2 * u1) / det;
    }
    return m;
}

// Whether a piece is behind the player's head, whole.
inline bool Behind(const Shell& shell, const Triangle& t) {
    return std::max({t.v[0].pos[1], t.v[1].pos[1], t.v[2].pos[1]}) < shell.axis_y - kBehind;
}

// An edge only one triangle has: where the model stops. `a` to `b` runs the way the triangle does.
struct OpenEdge {
    const Triangle* owner = nullptr;
    Vertex a, b, other;
};

inline std::vector<OpenEdge> OpenEdges(const Mesh& mesh) {
    std::map<std::array<int, 3>, int> ids;
    const auto id = [&](const Vertex& v) {
        std::array<int, 3> key;
        for (int i = 0; i < 3; ++i) key[i] = static_cast<int>(std::lround(v.pos[i] * 1000.0f));
        return ids.emplace(key, static_cast<int>(ids.size())).first->second;
    };
    std::map<std::pair<int, int>, std::pair<int, OpenEdge>> edges;
    for (const Triangle& t : mesh) {
        const std::array<int, 3> n{id(t.v[0]), id(t.v[1]), id(t.v[2])};
        if (n[0] == n[1] || n[1] == n[2] || n[2] == n[0]) continue;
        for (int i = 0; i < 3; ++i) {
            const int j = (i + 1) % 3;
            auto& edge = edges[{std::min(n[i], n[j]), std::max(n[i], n[j])}];
            if (edge.first++ == 0) edge.second = {&t, t.v[i], t.v[j], t.v[(i + 2) % 3]};
        }
    }
    std::vector<OpenEdge> open;
    for (const auto& [key, edge] : edges) {
        if (edge.first == 1) open.push_back(edge.second);
    }
    return open;
}

inline std::pair<float, float> Heights(const Mesh& mesh) {
    float low = 1e9f, high = -1e9f;
    for (const Triangle& t : mesh) {
        for (const Vertex& v : t.v) {
            low = std::min(low, v.pos[2]);
            high = std::max(high, v.pos[2]);
        }
    }
    return {low, high};
}

inline float WidestAngle(const Mesh& mesh, const Shell& shell) {
    float widest = 0.0f;
    for (const Triangle& t : mesh) {
        for (const Vertex& v : t.v) widest = std::max(widest, std::fabs(ToPolar(shell, v.pos).angle));
    }
    return widest;
}

// Whether the triangles wind counterclockwise about their normals (seen from where they show).
inline bool WindsWithNormals(const Mesh& mesh) {
    int with = 0;
    for (const Triangle& t : mesh) {
        std::array<float, 3> e, f;
        for (int i = 0; i < 3; ++i) {
            e[i] = t.v[1].pos[i] - t.v[0].pos[i];
            f[i] = t.v[2].pos[i] - t.v[0].pos[i];
        }
        const float dot = (e[1] * f[2] - e[2] * f[1]) * t.v[0].nrm[0] + (e[2] * f[0] - e[0] * f[2]) * t.v[0].nrm[1] +
                          (e[0] * f[1] - e[1] * f[0]) * t.v[0].nrm[2];
        with += dot > 0.0f ? 1 : -1;
    }
    return with >= 0;
}

// Takes everything past `height` (above it with `up`) off the triangles in the materials given.
inline Mesh Clip(const Mesh& mesh, float height, bool up, std::array<int, 2> materials) {
    Mesh kept;
    for (const Triangle& t : mesh) {
        if (t.material != materials[0] && t.material != materials[1]) {
            kept.push_back(t);
            continue;
        }
        std::vector<Vertex> corners;
        for (int i = 0; i < 3; ++i) {
            const Vertex &a = t.v[i], &b = t.v[(i + 1) % 3];
            const float da = (height - a.pos[2]) * (up ? 1.0f : -1.0f), db = (height - b.pos[2]) * (up ? 1.0f : -1.0f);
            if (da >= 0.0f) corners.push_back(a);
            if ((da > 0.0f && db < 0.0f) || (da < 0.0f && db > 0.0f)) {
                const float f = da / (da - db);
                Vertex v;
                for (int k = 0; k < 3; ++k) {
                    v.pos[k] = a.pos[k] + f * (b.pos[k] - a.pos[k]);
                    v.nrm[k] = a.nrm[k] + f * (b.nrm[k] - a.nrm[k]);
                }
                for (int k = 0; k < 2; ++k) v.uv[k] = a.uv[k] + f * (b.uv[k] - a.uv[k]);
                corners.push_back(v);
            }
        }
        for (std::size_t i = 2; i < corners.size(); ++i) {
            kept.push_back({t.material, {corners[0], corners[i - 1], corners[i]}});
        }
    }
    return kept;
}

// A corner of the new pieces: its place on the shell unrolled, and there on the helmet.
struct Node {
    Point p;
    std::array<float, 3> pos{}, nrm{};
};

using Row = std::vector<Node>;  // outward from straight ahead
using Edge = std::vector<Node>; // next from the cut; `out` always increases

inline Node Between(const Node& a, const Node& b, float t) {
    Node n;
    n.p = {a.p.along + t * (b.p.along - a.p.along), a.p.out + t * (b.p.out - a.p.out)};
    for (int i = 0; i < 3; ++i) {
        n.pos[i] = a.pos[i] + t * (b.pos[i] - a.pos[i]);
        n.nrm[i] = a.nrm[i] + t * (b.nrm[i] - a.nrm[i]);
    }
    return n;
}

// The painted panels past a cut, on the dome over the head or the bowl under the chin, on one side
// of the face (1: the right). Their curves are drawn on the shell unrolled (Point).
class Painter {
public:
    // `profile`: how far from the axis the model's own flat pieces are, by angle (first), from
    // straight ahead outward.
    Painter(const Shell& shell, std::vector<std::pair<float, float>> profile, bool up, float side, bool winds_with_normals, Mesh& mesh)
        : m_shell(shell), m_profile(std::move(profile)), m_up(up ? 1.0f : -1.0f), m_side(side),
          m_flip((side * m_up > 0.0f) != winds_with_normals), m_mesh(mesh) {}

    static float Length() { return kBowlHeight * kPi / 2.0f; }

    Node At(Point p) const {
        const float tilt = p.out / kBowlHeight, angle = m_side * p.along / m_shell.radius;
        const float c = p.out < Length() - kSame ? std::cos(tilt) : 0.0f, s = std::sin(tilt);
        return {p, ToPosition(m_shell, {angle, Distance(std::fabs(angle)) * c, m_shell.start + m_up * kBowlHeight * s}),
                {-std::sin(angle) * c, -std::cos(angle) * c, -m_up * s}};
    }

    // Where the rows get corners: those of the model's own row at the cut. The pieces are flat
    // between them, so rows close together do not fold over each other.
    void SetColumns(const Row& cut) {
        m_columns.clear();
        for (const Node& n : cut) m_columns.push_back(n.p.along);
    }

    // The row from one corner to another.
    Row Across(const Node& left, const Node& right) const {
        constexpr float kNarrow = 0.05f;
        Row row{left};
        const float width = right.p.along - left.p.along;
        for (const float along : m_columns) {
            if (along > left.p.along + kNarrow && along < right.p.along - kNarrow) {
                row.push_back(At({along, left.p.out + (right.p.out - left.p.out) * (along - left.p.along) / width}));
            }
        }
        row.push_back(right);
        return row;
    }

    // The band between a row and the next one away from the cut. They need not have as many corners.
    template <typename Uv>
    void Band(int material, const Row& row, const Row& next, Uv uv) {
        std::size_t i = 0, j = 0;
        while (i + 1 < row.size() || j + 1 < next.size()) {
            if (j + 1 == next.size() || (i + 1 < row.size() && row[i + 1].p.along <= next[j + 1].p.along + kSame)) {
                Corners(material, row[i], row[i + 1], next[j], uv(row[i].p), uv(row[i + 1].p), uv(next[j].p));
                ++i;
            } else {
                Corners(material, row[i], next[j + 1], next[j], uv(row[i].p), uv(next[j + 1].p), uv(next[j].p));
                ++j;
            }
        }
    }

    // `a` to `b` runs outward from straight ahead, `c` is farther from the cut or `b` is.
    void Corners(int material, const Node& a, const Node& b, const Node& c, std::array<float, 2> uv_a, std::array<float, 2> uv_b,
                 std::array<float, 2> uv_c) {
        if (a.pos == b.pos || b.pos == c.pos || c.pos == a.pos) return;
        Triangle t{material, {Vertex{a.pos, a.nrm, uv_a}, Vertex{b.pos, b.nrm, uv_b}, Vertex{c.pos, c.nrm, uv_c}}};
        if (m_flip) std::swap(t.v[1], t.v[2]);
        if (!Behind(m_shell, t)) m_mesh.push_back(t);
    }

private:
    // On the straight line between the two corners about it.
    float Distance(float angle) const {
        if (angle <= m_profile.front().first) return m_profile.front().second;
        for (std::size_t i = 1; i < m_profile.size(); ++i) {
            const auto [a0, d0] = m_profile[i - 1];
            const auto [a1, d1] = m_profile[i];
            if (angle <= a1 && a1 - a0 > 1e-4f) {
                return d0 * d1 * std::sin(a1 - a0) / (d0 * std::sin(angle - a0) + d1 * std::sin(a1 - angle));
            }
        }
        return m_profile.back().second;
    }

    Shell m_shell;
    std::vector<std::pair<float, float>> m_profile;
    std::vector<float> m_columns;
    float m_up, m_side;
    bool m_flip;
    Mesh& m_mesh;
};

// The corner an edge has at `out`, on the straight line between its own two about it.
inline Node On(const Edge& edge, float out) {
    if (out <= edge.front().p.out + kSame) return edge.front();
    for (std::size_t i = 1; i < edge.size(); ++i) {
        if (out < edge[i].p.out - kSame) {
            return Between(edge[i - 1], edge[i], (out - edge[i - 1].p.out) / (edge[i].p.out - edge[i - 1].p.out));
        }
        if (out <= edge[i].p.out + kSame) return edge[i];
    }
    return edge.back();
}

// The part of a row between two of its places, with corners there.
inline Row Part(const Row& row, const Node& from, const Node& to) {
    Row part{from};
    for (const Node& n : row) {
        if (n.p.along > from.p.along + kSame && n.p.along < to.p.along - kSame) part.push_back(n);
    }
    part.push_back(to);
    return part;
}

// The row's corner at `along`: its own one row it, or one on the straight line between two.
inline Node Pick(const Row& row, float along) {
    for (const Node& n : row) {
        if (std::fabs(n.p.along - along) < 0.02f) return n;
    }
    for (std::size_t i = 1; i < row.size(); ++i) {
        if (along < row[i].p.along) {
            return Between(row[i - 1], row[i], (along - row[i - 1].p.along) / (row[i].p.along - row[i - 1].p.along));
        }
    }
    return row.back();
}

// Straight away from the cut, with corners at the `stops` where rows end.
inline Edge Straight(const Painter& painter, const Node& first, std::initializer_list<float> stops) {
    Edge edge{first};
    for (const float stop : stops) {
        const float from = edge.back().p.out;
        const int steps = std::max(1, static_cast<int>(std::ceil((stop - from) / kRowStep)));
        for (int i = 1; i <= steps; ++i) edge.push_back(painter.At({first.p.along, i < steps ? from + (stop - from) * i / steps : stop}));
    }
    return edge;
}

// Fills between two edges, from a row they have both to `last`; returns the row there.
template <typename Uv>
Row Fill(Painter& painter, int material, const Edge& left, const Edge& right, Row row, float last, Uv uv) {
    // The rows meet every corner of the two edges. Where both have one at about the same place,
    // the row runs from the one to the other.
    constexpr float kLevelRow = 0.3f, kNone = 1e9f;
    float l = row.front().p.out, r = row.back().p.out;
    const auto next = [&](const Edge& edge, float from) {
        for (const Node& n : edge) {
            if (n.p.out > from + kSame) return n.p.out < last - kSame ? n.p.out : kNone;
        }
        return kNone;
    };
    while (l < last || r < last) {
        const float a = next(left, l), b = next(right, r);
        float to_l = last, to_r = last;
        if (std::min(a, b) < kNone) {
            to_l = a < b + kLevelRow ? a : std::max(l, b);
            to_r = b < a + kLevelRow ? b : std::max(r, a);
        }
        const int parts = std::max(1, static_cast<int>(std::ceil(std::max(to_l - l, to_r - r) / kRowStep - 0.01f)));
        for (int i = 1; i <= parts; ++i) {
            const float t = static_cast<float>(i) / parts;
            Row across = painter.Across(On(left, i < parts ? l + (to_l - l) * t : to_l), On(right, i < parts ? r + (to_r - r) * t : to_r));
            painter.Band(material, row, across, uv);
            row = std::move(across);
        }
        l = to_l;
        r = to_r;
    }
    return row;
}

// An outline: the painted line's own curve, and how far its dark side and the panel's reach from it
// (`dark` negative: on its left as it goes out), by corner.
struct Stroke {
    std::vector<Point> line;
    std::vector<float> dark, light;
};

// The panel's side of an outline: as good as nothing on the cut, where the painted line has another
// texture beside it.
inline std::vector<float> Eased(const std::vector<Point>& line, float light) {
    std::vector<float> eased;
    for (const Point& p : line) eased.push_back(light * std::clamp(0.15f + 0.6f * p.out, 0.0f, 1.0f));
    return eased;
}

// The curve `width` beside the stroke's, given by corner. It begins level with it on the cut, and
// ends straight above or below its end, where every outline here lies level.
template <typename Width>
Edge Beside(const Painter& painter, const Row& cut, const std::vector<Point>& line, Width width) {
    std::vector<Point> moved;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const Point& a = line[i > 0 ? i - 1 : 0];
        const Point& b = line[i + 1 < line.size() ? i + 1 : i];
        const float da = b.along - a.along, dz = b.out - a.out, n = std::hypot(da, dz), w = width(i);
        if (i == 0) {
            moved.push_back({line[i].along + w * n / dz, line[i].out});
        } else if (i + 1 == line.size()) {
            moved.push_back({line[i].along, line[i].out - (da > 0.0f ? w : -w)});
        } else {
            moved.push_back({line[i].along + w * dz / n, line[i].out - w * da / n});
        }
    }
    for (std::size_t i = 1; i < moved.size(); ++i) moved[i].out = std::max(moved[i].out, moved[i - 1].out + 2.0f * kSame);
    for (std::size_t i = moved.size() - 1; i > 0; --i) moved[i - 1].out = std::min(moved[i - 1].out, moved[i].out - 2.0f * kSame);
    Edge edge{Pick(cut, moved.front().along)};
    for (std::size_t i = 1; i < moved.size(); ++i) edge.push_back(painter.At(moved[i]));
    return edge;
}

// The panel's outline from `from`, leaving it at `slope` (along per out) and turning over to end
// level at `to`: a cubic, about a quarter of an ellipse.
inline std::vector<Point> Outline(Point from, float slope, Point to) {
    constexpr float kLeave = 0.35f, kRound = 0.7f, kMeet = 1.15f;
    constexpr int kSteps = 12;
    const float rise = to.out - from.out;
    const Point c1{from.along + slope * kLeave * rise, from.out + kLeave * rise};
    // No farther back than where the first line would meet the last one, or the curve would wave.
    const float meet = std::fabs(from.along + slope * rise - to.along);
    const float reach = std::min(kRound * std::fabs(from.along - to.along), kMeet * meet);
    const Point c2{to.along + std::copysign(reach, from.along - to.along), to.out};
    std::vector<Point> curve;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps, r = 1.0f - t;
        const float w[4] = {r * r * r, 3.0f * r * r * t, 3.0f * r * t * t, t * t * t};
        curve.push_back({w[0] * from.along + w[1] * c1.along + w[2] * c2.along + w[3] * to.along,
                         w[0] * from.out + w[1] * c1.out + w[2] * c2.out + w[3] * to.out});
    }
    return curve;
}

// The outline itself between its two edges: the panel's own left border, its dark side next from
// the panel. `scale`: the texture's u per unit.
inline void Draw(Painter& painter, int material, const Stroke& stroke, float scale, const Edge& dark, const Edge& panel) {
    float run = 0.0f;
    const auto wave = [](float x) {
        const float t = std::fmod(x * 0.19f, 0.8f);
        return kPanelTopV + (t < 0.4f ? t : 0.8f - t);
    };
    const bool turned = stroke.dark.front() < 0.0f; // the dark side is nearer straight ahead
    for (std::size_t i = 1; i < stroke.line.size(); ++i) {
        const float length = std::hypot(stroke.line[i].along - stroke.line[i - 1].along, stroke.line[i].out - stroke.line[i - 1].out);
        const float v0 = wave(run), v1 = wave(run + length);
        const auto at = [&](std::size_t k, bool of_dark, float v) {
            return std::array<float, 2>{kBorderLineU + (of_dark ? -std::fabs(stroke.dark[k]) : stroke.light[k]) * scale, v};
        };
        const Edge &a = turned ? dark : panel, &b = turned ? panel : dark;
        painter.Corners(material, a[i - 1], b[i - 1], b[i], at(i - 1, turned, v0), at(i - 1, !turned, v0), at(i, !turned, v1));
        painter.Corners(material, a[i - 1], b[i], a[i], at(i - 1, turned, v0), at(i, !turned, v1), at(i, turned, v1));
        run += length;
    }
}

// Gives every open edge a corner where another piece has one, so that no crack shows there.
inline void Stitch(Mesh& mesh) {
    constexpr float kNear = 4.0f * kSame;
    struct Piece {
        Triangle t;
        std::array<bool, 3> open{};
    };
    std::vector<Piece> work; // from the last to the first: they keep their order
    for (auto t = mesh.rbegin(); t != mesh.rend(); ++t) work.push_back({*t});
    std::vector<std::array<float, 3>> corners;
    for (const OpenEdge& edge : OpenEdges(mesh)) {
        corners.push_back(edge.a.pos);
        corners.push_back(edge.b.pos);
        Piece& piece = work[mesh.size() - 1 - (edge.owner - mesh.data())];
        for (int i = 0; i < 3; ++i) piece.open[i] = piece.open[i] || piece.t.v[i].pos == edge.a.pos;
    }
    std::sort(corners.begin(), corners.end());
    corners.erase(std::unique(corners.begin(), corners.end()), corners.end());
    mesh.clear();
    while (!work.empty()) {
        const Piece piece = work.back();
        work.pop_back();
        bool split = false;
        for (int i = 0; i < 3 && !split; ++i) {
            if (!piece.open[i]) continue;
            const int j = (i + 1) % 3, k = (i + 2) % 3;
            const Vertex &a = piece.t.v[i], &b = piece.t.v[j], &c = piece.t.v[k];
            std::array<float, 3> d;
            for (int n = 0; n < 3; ++n) d[n] = b.pos[n] - a.pos[n];
            const float length2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], length = std::sqrt(length2);
            // The corners are in the order of their x: only those beside the edge matter.
            const float low = std::min(a.pos[0], b.pos[0]) - kNear, high = std::max(a.pos[0], b.pos[0]) + kNear;
            for (auto p = std::lower_bound(corners.begin(), corners.end(), std::array<float, 3>{low, -1e9f, -1e9f});
                 p != corners.end() && (*p)[0] <= high; ++p) {
                const float at = (((*p)[0] - a.pos[0]) * d[0] + ((*p)[1] - a.pos[1]) * d[1] + ((*p)[2] - a.pos[2]) * d[2]) / length2;
                if (at * length < kNear || (1.0f - at) * length < kNear) continue;
                float off = 0.0f;
                for (int n = 0; n < 3; ++n) {
                    const float e = (*p)[n] - (a.pos[n] + at * d[n]);
                    off += e * e;
                }
                if (off > kNear * kNear) continue;
                Vertex m{*p, {}, {}};
                for (int n = 0; n < 3; ++n) m.nrm[n] = a.nrm[n] + at * (b.nrm[n] - a.nrm[n]);
                for (int n = 0; n < 2; ++n) m.uv[n] = a.uv[n] + at * (b.uv[n] - a.uv[n]);
                work.push_back({{piece.t.material, {m, b, c}}, {true, piece.open[j], false}});
                work.push_back({{piece.t.material, {a, m, c}}, {true, false, piece.open[k]}});
                split = true;
                break;
            }
        }
        if (!split) mesh.push_back(piece.t);
    }
}

} // namespace detail

// The shell a helmet model lies on, from the level cut at its top (the brow) or its bottom (the
// cheeks). Nothing for a model that does not end in one.
inline std::optional<Shell> FitShell(const Mesh& mesh, Half half) {
    if (mesh.empty()) return std::nullopt;
    const auto [low, high] = detail::Heights(mesh);
    const float cut = half == Half::Brow ? high : low;
    double n = 0, sy = 0, sq = 0, syy = 0, syq = 0;
    float left = 0.0f, right = 0.0f;
    std::vector<std::array<float, 2>> points;
    for (const Triangle& t : mesh) {
        for (const Vertex& v : t.v) {
            if (std::fabs(v.pos[2] - cut) > detail::kLevel) continue;
            const double y = v.pos[1], q = double(v.pos[0]) * v.pos[0] + y * y;
            n += 1, sy += y, sq += q, syy += y * y, syq += y * q;
            left = std::min(left, v.pos[0]);
            right = std::max(right, v.pos[0]);
            points.push_back({v.pos[0], v.pos[1]});
        }
    }
    const double det = n * syy - sy * sy;
    if (n < 12 || std::fabs(det) < 1e-3) return std::nullopt;
    const double slope = (n * syq - sy * sq) / det;
    const double square = (sq - slope * sy) / n + slope * slope / 4.0;
    if (square <= 0.0) return std::nullopt;
    const Shell shell{static_cast<float>(slope / 2.0), static_cast<float>(std::sqrt(square)),
                      half == Half::Brow ? cut - detail::kBrowRedrawn : cut + detail::kCheekRedrawn};
    if (shell.radius < 8.0f || shell.radius > 40.0f || std::min(right, -left) < 0.6f * shell.radius) return std::nullopt;
    for (const auto& p : points) {
        if (std::fabs(std::hypot(p[0], p[1] - shell.axis_y) - shell.radius) > 0.4f) return std::nullopt;
    }
    return shell;
}

// Everything the model ends with at its sides goes on round the head. A strip in the material
// `from` goes on in `to` (the cheek panel's own texture ends there; its surround goes on).
inline void SweepSides(const Mesh& mesh, const Shell& shell, Mesh& out, int from = -1, int to = -1) {
    using namespace detail;
    const float widest = WidestAngle(mesh, shell);
    if (widest < 45.0f * kDegrees || widest > 100.0f * kDegrees) return;
    // As many steps for every edge, so that the strips share their corners.
    const int steps = static_cast<int>(std::ceil((kPi - widest) * shell.radius / kColumnStep));
    for (const OpenEdge& edge : OpenEdges(mesh)) {
        const Polar a = ToPolar(shell, edge.a.pos), b = ToPolar(shell, edge.b.pos), c = ToPolar(shell, edge.other.pos);
        if (a.angle * b.angle <= 0.0f || std::fabs(a.angle - b.angle) > 1.2f * kDegrees ||
            std::min(std::fabs(a.angle), std::fabs(b.angle)) < widest - 2.0f * kDegrees ||
            std::fabs(c.angle) > std::fabs(a.angle) + 0.1f * kDegrees ||
            std::fabs(a.angle - b.angle) * shell.radius > std::hypot(a.distance - b.distance, a.height - b.height)) {
            continue;
        }
        // How the texture runs on past the edge: its change per unit round the shell, from the
        // triangle that ends there.
        const float length2 = (b.distance - a.distance) * (b.distance - a.distance) + (b.height - a.height) * (b.height - a.height);
        if (length2 < 1e-6f) continue;
        const float t = ((c.distance - a.distance) * (b.distance - a.distance) + (c.height - a.height) * (b.height - a.height)) / length2;
        const float across = (c.angle - (a.angle + t * (b.angle - a.angle))) * shell.radius;
        const bool replaced = edge.owner->material == from;
        std::array<float, 2> per_along{};
        if (std::fabs(across) > 0.05f) {
            for (int k = 0; k < 2; ++k) {
                per_along[k] = (edge.other.uv[k] - (edge.a.uv[k] + t * (edge.b.uv[k] - edge.a.uv[k]))) / across;
            }
        }
        const float end = a.angle > 0.0f ? kPi : -kPi;
        const auto at = [&](const Vertex& v, const Polar& p, int step) {
            const float angle = p.angle + (end - p.angle) * step / steps;
            Vertex moved{step > 0 ? ToPosition(shell, {angle, p.distance, p.height}) : v.pos, Turned(v.nrm, angle - p.angle), {}};
            const float run = (angle - p.angle) * shell.radius;
            moved.uv = replaced ? std::array<float, 2>{angle * shell.radius * kSurroundTiles, p.height * kSurroundTiles}
                                : std::array<float, 2>{v.uv[0] + per_along[0] * run, v.uv[1] + per_along[1] * run};
            return moved;
        };
        const int material = replaced ? to : edge.owner->material;
        for (int step = 0; step < steps; ++step) {
            const Vertex a0 = at(edge.a, a, step), b0 = at(edge.b, b, step), a1 = at(edge.a, a, step + 1), b1 = at(edge.b, b, step + 1);
            for (const Triangle& piece : {Triangle{material, {b0, a0, a1}}, Triangle{material, {b0, a1, b1}}}) {
                if (!Behind(shell, piece)) out.push_back(piece);
            }
        }
    }
}

namespace detail {

// What the model ends with beside the gap over the chin, at its lower cut, without the material `skip`.
inline std::vector<OpenEdge> ChinEdges(const Mesh& mesh, const Shell& shell, int skip) {
    std::vector<OpenEdge> edges;
    const float low = Heights(mesh).first;
    if (low > shell.start + 1.0f) return edges;
    for (const OpenEdge& edge : OpenEdges(mesh)) {
        const Polar a = ToPolar(shell, edge.a.pos), b = ToPolar(shell, edge.b.pos), c = ToPolar(shell, edge.other.pos);
        const float across = std::hypot(b.distance - a.distance, (b.angle - a.angle) * shell.radius);
        if (edge.owner->material == skip || std::max(a.height, b.height) > low + 0.6f || across < 1e-3f ||
            std::max(std::fabs(a.angle), std::fabs(b.angle)) > 27.0f * kDegrees ||
            std::fabs(b.height - a.height) > 0.4f * across || c.height < 0.5f * (a.height + b.height) + 0.05f) {
            continue;
        }
        edges.push_back(edge);
    }
    return edges;
}

inline int ChinSteps() { return static_cast<int>(std::ceil(kEndAngle * kBowlHeight / kRowStep)); }

// The model's corner `v` at its lower cut, so many steps down the bowl. `tilt`: how far that is.
inline Vertex DownTheChin(const Shell& shell, const Vertex& v, int step, float* tilt_there = nullptr) {
    const Polar p = ToPolar(shell, v.pos);
    // Its end is a little way down the bowl already.
    const float begin = std::asin(std::clamp((shell.start - p.height) / kBowlHeight, -0.5f, 0.5f));
    const float tilt = begin + (kEndAngle - begin) * step / ChinSteps(), cosine = std::cos(tilt), sine = std::sin(tilt);
    if (tilt_there != nullptr) *tilt_there = tilt;
    if (step == 0) return v;
    // The normal leans with the bowl: its part away from the axis turns down, its upward
    // part outward.
    const float away = v.nrm[0] * std::sin(p.angle) + v.nrm[1] * std::cos(p.angle);
    const float round = v.nrm[0] * std::cos(p.angle) - v.nrm[1] * std::sin(p.angle);
    const float leaned = away * cosine + v.nrm[2] * sine;
    return {ToPosition(shell, {p.angle, p.distance * cosine / std::cos(begin), shell.start - kBowlHeight * sine}),
            {leaned * std::sin(p.angle) + round * std::cos(p.angle), leaned * std::cos(p.angle) - round * std::sin(p.angle),
             v.nrm[2] * cosine - away * sine},
            v.uv};
}

// The model's end at `start`, with its sides, on one side of the face: the row the new pieces begin
// at. It goes on to straight behind the head.
inline Row Cut(const Mesh& mesh, const Shell& shell, const Painter& painter, float side) {
    Row row;
    for (const OpenEdge& edge : OpenEdges(mesh)) {
        if (std::fabs(edge.a.pos[2] - shell.start) > kSame || std::fabs(edge.b.pos[2] - shell.start) > kSame) continue;
        for (const Vertex* v : {&edge.a, &edge.b}) {
            const float along = side * ToPolar(shell, v->pos).angle * shell.radius;
            if (along > -kSame) row.push_back({{along < kSame ? 0.0f : along, 0.0f}, v->pos, v->nrm});
        }
    }
    std::sort(row.begin(), row.end(), [](const Node& a, const Node& b) { return a.p.along < b.p.along; });
    row.erase(std::unique(row.begin(), row.end(), [](const Node& a, const Node& b) { return b.p.along - a.p.along < kSame; }), row.end());
    if (row.empty()) return row;
    const float from = row.back().p.along, to = kPi * shell.radius;
    const int steps = std::max(1, static_cast<int>(std::ceil((to - from) / kColumnStep)));
    for (int i = 1; i <= steps; ++i) row.push_back(painter.At({from + (to - from) * i / steps, 0.0f}));
    return row;
}

} // namespace detail

// Everything beside the gap over the chin that the model ends with at its lower cut goes on down
// and under (`shell`: the cheeks'), as it is there: what runs along the gap (the rim, the light on
// it) is painted across its width only. Edges in the material `skip` (the cheek panel, which Extend
// paints) are left.
inline void SweepChin(const Mesh& mesh, const Shell& shell, Mesh& out, int skip = -1) {
    using namespace detail;
    for (const OpenEdge& edge : ChinEdges(mesh, shell, skip)) {
        for (int step = 0; step < ChinSteps(); ++step) {
            const Vertex a0 = DownTheChin(shell, edge.a, step), b0 = DownTheChin(shell, edge.b, step);
            const Vertex a1 = DownTheChin(shell, edge.a, step + 1), b1 = DownTheChin(shell, edge.b, step + 1);
            out.push_back({edge.owner->material, {b0, a0, a1}});
            out.push_back({edge.owner->material, {b0, a1, b1}});
        }
    }
}

// The brow or the cheeks with the rest of them, sides and all. False (and nothing in `out`) for a
// model that is not the helmet's.
inline bool Extend(const Mesh& mesh, const Shell& shell, Half half, Mesh& out) {
    using namespace detail;
    const bool brow = half == Half::Brow;
    const auto [low, high] = Heights(mesh);
    const float cut = brow ? high : low;
    const float start = shell.start;
    // The cut's edges from straight ahead outward: which material runs where.
    struct Span {
        const Triangle* owner;
        float from, to;
        Polar at_from, at_to;
    };
    std::vector<Span> spans;
    for (const OpenEdge& edge : OpenEdges(mesh)) {
        const Polar a = ToPolar(shell, edge.a.pos), b = ToPolar(shell, edge.b.pos);
        const float from = std::min(a.angle, b.angle) * shell.radius, to = std::max(a.angle, b.angle) * shell.radius;
        if (std::fabs(a.height - cut) < kLevel && std::fabs(b.height - cut) < kLevel && from > -0.01f && to - from > 0.2f) {
            const bool forward = a.angle < b.angle;
            spans.push_back({edge.owner, from, to, forward ? a : b, forward ? b : a});
        }
    }
    if (spans.size() < 4) return false;
    std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.from < b.from; });
    // Where the outer line of a panel in `material` crosses the new panels' start, how it leans
    // there, and how fast the texture runs.
    struct Crossing {
        float along, slope, scale;
    };
    const auto cross = [&](int material, const TextureLine& line) -> std::optional<Crossing> {
        for (const Span& span : spans) {
            if (span.owner->material != material) continue;
            const std::optional<Mapping> m = Map(shell, *span.owner);
            if (!m) continue;
            // u(along, start) = line.u + line.lean * (v(along, start) - line.v)
            const float gain = m->per_along[0] - line.lean * m->per_along[1];
            if (gain < 0.02f) continue;
            const std::array<float, 2> uv = m->At(span.from, start);
            const float along = span.from + (line.u + line.lean * (uv[1] - line.v) - uv[0]) / gain;
            if (along < span.from - 0.3f || along > span.to + 0.3f || std::fabs(uv[1] - line.v) > 0.05f) continue;
            const float outward = brow ? 1.0f : -1.0f;
            return Crossing{along, outward * (line.lean * m->per_height[1] - m->per_height[0]) / gain, m->per_along[0]};
        }
        return std::nullopt;
    };
    const int panel = brow ? spans.front().owner->material : spans.back().owner->material;
    // The near-black surround: past the brow's panel, and between the chin's rim and the cheek's.
    int surround = -1, inner = -1;
    if (brow) {
        surround = spans.back().owner->material;
    } else {
        for (std::size_t i = 1; i < spans.size() && inner < 0; ++i) {
            if (spans[i].owner->material != spans[i - 1].owner->material && spans[i].to - spans[i].from > 0.5f) {
                surround = spans[i - 1].owner->material;
                inner = spans[i].owner->material;
            }
        }
    }
    if (surround < 0 || surround == panel || inner == panel || inner == surround) return false;
    const std::optional<Crossing> outer = cross(panel, brow ? kBrowLine : kCheekLine);
    if (!outer || std::fabs(outer->scale) < 0.03f) return false;
    const std::optional<Crossing> border = brow ? std::nullopt : cross(inner, kInnerLine);
    float rim = 0.0f, seam_at = 0.0f;
    if (!brow) {
        std::size_t i = 0;
        while (spans[i].owner->material != inner) ++i;
        rim = spans[i].from;
        while (spans[i].owner->material != panel) ++i;
        seam_at = spans[i].from;
        if (!border || border->along < rim || border->along + 3.0f > outer->along) return false;
    }

    std::vector<std::pair<float, float>> profile;
    for (const Span& span : spans) {
        for (const Polar& p : {span.at_from, span.at_to}) {
            if (profile.empty() || p.angle > profile.back().first + 1e-4f) profile.emplace_back(p.angle, p.distance);
        }
    }
    const Mesh kept = Clip(mesh, start, brow, {panel, brow ? surround : inner});
    Mesh added = kept;
    SweepSides(kept, shell, added, brow ? -1 : panel, brow ? -1 : surround);
    const Mesh ended = added;
    const bool with_normals = WindsWithNormals(mesh);
    const float scale = std::fabs(outer->scale);
    const float dark = (kBorderLineU - kBorderDarkU) / scale, light = (kBorderPanelU - kBorderLineU) / scale;
    const auto surround_uv = [&](Point p) { return std::array<float, 2>{p.along * kSurroundTiles, (start + p.out) * kSurroundTiles}; };
    const auto panel_uv = [&](Point p) {
        // Up and down the plain part of the panel, from where the model leaves it.
        const float range = kPanelBottomV - kPanelTopV;
        const float t = std::fmod(p.out * 0.19f + (brow ? range : 0.0f), 2.0f * range);
        return std::array<float, 2>{0.007f + 0.82f * p.along / outer->along, kPanelBottomV - (t < range ? t : 2.0f * range - t)};
    };
    for (const float side : {1.0f, -1.0f}) {
        Painter painter(shell, profile, brow, side, with_normals, added);
        const Row row = Cut(ended, shell, painter, side);
        if (row.size() < 6) return false;
        const float end = brow ? Painter::Length() : kEndAngle * kBowlHeight;
        painter.SetColumns(row);
        if (brow) {
            // The dome's outline, up and over to its crown. The panel's dark divider runs up its
            // middle: the panel's texture has it along its left border, which is straight ahead.
            constexpr float kCrown = 8.3f;
            const float divider = (kBorderEdgeU - 0.007f) * outer->along / 0.82f;
            const std::vector<Point> line = Outline({outer->along, 0.0f}, outer->slope, {divider, kCrown});
            const Stroke stroke{line, std::vector<float>(line.size(), dark), Eased(line, light)};
            const Edge outside = Beside(painter, row, line, [&](std::size_t) { return dark; });
            const Edge inside = Beside(painter, row, line, [&](std::size_t i) { return -stroke.light[i]; });
            const float under_crown = kCrown - light, over_crown = kCrown + dark;
            const Edge middle = Straight(painter, row.front(), {under_crown, over_crown, end});
            const Edge behind = Straight(painter, row.back(), {over_crown, end});
            const Row under = Fill(painter, panel, middle, inside, Part(row, row.front(), inside.front()), under_crown, panel_uv);
            Draw(painter, panel, stroke, scale, outside, inside);
            Row over = Fill(painter, surround, middle, {inside.back(), outside.back()}, under, over_crown, surround_uv);
            const Row beside = Fill(painter, surround, outside, behind, Part(row, outside.front(), row.back()), over_crown, surround_uv);
            over.insert(over.end(), beside.begin() + 1, beside.end());
            Fill(painter, surround, middle, behind, over, end, surround_uv);
            continue;
        }
        // Down beside the gap: the outer edge of what SweepChin takes on there, the rim's surround.
        const OpenEdge* last = nullptr;
        const Vertex* corner = nullptr;
        float widest = 0.0f;
        const std::vector<OpenEdge> chin_edges = ChinEdges(mesh, shell, inner);
        for (const OpenEdge& edge : chin_edges) {
            for (const Vertex* v : {&edge.a, &edge.b}) {
                const float along = side * ToPolar(shell, v->pos).angle * shell.radius;
                if (along > widest) widest = along, corner = v, last = &edge;
            }
        }
        if (last == nullptr || std::fabs(widest - row.front().p.along) > 0.5f) return false;
        Edge rim_edge{row.front()};
        for (int step = 0; step <= ChinSteps(); ++step) {
            float tilt = 0.0f;
            const Vertex v = DownTheChin(shell, *corner, step, &tilt);
            if (tilt * kBowlHeight > rim_edge.back().p.out + kSame) rim_edge.push_back({{widest, tilt * kBowlHeight}, v.pos, v.nrm});
        }
        // The cheek panel: down beside the chin's rim, its outer line turning in to meet that. The
        // line beside the rim straightens up from the lean it has in the texture.
        constexpr float kFoot = 6.9f, kCorner = 1.6f, kLean = 0.8f;
        float under_foot = 0.0f; // where its outline ends below, level with a corner of the rim
        for (const Node& n : rim_edge) {
            if (std::fabs(n.p.out - kFoot) < std::fabs(under_foot - kFoot)) under_foot = n.p.out;
        }
        const float foot = under_foot - dark;
        const Edge behind = Straight(painter, row.back(), {under_foot, end});
        std::vector<Point> chin;
        for (const float o : {0.0f, 0.4f, 0.8f, 3.0f}) {
            const float t = std::min(o, kLean);
            chin.push_back({border->along + border->slope * (t - t * t / (2.0f * kLean)), o});
        }
        const float down = chin.back().along;
        for (int i = 0; i <= 6; ++i) {
            const float t = i * kPi / 12.0f;
            chin.push_back({down + kCorner * (1.0f - std::cos(t)), foot - kCorner * (1.0f - std::sin(t))});
        }
        const std::vector<Point> line = Outline({outer->along, 0.0f}, outer->slope, {down + kCorner, foot});
        // Its dark side has only as much room as the rim leaves it, up to the corner.
        const float room = std::clamp(0.7f * (down - std::max(rim, widest)), (kBorderLineU - kBorderEdgeU) / scale * 1.2f, dark);
        const auto chin_dark = [&](std::size_t i) { return i < 4 ? room : room + (dark - room) * (i - 4) / 6.0f; };
        const Stroke stroke{line, std::vector<float>(line.size(), dark), Eased(line, light)};
        Stroke chin_stroke{chin, {}, Eased(chin, light)};
        for (std::size_t i = 0; i < chin.size(); ++i) chin_stroke.dark.push_back(-chin_dark(i));
        const Edge outside = Beside(painter, row, line, [&](std::size_t) { return dark; });
        const Edge inside = Beside(painter, row, line, [&](std::size_t i) { return -stroke.light[i]; });
        const Edge chin_outside = Beside(painter, row, chin, [&](std::size_t i) { return -chin_dark(i); });
        const Edge chin_inside = Beside(painter, row, chin, [&](std::size_t i) { return chin_stroke.light[i]; });
        Row bottom = Fill(painter, surround, rim_edge, chin_outside, Part(row, row.front(), chin_outside.front()), under_foot, surround_uv);
        const Row beside = Fill(painter, surround, outside, behind, Part(row, outside.front(), row.back()), under_foot, surround_uv);
        bottom.insert(bottom.end(), beside.begin() + 1, beside.end());
        Fill(painter, surround, rim_edge, behind, bottom, end, surround_uv);
        // The panel's two textures meet along a line down the cheek; the inner one, lighter toward
        // its border, is mirrored about the start until it is as plain as the other.
        constexpr float kMirrored = 1.4f;
        const Edge seam = Straight(painter, Pick(row, seam_at), {kMirrored});
        const auto inner_uv = [&](Point p) {
            const float u = kInnerLine.u + (p.along - border->along) * border->scale, t = std::min(p.out / kMirrored, 1.0f);
            return std::array<float, 2>{u + t * (std::max(kInnerPlainU, u) - u), kInnerLine.v + p.out * 0.2f};
        };
        Row across = Fill(painter, inner, chin_inside, seam, Part(row, chin_inside.front(), seam.front()), kMirrored, inner_uv);
        const Row outward = Fill(painter, panel, seam, inside, Part(row, seam.front(), inside.front()), kMirrored, panel_uv);
        across.insert(across.end(), outward.begin() + 1, outward.end());
        Fill(painter, panel, chin_inside, inside, across, foot - light, panel_uv);
        Draw(painter, panel, stroke, scale, outside, inside);
        Draw(painter, panel, chin_stroke, scale, chin_outside, chin_inside);
    }
    if (!brow) SweepChin(mesh, shell, added, inner);
    Stitch(added);
    out = std::move(added);
    return true;
}

// The light on the rims and the glow along them, with their ends going on beside the rims.
inline void ExtendTrim(const Mesh& mesh, const Shell& cheeks, Mesh& out) {
    out = mesh;
    SweepSides(mesh, cheeks, out);
    SweepChin(mesh, cheeks, out);
}

} // namespace PortVr::HelmetShell
