#include "port_offhand_plug.h"
#include "port_offhand_repair.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
using Bytes = std::vector< uint8_t >;
static void Check(bool x) {
  if (!x)
    std::abort();
}
static void Put(Bytes& b, size_t p, uint32_t v) {
  for (int i = 0; i < 4; i++)
    b[p + i] = uint8_t(v >> (24 - 8 * i));
}
static uint32_t Get(const Bytes& b, size_t p) {
  return uint32_t(b[p]) << 24 | uint32_t(b[p + 1]) << 16 | uint32_t(b[p + 2]) << 8 | b[p + 3];
}
static void F(Bytes& b, float x) {
  uint32_t u;
  std::memcpy(&u, &x, 4);
  size_t p = b.size();
  b.resize(p + 4);
  Put(b, p, u);
}
static Bytes Fixture(bool splitWrist = false) {
  std::array< Bytes, 8 > s;
  s[0].resize(64);
  Put(s[0], 4, 1);
  Put(s[0], 8, 20);
  Put(s[0], 20, 0x30f);
  for (float y : (splitWrist ? std::vector< float >{0.f, .276f, .281f, .55f}
                             : std::vector< float >{0.f, .3f}))
    for (auto xz : std::array< std::array< float, 2 >, 4 >{
             {{-.02f, -.02f}, {.02f, -.02f}, {.02f, .02f}, {-.02f, .02f}}}) {
      F(s[1], xz[0]);
      F(s[1], y);
      F(s[1], xz[1]);
    }
  s[2].resize(splitWrist ? 192 : 96);
  s[3].resize(32);
  s[4].resize(32);
  s[5].resize(32);
  s[6].resize(32);
  Put(s[6], 0, 1);
  s[7].resize(64);
  s[7].push_back(0x90);
  s[7].push_back(0);
  s[7].push_back(splitWrist ? 48 : 24);
  auto corner = [&](int i) {
    s[7].push_back(0);
    s[7].push_back(uint8_t(i));
    for (int j = 0; j < 4; ++j)
      s[7].push_back(0);
  };
  for (int part = 0; part < (splitWrist ? 2 : 1); ++part)
    for (int i = 0; i < 4; ++i) {
      int j = (i + 1) % 4;
      for (int v : {i, j, j + 4, i, j + 4, i + 4})
        corner(v + part * 8);
    }
  s[7].resize((s[7].size() + 31) & ~size_t(31));
  Put(s[7], 16, uint32_t(s[7].size() - 64));
  Put(s[6], 4, uint32_t(s[7].size()));
  Bytes out(96);
  Put(out, 0, 0xdeadbabe);
  Put(out, 4, 2);
  Put(out, 8, 5);
  Put(out, 36, 8);
  Put(out, 40, 1);
  for (int i = 0; i < 8; ++i) {
    Put(out, 44 + 4 * i, uint32_t(s[i].size()));
    out.insert(out.end(), s[i].begin(), s[i].end());
  }
  return out;
}
struct TubeCorner {
  struct {
    double x, y, z;
  } p;
  std::array< long long, 3 > key;
  size_t surface;
};
using TubeTriangle = std::array< TubeCorner, 3 >;
// A six-sided tube along the arm, its sides split at each of `ys`; every band is its own surface.
static void Tube(std::vector< TubeTriangle >& out, const std::vector< double >& ys, double radius,
                 double x) {
  const auto corner = [&](size_t band, size_t row, int i) {
    const double angle = (i % 6) * 1.0471975511965976;
    TubeCorner c{{x + radius * std::cos(angle), ys[row], radius * std::sin(angle)}, {}, band};
    c.key = {std::llround(c.p.x * 1e5), std::llround(c.p.y * 1e5), std::llround(c.p.z * 1e5)};
    return c;
  };
  for (size_t band = 0; band + 1 < ys.size(); ++band)
    for (int i = 0; i < 6; ++i) {
      const auto a = corner(band, band, i), b = corner(band, band, i + 1),
                 c = corner(band, band + 1, i + 1), d = corner(band, band + 1, i);
      out.push_back({a, c, b});
      out.push_back({a, d, c});
    }
}
static void CheckPlug() {
  using PortOffhandRepair::PlugRing;
  std::vector< TubeTriangle > arm;
  Tube(arm, {0., .1, .2, .45}, .04, 0.);
  auto ring = PlugRing(arm);
  Check(ring.size() == 6);
  double area = 0;
  for (size_t i = 0; i < ring.size(); ++i) {
    const auto &a = ring[i].p, &b = ring[(i + 1) % ring.size()].p;
    Check(a.y == .2);
    area += a.z * b.x - a.x * b.z; // twice the part of the ring's area that faces along +y
  }
  Check(area > 0); // it faces the hand, so it is an inner side from the elbow
  const auto corners = PortOffhandRepair::PlugCorners(arm, ring);
  Check(corners.size() == 6);
  for (const auto& c : corners)
    Check(c.size() == 2 && c[0].surface != c[1].surface && c[0].key == c[1].key);
  Tube(arm, {.12, .21, .27}, .01, .06); // a small plate on the arm changes nothing
  Check(PlugRing(arm).size() == 6 && std::abs(PlugRing(arm)[0].p.x) < .05);
  arm.erase(arm.begin() + 13); // an arm that is open there gets no plug
  Check(PlugRing(arm).empty());
  arm.clear();
  Tube(arm, {0., .1, .28, .4}, .04, 0.); // a ring at the wrist is as good
  ring = PlugRing(arm);
  Check(ring.size() == 6 && ring[0].p.y == .28);
  arm.clear();
  Tube(arm, {0., .1, .5}, .04, 0.); // but not one where the arm dissolves
  Check(PlugRing(arm).empty());
}
int main(int argc, char** argv) {
  CheckPlug();
  auto in = Fixture();
  PortOffhandRepair::Result out;
  Check(PortOffhandRepair::PatchElbowBoundaries(in, out));
  Check(out.loops == 1 &&
        out.triangles == 2); // cap elbow end; deliberately leave wrist end at Y=.3 open
  size_t p = 96, q = 96;
  for (int i = 0; i < 7; i++) {
    size_t n = Get(in, 44 + i * 4);
    Check(n == Get(out.model.data, 44 + i * 4));
    if (i < 6)
      Check(Bytes(in.begin() + p, in.begin() + p + n) ==
            Bytes(out.model.data.begin() + q, out.model.data.begin() + q + n));
    p += n;
    q += n;
  }
  Check(Get(out.model.data, q + 16) > Get(in, p + 16));
  Check(!PortOffhandRepair::Build(0xbf05b77e, in,
                                  out)); // a replacement mesh with a retail ID is untouched
  Check(!PortOffhandRepair::Build(0x12345678, in, out));
  for (size_t n : {size_t(0), size_t(43), size_t(96), in.size() - 1})
    Check(!PortOffhandRepair::PatchElbowBoundaries(Bytes(in.begin(), in.begin() + n), out));
  const auto sleeve = Fixture(true);
  Check(PortOffhandRepair::PatchElbowBoundaries(sleeve, out, true));
  Check(out.wristBridges == 1 && out.triangles == 10);
  Check(out.plugTriangles == 0); // no ring of its own between the elbow and the wrist
  size_t surface = 96;
  for (int i = 0; i < 7; ++i)
    surface += Get(out.model.data, 44 + 4 * i);
  size_t at = surface + 64, end = at + Get(out.model.data, surface + 16), bridging = 0;
  while (at < end && out.model.data[at]) {
    Check(out.model.data[at] == 0x90);
    size_t n = (out.model.data[at + 1] << 8) | out.model.data[at + 2];
    at += 3;
    Check(n == 3);
    bool fore = false, hand = false;
    for (size_t i = 0; i < n; ++i) {
      size_t index = (out.model.data[at] << 8) | out.model.data[at + 1];
      at += 6;
      fore |= index < 8;
      hand |= index >= 8;
    }
    bridging += fore && hand;
  }
  Check(bridging == 8); // every connector face joins existing vertices from both skin sections
  if (argc > 1) {
    const uint32_t ids[] = {0xbf05b77e, 0xcbfa3ff6, 0x00a6ec53, 0xd6ff0f4e,
                            0x1da3dceb, 0x506b7de0, 0x9b37ae45, 0xa13dcf35};
    for (auto id : ids) {
      char name[32];
      std::snprintf(name, sizeof(name), "%08X.CMDL", id);
      auto path = std::filesystem::path(argv[1]) / name;
      std::ifstream input(path, std::ios::binary);
      Bytes original{std::istreambuf_iterator< char >(input), {}};
      Check(PortOffhandRepair::Build(id, original, out));
      Check(out.triangles == (id == 0xbf05b77e                                             ? 41
                              : (id == 0xcbfa3ff6 || id == 0x00a6ec53 || id == 0xd6ff0f4e) ? 43
                                                                                           : 11));
      Check(out.removedTriangles == (id == 0xbf05b77e ? 17 : 0));
      Check(out.plugTriangles == (id == 0xbf05b77e ? 15 : out.wristBridges ? 18 : 10));
      std::printf(
          "%08X: %zu loops, %zu new triangles, %zu wrist bridges, %zu removed cap triangles\n", id,
          out.loops, out.triangles, out.wristBridges, out.removedTriangles);
      Check(
          out.wristBridges ==
          ((id == 0xbf05b77e || id == 0xcbfa3ff6 || id == 0x00a6ec53 || id == 0xd6ff0f4e) ? 1 : 0));
      size_t a = 96, b = 96;
      for (int i = 0; i < 6;
           i++) { // original material, vertex, normal, colour and UV arrays remain byte-identical
        size_t n = Get(original, 44 + 4 * i);
        Check(n == Get(out.model.data, 44 + 4 * i));
        Check(Bytes(original.begin() + a, original.begin() + a + n) ==
              Bytes(out.model.data.begin() + b, out.model.data.begin() + b + n));
        a += n;
        b += n;
      }
      std::ofstream output(path.string() + ".patched", std::ios::binary);
      output.write(reinterpret_cast< const char* >(out.model.data.data()), out.model.data.size());
      original.back() ^= 1;
      Check(!PortOffhandRepair::Build(id, original, out));
    }
  }
}
