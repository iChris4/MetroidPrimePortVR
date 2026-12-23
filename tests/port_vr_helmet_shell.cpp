// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: the full helmet view's geometry (platform/include/vr/vr_helmet_shell.h), on a helmet
// made up here in the games' shape: what is covered, what stays open, and the models it leaves alone.
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_helmet_shell.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {

using namespace PortVr::HelmetShell;

constexpr float kDegree = kPi / 180.0f;
constexpr float kRadius = 20.0f;
constexpr float kAxis = 3.0f;
constexpr int kPanel = 0, kSurround = 1, kInner = 2, kLight = 3;
// The camera, a little behind the axis, at the height the openings are about.
constexpr std::array<float, 3> kEye{0.0f, kAxis - 4.0f, 0.0f};

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr helmet shell regression failed: %s\n", what);
    std::abort();
  }
}

using Uv = std::function<std::array<float, 2>(float along, float height)>;

Vertex On(float along, float height, const Uv& uv) {
  const float angle = along / kRadius;
  return {{kRadius * std::sin(angle), kAxis + kRadius * std::cos(angle), height},
          {-std::sin(angle), -std::cos(angle), 0.0f},
          uv(std::fabs(along), height)};
}

// A strip of the cylinder on both sides of the face, between two lengths round it from straight
// ahead and two heights.
void Strip(Mesh& mesh, int material, float from, float to, float low, float high, const Uv& uv) {
  const int columns = static_cast<int>(std::ceil((to - from) / 2.0f));
  for (const float side : {1.0f, -1.0f}) {
    for (int c = 0; c < columns; ++c) {
      const float a = side * (from + (to - from) * c / columns), b = side * (from + (to - from) * (c + 1) / columns);
      const Vertex v[4] = {On(a, low, uv), On(b, low, uv), On(a, high, uv), On(b, high, uv)};
      if (side > 0.0f) {
        mesh.push_back({material, {v[0], v[1], v[3]}});
        mesh.push_back({material, {v[0], v[3], v[2]}});
      } else {
        mesh.push_back({material, {v[0], v[3], v[1]}});
        mesh.push_back({material, {v[0], v[2], v[3]}});
      }
    }
  }
}

std::array<float, 2> Plain(float along, float height) { return {along * 0.1f, height * 0.1f}; }

// Cut level at 16; its panel's outline crosses the new part's start 12 along.
Mesh Brow() {
  Mesh mesh;
  constexpr float kCut = 16.0f, kStart = kCut - 2.65f;
  Strip(mesh, kPanel, 0.0f, 14.0f, 9.0f, kCut,
        [&](float along, float height) { return std::array<float, 2>{0.951f * along / 12.0f, 0.42f - 0.05f * (height - kStart)}; });
  Strip(mesh, kSurround, 14.0f, 26.0f, 9.0f, kCut, Plain);
  return mesh;
}

// Cut level at -16, open over the chin to 3 on both sides.
Mesh Cheeks() {
  Mesh mesh;
  constexpr float kCut = -16.0f;
  Strip(mesh, kSurround, 3.0f, 4.0f, kCut, -9.0f, Plain);
  Strip(mesh, kInner, 4.0f, 8.0f, kCut, -9.0f,
        [](float along, float) { return std::array<float, 2>{0.108f + 0.1f * (along - 4.5f), 0.114f}; });
  Strip(mesh, kPanel, 8.0f, 26.0f, kCut, -9.0f,
        [](float along, float) { return std::array<float, 2>{0.876f + 0.05f * (along - 19.0f), 0.833f}; });
  return mesh;
}

// How many triangles a look from the eye passes through.
int Hits(const Mesh& mesh, float azimuth, float elevation) {
  const std::array<float, 3> d{std::sin(azimuth * kDegree) * std::cos(elevation * kDegree),
                               std::cos(azimuth * kDegree) * std::cos(elevation * kDegree), std::sin(elevation * kDegree)};
  const auto cross = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return std::array<float, 3>{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
  };
  const auto dot = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  };
  const auto minus = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
    return std::array<float, 3>{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
  };
  int hits = 0;
  for (const Triangle& t : mesh) {
    const auto e = minus(t.v[1].pos, t.v[0].pos), f = minus(t.v[2].pos, t.v[0].pos), h = cross(d, f);
    const float det = dot(e, h);
    if (std::fabs(det) < 1e-7f) continue;
    const auto s = minus(kEye, t.v[0].pos), q = cross(s, e);
    const float u = dot(s, h) / det, v = dot(d, q) / det;
    if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && dot(f, q) / det > 0.0f) ++hits;
  }
  return hits;
}

