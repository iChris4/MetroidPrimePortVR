// The Prime 3 suits conversion (port_prime3_suits.h) over hand-built data: the PAK table, stored
// blocks, a skinned triangle through materials, skin slots, joints and out as Prime's files.

#include "port_prime3_suits.h"
#include "port_test.h"

#include <cstring>

using namespace PortPrime3Suits;

namespace {

using Bytes = std::vector<uint8_t>;

void Put16(Bytes& out, uint32_t value) {
  out.push_back(uint8_t(value >> 8));
  out.push_back(uint8_t(value));
}
void Put32(Bytes& out, uint32_t value) {
  Put16(out, value >> 16);
  Put16(out, value);
}
void Put64(Bytes& out, uint64_t value) {
  Put32(out, uint32_t(value >> 32));
  Put32(out, uint32_t(value));
}
void PutF(Bytes& out, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  Put32(out, bits);
}
void PutS(Bytes& out, const char* text) { out.insert(out.end(), text, text + std::strlen(text)); }
void Pad(Bytes& out, size_t to) { out.resize((out.size() + to - 1) / to * to, 0); }
uint32_t Get32(const Bytes& data, size_t at) {
  return uint32_t(data[at]) << 24 | uint32_t(data[at + 1]) << 16 | uint32_t(data[at + 2]) << 8 | data[at + 3];
}
float GetF(const Bytes& data, size_t at) {
  const uint32_t bits = Get32(data, at);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}

void Pass(Bytes& out, const char* type, uint64_t texture) {
  PutS(out, "PASS");
  Put32(out, 24);
  PutS(out, type);
  Put32(out, 0);
  Put64(out, texture);
  Put64(out, 0);
}

// One triangle, its corners on the matrix slots 0, 0 and 2.
Bytes TriangleModel() {
  Bytes passes;
  Pass(passes, "CLR ", 0x1111111122222222);
  Pass(passes, "INCA", 0x3333333344444444);
  PutS(passes, "INT OPAC");
  Put32(passes, 255);
  PutS(passes, "END ");
  std::vector<Bytes> sections(7);
  Put32(sections[0], 1);
  Put32(sections[0], uint32_t(28 + passes.size()));
  for (const uint32_t word : {0x81u, 0u, 0u, 0x8100030Fu, 1u, 0u, 0u}) Put32(sections[0], word);
  sections[0].insert(sections[0].end(), passes.begin(), passes.end());
  for (const float v : {0.f, 0.f, 1.f, 1.f, 0.f, 1.f, 0.f, 0.f, 2.f}) PutF(sections[1], v);
  for (const float v : {0.f, 1.f, 0.f}) PutF(sections[2], v);
  Put32(sections[3], 0);
  for (const float v : {0.f, 0.f, 1.f, 1.f}) PutF(sections[4], v);
  Put32(sections[5], 1);
  Bytes& surface = sections[6];
  for (int i = 0; i < 3; ++i) PutF(surface, 0.f);
  Put32(surface, 0);
  Put32(surface, 0x80000040);
  while (surface.size() < 44) surface.push_back(0);
  Put16(surface, 1); // the skin's second run of slots
  Pad(surface, 64);
  surface.push_back(0x90);
  Put16(surface, 3);
  for (const uint32_t corner : {0u, 1u, 2u}) {
    const uint8_t slot = corner == 2 ? 6 : 0;
    surface.push_back(slot);
    surface.push_back(slot);
    Put16(surface, corner);
    Put16(surface, 0);
    Put16(surface, corner == 0 ? 0 : 1);
  }
  Bytes out;
  Put32(out, 0xDEADBABE);
  Put32(out, 5);
  Put32(out, 1);
  for (int i = 0; i < 6; ++i) PutF(out, 0.f);
  Put32(out, 7);
  Put32(out, 1);
  for (Bytes& section : sections) {
    Pad(section, 32);
    Put32(out, uint32_t(section.size()));
  }
  // The list's length covers its padding.
  Pad(out, 32);
  for (Bytes& section : sections) {
    if (&section == &sections.back()) section.resize(128, 0);
    out.insert(out.end(), section.begin(), section.end());
  }
  // The last section grew to a round 128.
  const uint32_t last = 128;
  for (int i = 0; i < 4; ++i) out[44 + 6 * 4 + i] = uint8_t(last >> (24 - 8 * i));
  return out;
}

// Two groups: all on joint 5; half on 5, half on its child 6. The second run names them in reverse.
Bytes TriangleSkin() {
  Bytes out;
  PutS(out, "SKIN");
  Put32(out, 2);
  Put32(out, 2);
  Put32(out, 1);
  Put32(out, 5);
  PutF(out, 1.f);
  Put32(out, 1);
  Put32(out, 2);
  Put32(out, 5);
  PutF(out, 0.5f);
  Put32(out, 6);
  PutF(out, 0.5f);
  Put32(out, 2);
  Put32(out, 20);
  for (int i = 0; i < 10; ++i) Put16(out, 0xFFFF);
  Put16(out, 1);
  Put16(out, 0xFFFF);
  Put16(out, 0);
  for (int i = 0; i < 7; ++i) Put16(out, 0xFFFF);
  return out;
}

void TestPak() {
  Bytes pak;
  Put32(pak, 2);
  Put32(pak, 0x40);
  Pad(pak, 0x40);
  Put32(pak, 3);
  PutS(pak, "STRG");
  Put32(pak, 64);
  PutS(pak, "RSHD");
  Put32(pak, 64);
  PutS(pak, "DATA");
  Put32(pak, 64);
  Pad(pak, 64);
  pak.resize(pak.size() + 64, 0);
  Put32(pak, 1);
  Put32(pak, 1);
  PutS(pak, "CMDL");
  Put64(pak, 0x123456789ABCDEF0);
  Put32(pak, 32);
  Put32(pak, 16);
  Pad(pak, 64);
  std::vector<Resource> resources;
  size_t needed = 0;
  REQUIRE(!ParsePak(pak.data(), 0x90, resources, needed) && needed == pak.size());
  REQUIRE(ParsePak(pak.data(), pak.size(), resources, needed));
  REQUIRE(resources.size() == 1 && resources[0].type == 0x434D444C && resources[0].id == 0x123456789ABCDEF0);
  REQUIRE(resources[0].compressed && resources[0].size == 32 && resources[0].offset == pak.size() + 16);
  pak[3] = 5;
  resources.clear();
  REQUIRE(!ParsePak(pak.data(), pak.size(), resources, needed) && needed == 0);

  Bytes packed, out;
  std::string error;
  PutS(packed, "CMPD");
  Put32(packed, 2);
  Put32(packed, 3);
  Put32(packed, 3);
  Put32(packed, 6);
  Put32(packed, 4);
  PutS(packed, "abc");
  Put16(packed, 0xFFFC); // four stored bytes
  PutS(packed, "defg");
  REQUIRE(Decompress(packed.data(), packed.size(), out, &error));
  REQUIRE(out == Bytes({'a', 'b', 'c', 'd', 'e', 'f', 'g'}));
  REQUIRE(!Decompress(packed.data(), packed.size() - 5, out, &error));
}

void TestModel() {
  Model model;
  std::string error;
  const Bytes cmdl = TriangleModel();
  REQUIRE(ParseModel(cmdl, TriangleSkin(), model, &error));
  REQUIRE(model.sets.size() == 1 && model.sets[0].size() == 1);
  REQUIRE(model.sets[0][0].color == 0x1111111122222222 && model.sets[0][0].glow == 0x3333333344444444);
  REQUIRE(model.sets[0][0].reflection == 0 && model.sets[0][0].opacity == 255);
  REQUIRE(model.surfaces.size() == 1 && model.surfaces[0].primitives.size() == 1);
  const auto& corners = model.surfaces[0].primitives[0].second;
  REQUIRE(corners.size() == 3 && corners[0].group == 1 && corners[1].group == 1 && corners[2].group == 0);
  Model bad;
  REQUIRE(!ParseModel(cmdl, {}, bad, &error));

  // Twice Prime's size; joint 6 ("Spare") is Prime's nowhere, so its half goes to joint 5, Prime's 9.
  const std::vector<PortEchoesSuits::EchoesJoint> joints = {{5, 0xFFFFFFFF, "Skeleton_Root"}, {6, 5, "Spare"}};
  PortDread::PrimeSkeleton prime;
  prime.joints.resize(1);
  prime.joints[0].id = 9;
  prime.joints[0].name = "skeleton_root";
  prime.joints[0].head[0] = 3.f;
  prime.joints[0].head[2] = 1.f;
  REQUIRE(Reskin(model, joints, {{0.f, 0.f, 2.f}, {5.f, 5.f, 5.f}}, prime, nullptr, &error));
  REQUIRE(model.groups[0].size() == 1 && model.groups[0][0].joint == 9 && model.groups[1].size() == 1);
  REQUIRE(model.groups[1][0].weight == 1.f);
  REQUIRE(model.positions[0] == 3.f && model.positions[2] == 0.5f && model.positions[3] == 3.5f);

  PortEchoesSuits::PrimeCmdl out;
  Bytes cskr;
  REQUIRE(Write(model, [](uint64_t id) { return uint32_t(id); }, out, cskr, &error));
  REQUIRE(out.materialSets.size() == 1 && out.arrays.size() == 4 && out.surfaces.size() == 1);
  const Bytes& set = out.materialSets[0];
  REQUIRE(Get32(set, 0) == 2 && Get32(set, 4) == 0x22222222 && Get32(set, 8) == 0x44444444 && Get32(set, 12) == 1);
  REQUIRE(Get32(set, 20) == 0x31083); // two textures, opaque
  // Two groups, three corners and five of padding, over positions and normals alike.
  REQUIRE(Get32(cskr, 0) == 2 && Get32(cskr, 4) == 1 && Get32(cskr, 8) == 9);
  REQUIRE(Get32(cskr, cskr.size() - 4) == 8 && out.arrays[0].size() == 96 && out.arrays[1].size() == 96);
  REQUIRE(GetF(out.arrays[0], 8) == 1.f); // the corner of the first group comes first
  const Bytes& surface = out.surfaces[0];
  REQUIRE(Get32(surface, 0x10) == 0x80000020 && surface[64] == 0x90 && surface[66] == 3);
  REQUIRE(surface.size() == 96 && surface[68] == 1 && surface[70] == 1); // its first corner is vertex 1
}

void TestCutout() {
  // 8x8, one colour (white), and a cutout white on its left blocks and black on its right ones.
  const auto texture = [](uint32_t left, uint32_t right) {
    Bytes out;
    Put32(out, 10);
    Put16(out, 8);
    Put16(out, 8);
    Put32(out, 1);
    for (const uint32_t end : {left, right, left, right}) {
      Put16(out, end);
      Put16(out, end);
      Put32(out, 0);
    }
    return out;
  };
  Bytes out;
  REQUIRE(Cutout(texture(0xFFFF, 0xFFFF), texture(0xFFFF, 0), out));
  REQUIRE(Get32(out, 0) == 8 && Get32(out, 4) == 0x00080008 && Get32(out, 8) == 1 && out.size() == 12 + 128);
  REQUIRE(Get32(out, 12) == 0x0FFF0FFF && Get32(out, 12 + 32) == 0xFFFFFFFF); // clear, then solid
  Bytes other = texture(0, 0);
  other[3] = 1;
  REQUIRE(!Cutout(other, texture(0, 0), out));
}

// An eye stays in its face, wherever Prime's own is.
void TestEyes() {
  const std::vector<PortEchoesSuits::EchoesJoint> joints = {{1, 0xFFFFFFFF, "Head_1"}, {2, 1, "L_eye"}};
  Model model;
  model.positions = {0.f, 1.f, 2.f};
  model.normals = {1.f, 0.f, 0.f};
  model.groups = {{{2, 1.f}}};
  model.surfaces.resize(1);
  model.surfaces[0].primitives.push_back({uint8_t(0x90), {{0, 0, 0, 0}}});
  PortDread::PrimeSkeleton prime;
  prime.joints.resize(2);
  prime.joints[0].id = 7;
  prime.joints[0].name = "Head_1";
  prime.joints[1].id = 8;
  prime.joints[1].name = "L_eye";
  prime.joints[1].head[1] = 9.f;
  PortDread::PrimeSkeleton own;
  std::string error;
  REQUIRE(Reskin(model, joints, {{0.f, 0.f, 0.f}, {0.f, 1.f, 2.f}}, prime, &own, &error));
  REQUIRE(model.positions[1] == 1.f && model.positions[2] == 2.f && model.groups[0][0].joint == 7);
}

// An arm at rest straight down turns to Prime's, which points along x.
void TestLimbs() {
  const std::vector<PortEchoesSuits::EchoesJoint> joints = {{1, 0xFFFFFFFF, "L_shoulder"}, {2, 1, "L_elbow"}};
  Model model;
  model.positions = {0.f, 0.f, 0.5f};
  model.normals = {1.f, 0.f, 0.f};
  model.groups = {{{1, 1.f}}};
  model.surfaces.resize(1);
  model.surfaces[0].primitives.push_back({uint8_t(0x90), {{0, 0, 0, 0}}});
  PortDread::PrimeSkeleton prime;
  prime.joints.resize(2);
  prime.joints[0].id = 7;
  prime.joints[0].name = "L_shoulder";
  prime.joints[1].id = 8;
  prime.joints[1].name = "L_elbow";
  prime.joints[1].head[0] = -1.f;
  PortDread::PrimeSkeleton own;
  std::string error;
  REQUIRE(Reskin(model, joints, {{0.f, 0.f, 1.f}, {0.f, 0.f, 0.f}}, prime, &own, &error));
  REQUIRE(model.positions[0] == -0.5f && model.positions[2] == 1.f); // half way down is half way out
  REQUIRE(model.normals[0] == 0.f && model.normals[2] == -1.f); // out along x is now down
  REQUIRE(own.joints[0].head[2] == 1.f && own.joints[1].head[0] == -1.f); // the elbow turns with it
}

} // namespace

int main() {
  TestPak();
  TestModel();
  TestCutout();
  TestLimbs();
  TestEyes();
  return 0;
}
