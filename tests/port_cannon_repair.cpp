// SPDX-License-Identifier: GPL-3.0-or-later
#include "port_cannon_repair.h"
#include "port_cannon_arm_close.h"
#include "port_cannon_hologram.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

void Check(bool value, const char* what) {
  if (!value) {
    std::fprintf(stderr, "cannon mirror: %s\n", what);
    std::abort();
  }
}
std::vector< uint8_t > Read(const std::filesystem::path& path) {
  std::ifstream f(path, std::ios::binary);
  return {(std::istreambuf_iterator< char >(f)), {}};
}
// The open edges of a mesh: those that only one face has, by position.
struct OpenEdge {
  std::array< float, 3 > a, b;
};
using Mesh = std::vector< std::array< std::array< float, 3 >, 3 > >;
std::vector< OpenEdge > OpenEdges(const Mesh& mesh) {
  using Key = std::array< long long, 3 >;
  const auto key = [](const std::array< float, 3 >& p) {
    return Key{std::llround(p[0] * 10000), std::llround(p[1] * 10000), std::llround(p[2] * 10000)};
  };
  std::map< std::pair< Key, Key >, OpenEdge > edges;
  for (const auto& face : mesh) {
    const Key k[3] = {key(face[0]), key(face[1]), key(face[2])};
    if (k[0] == k[1] || k[1] == k[2] || k[2] == k[0])
      continue;
    for (int i = 0; i < 3; ++i)
      edges.insert({{k[i], k[(i + 1) % 3]}, {face[i], face[(i + 1) % 3]}});
  }
  std::vector< OpenEdge > open;
  for (const auto& item : edges)
    if (edges.count({item.first.second, item.first.first}) == 0)
      open.push_back(item.second);
  return open;
}
struct TestPoint {
  float x, y, z;
};
struct TestCorner {
  TestPoint p, n;
  std::array< std::array< float, 2 >, 3 > uv{};
};
struct TestFace {
  std::array< TestCorner, 3 > v;
  int material;
};
Mesh Positions(const std::vector< TestFace >& faces) {
  Mesh mesh;
  for (const auto& f : faces) {
    mesh.push_back({});
    for (int i = 0; i < 3; ++i)
      mesh.back()[i] = {f.v[i].p.x, f.v[i].p.y, f.v[i].p.z};
  }
  return mesh;
}
// A made-up arm: a tube around Y, open at both ends, with a slit of the given half width along its
// underside. A cut at column `cut` runs from the elbow end toward the front, on both sides.
std::vector< TestFace > SlitTube(float slit, int around = 24, int cut = -1) {
  constexpr int kAlong = 6;
  const int kAround = around;
  constexpr float kRadius = 0.05f, kPi = 3.14159265f;
  std::vector< TestFace > faces;
  const float gap = std::asin(slit / kRadius);
  const auto corner = [&](int around, int along) {
    // From the slit's -X edge, over the top, to its +X edge. Mirrored exactly.
    const bool left = around <= kAround / 2;
    const int step = left ? around : kAround - around;
    const float angle = gap + (kPi - gap) * float(step) / float(kAround / 2);
    TestCorner c;
    c.n = {(left ? -1.f : 1.f) * std::sin(angle), 0, -std::cos(angle)};
    if (step == kAround / 2)
      c.n.x = 0;
    c.p = {c.n.x * kRadius, 0.04f - 0.04f * float(along), c.n.z * kRadius};
    c.uv[0] = {float(step) / 12.f, float(along)};
    return c;
  };
  for (int i = 0; i < kAround; ++i)
    for (int j = 0; j < kAlong; ++j) {
      const auto a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1),
                 d = corner(i, j + 1);
      if (j >= 2 && (i == cut || i == kAround - 1 - cut))
        continue;
      faces.push_back({{a, c, b}, 7});
      faces.push_back({{a, d, c}, 7});
    }
  return faces;
}
void CheckNotches() {
  auto faces = SlitTube(0.012f, 48, 10);
  const auto closed = PortCannonArm::Close(faces);
  Check(closed.strips == 1 && closed.notches == 2 && closed.caps == 1, "both cuts closed");
  for (const auto& e : OpenEdges(Positions(faces)))
    Check(std::abs(e.a[1] + 0.2f) < 1.e-5f && std::abs(e.b[1] + 0.2f) < 1.e-5f,
          "only the elbow end stays open beside a cut");
}
void CheckClosedArm(float slit) {
  auto faces = SlitTube(slit);
  const size_t before = faces.size();
  const auto original = faces;
  const auto closed = PortCannonArm::Close(faces);
  Check(closed.strips == 1 && closed.caps == 1 && closed.fills == 0 && closed.notches == 0, "slit and front closed once");
  Check(faces.size() > before, "faces added");
  for (size_t i = 0; i < before; ++i)
    for (int j = 0; j < 3; ++j)
      Check(faces[i].v[j].p.x == original[i].v[j].p.x && faces[i].v[j].p.y == original[i].v[j].p.y &&
                faces[i].v[j].p.z == original[i].v[j].p.z,
            "the arm's own faces unchanged");
  for (const auto& e : OpenEdges(Positions(faces)))
    Check(std::abs(e.a[1] + 0.2f) < 1.e-5f && std::abs(e.b[1] + 0.2f) < 1.e-5f,
          "only the elbow end stays open");
  size_t cup = 0, collar = 0, frontLayer = 0;
  for (size_t i = before; i < faces.size(); ++i) {
    const auto& v = faces[i].v;
    Check(faces[i].material == 7, "new faces keep the arm's material");
    const TestPoint a{v[1].p.x - v[0].p.x, v[1].p.y - v[0].p.y, v[1].p.z - v[0].p.z},
        b{v[2].p.x - v[0].p.x, v[2].p.y - v[0].p.y, v[2].p.z - v[0].p.z},
        n{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    const TestPoint middle{(v[0].p.x + v[1].p.x + v[2].p.x) / 3, (v[0].p.y + v[1].p.y + v[2].p.y) / 3,
                           (v[0].p.z + v[1].p.z + v[2].p.z) / 3};
    // The strip faces down and out, like the tube around it; each layer of the cap turns its back to
    // the side it is seen from.
    const bool sideways = std::abs(n.y) < 0.2f * std::hypot(n.x, n.z);
    if (sideways && n.x * middle.x + n.z * middle.z < 0) {
      ++cup;
      Check(middle.y > 0.0279f && middle.y < 0.0401f && std::hypot(middle.x, middle.z) < 0.052f,
            "the cup's wall lies along the arm's, its back to the elbow side");
    } else if (sideways) {
      Check(n.z * original[0].v[0].n.z > 0, "strip faces outward, wound like the tube");
      Check(std::abs(middle.x) <= slit + 1.e-5f && middle.z < -0.04f, "strip stays in the slit");
    } else {
      Check(middle.y > 0.0279f && middle.y < 0.0541f, "cap stays at the front");
      const float radius = std::hypot(middle.x, middle.z);
      if (n.y < 0) {
        ++frontLayer;
        Check(middle.y > 0.0539f, "the layer seen through the cannon is the one nearest it");
      } else if (middle.y > 0.0401f) {
        ++collar;
        Check(radius > 0.049f && radius < 0.0625f, "the collar lies round the rim, inside the cannon");
      } else {
        ++cup;
        Check(radius < 0.052f && middle.y < 0.0281f, "the cup's floor lies a centimetre from the rim");
      }
    }
  }
  Check(frontLayer > 20 && cup == 3 * frontLayer && collar == 2 * frontLayer,
        "cup, collar and front layer all the way round");
}
// The suits' arms narrow behind the rim. The cup inside must too, or it shows on the arm.
void CheckNarrowArm() {
  auto faces = SlitTube(0.0008f);
  const auto width = [](float y) { return 1.f - 2.f * (0.04f - y); };
  for (auto& face : faces)
    for (auto& c : face.v)
      c.p.x *= width(c.p.y), c.p.z *= width(c.p.y);
  const size_t before = faces.size();
  Check(PortCannonArm::Close(faces).caps == 1, "the narrow arm's front closed");
  size_t floor = 0;
  for (size_t i = before; i < faces.size(); ++i)
    for (const auto& c : faces[i].v) {
      const float radius = std::hypot(c.p.x, c.p.z);
      if (c.p.y < 0.0279f || c.p.y > 0.0281f || radius < 0.02f)
        continue; // not on the edge of the cup's floor
      ++floor;
      Check(radius < 0.05f * width(c.p.y), "the cup stays inside the arm's skin");
      Check(radius > 0.05f * width(c.p.y) - 0.002f, "the cup's floor closes the arm");
    }
  Check(floor > 60, "the cup's floor all the way round");
}
// A made-up hologram: vertices 0-3 on the elbow bone, 4-7 on a cannon bone; a strip of each, a fan of
// the cannon's and a list with one triangle of each, in this game's layout.
constexpr PortCannonHologram::Layout kHologramLayout{7, 0x4b, 0};
struct MadeHologram {
  std::vector< uint8_t > model, skin;
  size_t list = 0, size = 0;
};
MadeHologram MakeHologram(bool mixed = false) {
  MadeHologram made;
  const auto put = [](std::vector< uint8_t >& d, uint32_t v) {
    for (int i = 24; i >= 0; i -= 8)
      d.push_back(uint8_t(v >> i));
  };
  for (uint32_t v : {2u, 1u, kHologramLayout.elbow, 0x3f800000u, 4u, 1u, 30u, 0x3f800000u, 4u})
    put(made.skin, v);
  std::vector< uint8_t > commands;
  const auto draw = [&](uint8_t shape, std::initializer_list< int > vertices) {
    commands.push_back(shape);
    commands.push_back(0);
    commands.push_back(uint8_t(vertices.size()));
    for (int v : vertices) {
      commands.insert(commands.end(), kHologramLayout.matrixBytes, uint8_t(3));
      for (int i = 0; i < 3; ++i) {
        commands.push_back(0);
        commands.push_back(uint8_t(v));
      }
    }
  };
  draw(0x98, {0, 1, 2, 3});
  draw(0x98, {4, 5, 6, 7});
  draw(0xa0, {7, 6, mixed ? 3 : 5, 4});
  draw(0x90, {4, 5, 6, 0, 1, 2, 5, 6, 7});
  commands.resize((commands.size() + 31) & ~size_t(31), 0);
  // One material set, positions, normals, colours, uvs, short uvs, the surface table, one surface.
  constexpr uint32_t kParts = 8;
  const size_t header = (kHologramLayout.surfaceHeader) & ~size_t(31);
  put(made.model, 0xdeadbabe), put(made.model, 2), put(made.model, 5);
  for (int i = 0; i < 6; ++i)
    put(made.model, 0);
  put(made.model, kParts), put(made.model, 1);
  for (uint32_t i = 0; i < kParts; ++i)
    put(made.model, i + 1 < kParts ? 32 : uint32_t(header + commands.size()));
  made.model.resize((made.model.size() + 31) & ~size_t(31), 0);
  made.model.resize(made.model.size() + 32 * (kParts - 1), 0);
  const size_t surface = made.model.size();
  for (uint32_t v : {0u, 0u, 0u, 0u, 0x80000000u | uint32_t(commands.size()), 0u, 0u, 0u})
    put(made.model, v);
  made.model.resize(surface + header, 0);
  made.list = made.model.size(), made.size = commands.size();
  made.model.insert(made.model.end(), commands.begin(), commands.end());
  return made;
}
void CheckHologram() {
  auto made = MakeHologram();
  const auto before = made.model;
  PortCannonHologram::Trimmed trimmed;
  Check(PortCannonHologram::Trim(made.model, made.skin, kHologramLayout, trimmed), "hologram trimmed");
  Check(trimmed.dropped == 3 && trimmed.kept == 6, "the elbow's triangles go, the cannon's stay");
  Check(made.model.size() == before.size() &&
            std::equal(before.begin(), before.begin() + made.list, made.model.begin()),
        "nothing but the draw commands changes");
  const size_t corner = kHologramLayout.matrixBytes + 6, strip = 3 + 4 * corner;
  const auto* old = before.data() + made.list;
  const auto* now = made.model.data() + made.list;
  Check(std::equal(old + strip, old + 3 * strip, now), "strip and fan kept whole");
  Check(now[2 * strip] == 0x90 && now[2 * strip + 2] == 6, "the list keeps two triangles of three");
  Check(std::equal(old + 3 * strip + 3 + 6 * corner, old + 3 * strip + 3 + 9 * corner,
                   now + 2 * strip + 3 + 3 * corner), "in their order");
  for (size_t i = 2 * strip + 3 + 6 * corner; i < made.size; ++i)
    Check(now[i] == 0, "the rest is padding");
  auto mixed = MakeHologram(true);
  Check(!PortCannonHologram::Trim(mixed.model, mixed.skin, kHologramLayout, trimmed),
        "a model that joins the two is refused");
  auto cut = MakeHologram();
  cut.model.resize(cut.model.size() - 8);
  Check(!PortCannonHologram::Trim(cut.model, cut.skin, kHologramLayout, trimmed), "a short model is refused");
}
// The triangles of a rebuilt arm: float positions, triangle lists only.
Mesh ArmMesh(const std::vector< uint8_t >& d) {
  const auto word = [&](size_t at) {
    return uint32_t(d.at(at)) << 24 | uint32_t(d.at(at + 1)) << 16 | uint32_t(d.at(at + 2)) << 8 |
           d.at(at + 3);
  };
  const auto half = [&](size_t at) { return size_t(d.at(at)) << 8 | d.at(at + 1); };
  const size_t parts = word(36), sets = word(40);
  std::vector< size_t > at{(44 + parts * 4 + 31) & ~size_t(31)};
  for (size_t i = 0; i < parts; ++i)
    at.push_back(at.back() + word(44 + i * 4));
  const size_t table = sets + 4 + ((word(8) & 4) != 0);
  Mesh mesh;
  for (size_t s = table + 1; s < parts; ++s) {
    size_t p = at[s] + ((0x4b + word(at[s] + 28)) & ~size_t(31));
    const size_t end = p + (word(at[s] + 16) & 0x7fffffff);
    const size_t materials = at[0] + 4 + word(at[0]) * 4;
    const size_t material = word(at[s] + 12);
    const size_t entry = materials + 4 + word(materials) * 4 +
                         (material == 0 ? 0 : word(materials + 4 + (material - 1) * 4));
    const size_t stride = word(entry + 8 + word(entry + 4) * 4) == 0xf0f ? 8 : 10;
    for (; p < end && d[p] != 0; p += 3 + 3 * stride) {
      Check(d[p] == 0x90 && half(p + 1) == 3, "rebuilt arm holds single triangles");
      mesh.push_back({});
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
          const uint32_t bits = word(at[sets] + half(p + 3 + i * stride) * 12 + j * 4);
          std::memcpy(&mesh.back()[i][j], &bits, 4);
        }
    }
  }
  return mesh;
}
void CheckArm(uint32_t id, const PortCannonRepair::Result& result) {
  // The Power Suit's arm is two shells, a collar and a gauntlet; the others are one.
  const size_t shells = id == 0x07111aa7 ? 2 : 1;
  Check(result.closedSlits == shells && result.closedFronts == shells, "arm closed below and in front");
  const Mesh mesh = ArmMesh(result.model.data);
  Check(mesh.size() == result.triangles, "every triangle written");
  for (const auto& e : OpenEdges(mesh))
    Check(std::max(e.a[1], e.b[1]) < (shells == 2 ? -0.01f : -0.12f),
          "nothing left open but the ends toward the elbow");
}
int main(int argc, char** argv) {
  CheckClosedArm(0.0008f);
  CheckClosedArm(0.012f);
  CheckClosedArm(0.03f);
  CheckNarrowArm();
  CheckNotches();
  CheckHologram();
  using namespace PortCannonRepair;
  Result result;
  Check(!Build({}, {}, {}, result), "reject missing/replacement resources");
  Check(result.model.data.empty() && result.skin.data.empty(), "failure returns no partial pair");
  Check(IsResource(kModel) && IsResource(kSkin) && !IsResource(kSkeleton),
        "cannon pair intercepted without replacing skeleton");
  Check(IsResource(kHologramModel) && !IsResource(kHologramSkin), "the hologram's skin stays its own");
  Check(!BuildHologram({}, {}, result), "reject missing/replacement hologram");
  Check(IsResource(0x07111aa7) && IsResource(0x201e4b6f), "rigid suit arm resources intercepted");
  Check(!BuildArm(0x07111aa7, {}, result), "reject missing/replacement arm mesh");
  if (argc < 2)
    return 0;
  const std::filesystem::path folder = argv[1];
  {
    const auto model = Read(folder / "E6F4DEFC.CMDL"), skin = Read(folder / "8DDB712A.CSKR");
    Check(BuildHologram(model, skin, result), "trim the retail hologram");
    Check(result.model.data.size() == model.size() && result.skin.data.empty(), "in place, skin untouched");
    // Each triangle is there twice, for the body and for the glowing lines.
    Check(result.triangles == 2 * 1266, "the cannon's own triangles stay");
    std::printf("Hologram: %zu triangles\n", result.triangles);
    std::ofstream(folder / "hologram-cut.CMDL", std::ios::binary)
        .write(reinterpret_cast< const char* >(result.model.data.data()), result.model.data.size());
    auto custom = model;
    custom[12] ^= 1;
    Check(!BuildHologram(custom, skin, result), "custom hologram stays unchanged");
    int reads = 0;
    const auto read = [&](uint32_t id, std::vector< uint8_t >& out) {
      ++reads;
      out = id == kHologramModel ? model : skin;
      return true;
    };
    const auto* hologram = Find(kHologramModel, read);
    Check(hologram && Find(kHologramModel, read) == hologram && reads == 2, "hologram read once");
    Reset();
  }
  const auto handModel = Read(folder / "0EF58656.CMDL"), handSkin = Read(folder / "65DA2980.CSKR"),
             handBones = Read(folder / "AAB7487E.CINF");
  Check(BuildHand(handModel, handSkin, handBones, result), "cut the identified internal right forearm");
  auto readWord = [](const std::vector<uint8_t>& b, size_t at) {
    return uint32_t(b.at(at)) << 24 | uint32_t(b.at(at+1)) << 16 |
           uint32_t(b.at(at+2)) << 8 | b.at(at+3);
  };
  auto readFloat = [&](const std::vector<uint8_t>& b, size_t at) {
    const auto bits = readWord(b, at); float value; std::memcpy(&value, &bits, 4); return value;
  };
  const float cutY = readFloat(handModel, 16) +
      (readFloat(handModel, 28) - readFloat(handModel, 16)) / 3.f;
  Check(std::abs(readFloat(result.model.data, 16) - cutY) < 1.e-6f,
        "right forearm ends at the marked rear-third cut");
  Check(readWord(result.model.data, 28) == readWord(handModel, 28),
        "hand's forward end unchanged");
  std::set<std::array<uint32_t,3>> originalHandPoints;
  size_t sourcePos = (44 + readWord(handModel, 36)*4 + 31) & ~size_t(31);
  sourcePos += readWord(handModel, 44);
  for (size_t i = 0; i < readWord(handModel, 48)/12; ++i)
    originalHandPoints.insert({readWord(handModel, sourcePos+i*12),
        readWord(handModel, sourcePos+i*12+4), readWord(handModel, sourcePos+i*12+8)});
  size_t pos = (44 + readWord(result.model.data, 36)*4 + 31) & ~size_t(31);
  pos += readWord(result.model.data, 44);
  size_t skinPos = 4, vertex = 0;
  for (size_t group = 0; group < readWord(result.skin.data, 0); ++group) {
    const size_t influences = readWord(result.skin.data, skinPos); skinPos += 4;
    Check(influences > 0 && influences <= 4, "valid skin influences at cut");
    float sum = 0;
    for (size_t i = 0; i < influences; ++i) {
      sum += readFloat(result.skin.data, skinPos + 4); skinPos += 8;
    }
    Check(std::abs(sum - 1.f) < 1.e-5f, "cut skin weights remain normalized");
    const size_t count = readWord(result.skin.data, skinPos); skinPos += 4;
    for (size_t i = 0; i < count; ++i, ++vertex) {
      const size_t at = pos + vertex*12;
      const float y = readFloat(result.model.data, at + 4);
      Check(y >= cutY - 1.e-6f, "no internal rear forearm vertices remain");
      if (y > cutY + 1.e-6f)
        Check(originalHandPoints.count({readWord(result.model.data, at),
            readWord(result.model.data, at+4), readWord(result.model.data, at+8)}) != 0,
            "retained hand and forearm vertices are not moved or mirrored");
    }
  }
  std::ofstream(folder / "right-hand-cut.CMDL", std::ios::binary)
      .write(reinterpret_cast<const char*>(result.model.data.data()), result.model.data.size());
  std::ofstream(folder / "right-hand-cut.CSKR", std::ios::binary)
      .write(reinterpret_cast<const char*>(result.skin.data.data()), result.skin.data.size());
  std::printf("Internal right forearm: %zu triangles; cut Y %.6f; original hand retained\n",
              result.triangles, cutY);
  const auto m = Read(folder / "19AE626C.CMDL"), s = Read(folder / "7281CDBA.CSKR"),
             b = Read(folder / "46ED31E0.CINF");
  Check(Build(m, s, b, result), "rebuild canonical local retail assets");
  Check(result.triangles > 2000 && result.triangles < 2400, "full half replacement triangle count");
  Check(result.seamVertices > 10, "shared centreline vertices");
  // The original has one bone per vertex. Rebuilding must not average opposite
  // hinge bones into a synthetic blend that welds opening panels together.
  auto word = [&](size_t at) {
    const auto& d = result.skin.data;
    return uint32_t(d.at(at)) << 24 | uint32_t(d.at(at + 1)) << 16 | uint32_t(d.at(at + 2)) << 8 |
           d.at(at + 3);
  };
  size_t skinAt = 4;
  auto modelWord = [&](size_t at) {
    const auto& d = result.model.data;
    return uint32_t(d.at(at)) << 24 | uint32_t(d.at(at + 1)) << 16 | uint32_t(d.at(at + 2)) << 8 |
           d.at(at + 3);
  };
  size_t positionsAt = (44 + modelWord(36) * 4 + 31) & ~size_t(31);
  for (size_t i = 0; i < modelWord(40); ++i)
    positionsAt += modelWord(44 + i * 4);
  size_t firstVertex = 0;
  using WingPositions = std::map< uint32_t, std::set< std::array< uint32_t, 3 > > >;
  WingPositions rebuiltWings;
  bool leftNozzleCrosses = false, rightNozzleCrosses = false;
  for (size_t i = 0; i < word(0); ++i) {
    Check(word(skinAt) == 1, "independent hinge bone influences, no left/right averaging");
    Check(word(skinAt + 8) == 0x3f800000, "original full bone weight preserved");
    const auto bone = word(skinAt + 4), count = word(skinAt + 12);
    for (size_t j = 0; j < count; ++j) {
      const auto bits = modelWord(positionsAt + (firstVertex + j) * 12);
      float x;
      std::memcpy(&x, &bits, 4);
      if (bone >= 19 && bone <= 22)
        rebuiltWings[bone].insert({bits, modelWord(positionsAt + (firstVertex + j) * 12 + 4),
                                   modelWord(positionsAt + (firstVertex + j) * 12 + 8)});
      leftNozzleCrosses |= bone == 20 && x > .0015f;
      rightNozzleCrosses |= bone == 19 && x < -.0015f;
    }
    firstVertex += count;
    skinAt += 16;
  }
  Check(leftNozzleCrosses && rightNozzleCrosses,
        "opening nozzle components retain authored corners crossing the body mirror plane");
  auto sourceWord = [](const std::vector< uint8_t >& bytes, size_t at) {
    return uint32_t(bytes.at(at)) << 24 | uint32_t(bytes.at(at + 1)) << 16 |
           uint32_t(bytes.at(at + 2)) << 8 | bytes.at(at + 3);
  };
  size_t sourcePositions = (44 + sourceWord(m, 36) * 4 + 31) & ~size_t(31);
  for (size_t i = 0; i < sourceWord(m, 40); ++i)
    sourcePositions += sourceWord(m, 44 + i * 4);
  size_t sourceSkin = 4, sourceVertex = 0;
  WingPositions originalWings;
  for (size_t i = 0; i < sourceWord(s, 0); ++i) {
    Check(sourceWord(s, sourceSkin) == 1, "original wing fixture has one bone per vertex");
    const auto bone = sourceWord(s, sourceSkin + 4), count = sourceWord(s, sourceSkin + 12);
    if (bone >= 19 && bone <= 22)
      for (size_t j = 0; j < count; ++j) {
        const size_t at = sourcePositions + (sourceVertex + j) * 12;
        originalWings[bone].insert(
            {sourceWord(m, at), sourceWord(m, at + 4), sourceWord(m, at + 8)});
      }
    sourceVertex += count;
    sourceSkin += 16;
  }
  Check(originalWings == rebuiltWings,
        "all four original wing shapes preserved, including asymmetric corners");
  std::printf("Mirrored cannon: %zu triangles, %zu seam vertices\n", result.triangles,
              result.seamVertices);
  std::ofstream(folder / "mirrored.CMDL", std::ios::binary)
      .write(reinterpret_cast< const char* >(result.model.data.data()), result.model.data.size());
  std::ofstream(folder / "mirrored.CSKR", std::ios::binary)
      .write(reinterpret_cast< const char* >(result.skin.data.data()), result.skin.data.size());
  auto changed = s;
  changed[8] ^= 1;
  Check(!Build(m, changed, b, result), "reject custom skin, not just custom geometry");
  Check(result.model.data.empty(), "no mismatched mesh after skin rejection");
  Reset();
  int reads = 0;
  auto reader = [&](uint32_t id, std::vector< uint8_t >& out) {
    ++reads;
    out = id == kModel ? m : id == kSkin ? s : b;
    return true;
  };
  const auto* mesh = Find(kModel, reader);
  const auto* skin = Find(kSkin, reader);
  Check(mesh && skin && reads == 3, "mesh-first loads a coherent cached pair");
  Reset();
  reads = 0;
  skin = Find(kSkin, reader);
  mesh = Find(kModel, reader);
  Check(mesh && skin && reads == 3, "skin-first loads the same coherent pair");
  Reset();
  for (const auto id : {0x07111aa7u, 0x81856809u, 0x4ad9bbacu, 0x57dc8b14u, 0x9c8058b1u,
                        0xd148f9bau, 0x1a142a1fu, 0x201e4b6fu}) {
    char name[32];
    std::snprintf(name, sizeof(name), "%08X.CMDL", id);
    const auto input = Read(folder / name);
    Check(BuildArm(id, input, result), "rebuild canonical suit arm");
    Check(result.skin.data.empty(), "rigid arms need no replacement bones or skin");
    Check(result.triangles > 200 && result.triangles < 800 && result.seamVertices > 0,
          "full arm half replacement");
    CheckArm(id, result);
    std::printf("Arm %08X: %zu triangles, %zu seam vertices\n", id, result.triangles,
                result.seamVertices);
    std::snprintf(name, sizeof(name), "%08X-mirrored.CMDL", id);
    std::ofstream(folder / name, std::ios::binary)
        .write(reinterpret_cast< const char* >(result.model.data.data()), result.model.data.size());
    auto custom = input;
    custom[12] ^= 1;
    Check(!BuildArm(id, custom, result), "custom/replacement arm stays unchanged");
    int armReads = 0;
    const auto* arm = Find(id, [&](uint32_t requested, std::vector< uint8_t >& out) {
      Check(requested == id, "arm does not request cannon or skeleton assets");
      ++armReads;
      out = input;
      return true;
    });
    Check(arm && armReads == 1, "independent arm cache");
    Check(Find(id,
               [&](uint32_t, std::vector< uint8_t >&) {
                 std::abort();
                 return false;
               }) == arm,
          "stable cached arm");
  }
  Reset();
}