bool Covered(const Mesh& mesh, float from_azimuth, float to_azimuth, float from_elevation, float to_elevation) {
  for (float a = from_azimuth; a <= to_azimuth; a += 2.7f) {
    for (float e = from_elevation; e <= to_elevation; e += 1.9f) {
      if (Hits(mesh, a, e) == 0 || Hits(mesh, -a, e) == 0) return false;
    }
  }
  return true;
}

// A helmet the player sees through (Helmet Opacity) shows whatever is drawn twice as a line.
bool OneLayer(const Mesh& mesh, float from_azimuth, float to_azimuth, float from_elevation, float to_elevation) {
  for (float a = from_azimuth; a <= to_azimuth; a += 1.13f) {
    for (float e = from_elevation; e <= to_elevation; e += 0.71f) {
      if (Hits(mesh, a, e) > 1 || Hits(mesh, -a, e) > 1) return false;
    }
  }
  return true;
}

// The pieces share their corners: what is open is where the helmet ends, never between two of them.
bool Whole(const Mesh& mesh, const Shell& shell, Half half) {
  for (const detail::OpenEdge& edge : detail::OpenEdges(mesh)) {
    const float x = 0.5f * std::fabs(edge.a.pos[0] + edge.b.pos[0]), y = 0.5f * (edge.a.pos[1] + edge.b.pos[1]);
    const float z = 0.5f * (edge.a.pos[2] + edge.b.pos[2]);
    const bool visor = std::fabs(z) < 9.01f, behind = y < shell.axis_y - detail::kBehind;
    const bool chin = half == Half::Cheeks && x < kRadius * std::sin(3.0f / kRadius) + 0.01f;
    const bool below = half == Half::Cheeks && z < shell.start - detail::kBowlHeight * std::sin(detail::kEndAngle) + 0.01f;
    if (!visor && !behind && !chin && !below) return false;
  }
  return true;
}

// Where along the new part's start the drawn outline begins, on the right: the middle of its edge
// to the dark side and the painted line's place there.
bool OutlineStartsAt(const Mesh& mesh, float start, float along) {
  constexpr float kNear = 0.02f;
  bool found = false;
  for (const Triangle& t : mesh) {
    for (const Vertex& v : t.v) {
      if (t.material != kPanel || v.pos[0] < 0.0f || std::fabs(v.pos[2] - start) > 1e-3f) continue;
      if (std::fabs(v.uv[0] - detail::kBorderDarkU) > 1e-4f) continue;
      // The strip's scale is the panel's: u per unit along.
      const float scale = detail::kBrowLine.u / along, dark = (detail::kBorderLineU - detail::kBorderDarkU) / scale;
      const float at = std::atan2(v.pos[0], v.pos[1] - kAxis) * kRadius;
      if (std::fabs(at - dark - along) > kNear) return false;
      found = true;
    }
  }
  return found;
}

void Sane(const Mesh& mesh) {
  Check(mesh.size() < 5000, "not too many triangles");
  for (const Triangle& t : mesh) {
    Check(t.material == kPanel || t.material == kSurround || t.material == kInner, "in the model's own materials");
    for (const Vertex& v : t.v) {
      for (const float f : v.pos) Check(std::isfinite(f) && std::fabs(f) < 60.0f, "places");
      for (const float f : v.uv) Check(std::isfinite(f), "texture coordinates");
      Check(std::fabs(std::hypot(v.nrm[0], std::hypot(v.nrm[1], v.nrm[2])) - 1.0f) < 0.02f, "normals");
    }
  }
}

void BrowGoesOverTheHead() {
  const Mesh mesh = Brow();
  const auto shell = FitShell(mesh, Half::Brow);
  Check(shell && std::fabs(shell->axis_y - kAxis) < 0.05f && std::fabs(shell->radius - kRadius) < 0.05f &&
            std::fabs(shell->start - (16.0f - 2.65f)) < 1e-3f,
        "the brow's shell is found");
  Mesh out;
  Check(Extend(mesh, *shell, Half::Brow, out), "the brow is the helmet's");
  Sane(out);
  Check(!Covered(mesh, 0.0f, 80.0f, 28.0f, 60.0f), "the model alone leaves the view open above it");
  Check(Covered(out, 0.0f, 100.0f, 28.0f, 85.0f), "with the rest, all above the brow is covered, past the sides too");
  Check(Hits(out, 0.0f, 0.0f) == 0 && Hits(out, 60.0f, 5.0f) == 0, "the view under it stays open");
  Check(OneLayer(out, 0.3f, 100.0f, 28.2f, 85.0f), "nothing over the brow is drawn twice");
  Check(Whole(out, *shell, Half::Brow), "no gaps between the brow's pieces");
  Check(OutlineStartsAt(out, shell->start, 12.0f * detail::kBrowLine.u / 0.951f), "the outline goes on where the painted one ends");
}

void CheeksCloseBelow() {
  const Mesh mesh = Cheeks();
  const auto shell = FitShell(mesh, Half::Cheeks);
  Check(shell && std::fabs(shell->axis_y - kAxis) < 0.05f && std::fabs(shell->start - (-16.0f + 0.45f)) < 1e-3f,
        "the cheeks' shell is found");
  Mesh out;
  Check(Extend(mesh, *shell, Half::Cheeks, out), "the cheeks are the helmet's");
  Sane(out);
  Check(Covered(out, 24.0f, 95.0f, -75.0f, -30.0f), "beside the chin it is closed to the bottom and past the sides");
  for (float e = -70.0f; e < 0.0f; e += 5.0f) Check(Hits(out, 0.0f, e) == 0, "the gap over the chin stays open");
  Check(Hits(out, 60.0f, -5.0f) == 0, "and so do the visor's sides");
  Check(OneLayer(out, 0.3f, 95.0f, -75.0f, -28.2f), "nothing below the cheeks is drawn twice");
  Check(Whole(out, *shell, Half::Cheeks), "no gaps between the cheeks' pieces");
}

void NothingBehindTheHead() {
  for (const Half half : {Half::Brow, Half::Cheeks}) {
    const Mesh mesh = half == Half::Brow ? Brow() : Cheeks();
    Mesh out;
    Extend(mesh, *FitShell(mesh, half), half, out);
    for (const Triangle& t : out) {
      Check(t.v[0].pos[1] > kAxis - 15.0f, "nothing is built where nobody can look");
    }
  }
}

void LightFollowsTheRims() {
  const Mesh cheeks = Cheeks();
  const Shell shell = *FitShell(cheeks, Half::Cheeks);
  Mesh light, out;
  Strip(light, kLight, 3.0f, 26.0f, -9.5f, -9.0f, Plain);
  ExtendTrim(light, shell, out);
  Check(out.size() > light.size() && detail::WidestAngle(light, shell) < 80.0f * kDegree &&
            detail::WidestAngle(out, shell) > 100.0f * kDegree,
        "a rim's light goes on round the head");
  Mesh lamp;
  Strip(lamp, kLight, 5.0f, 7.0f, -9.5f, -9.0f, Plain);
  ExtendTrim(lamp, shell, out);
  Check(out.size() == lamp.size(), "a lamp of its own does not");
}

void OtherModels() {
  Mesh out;
  Check(!FitShell({}, Half::Brow), "nothing at all");
  Mesh flat;
  for (int i = 0; i < 12; ++i) {
    flat.push_back({0, {Vertex{{i * 1.0f, 5.0f, 0.0f}}, Vertex{{i + 1.0f, 5.0f, 0.0f}}, Vertex{{i * 1.0f, 5.0f, 4.0f}}}});
  }
  Check(!FitShell(flat, Half::Brow), "a flat model");
  Mesh plain;
  Strip(plain, kPanel, 0.0f, 26.0f, 9.0f, 16.0f, Plain);
  const auto shell = FitShell(plain, Half::Brow);
  Check(shell && !Extend(plain, *shell, Half::Brow, out) && out.empty(), "a shell without the helmet's panels");
  const Mesh cheeks = Cheeks();
  const auto wrong = FitShell(cheeks, Half::Brow);
  Check((!wrong || !Extend(cheeks, *wrong, Half::Brow, out)) && out.empty(), "the cheeks taken for the brow");
}

} // namespace

int main() {
  BrowGoesOverTheHead();
  CheeksCloseBelow();
  NothingBehindTheHead();
  LightFollowsTheRims();
  OtherModels();
  std::puts("vr helmet shell tests passed");
  return 0;
}
