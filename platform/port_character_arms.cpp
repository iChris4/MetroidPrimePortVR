// The first-person arms of the characters. See port_character_arms.h.

#include "port_character_arms.h"

#include "port_bytes.h"
#include "port_character_arms_mod.h"
#include "port_prime3_suits.h"
#include "port_prime3_suits_mod.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <tuple>

namespace PortCharacterArms {
namespace {
using Bytes = std::vector<uint8_t>;
using PortEchoesSuits::PrimeCmdl;
using Weights = std::vector<std::pair<uint32_t, float>>;

constexpr uint32_t kCINF = 0x43494E46, kANCS = 0x414E4353, kCSKR = 0x43534B52;
constexpr uint32_t kArmCinf = 0x516F4445;
constexpr float kMuzzle = 0.583f; // LBEAM on Prime's gun, its elbow at the origin

bool Fail(std::string* error, const std::string& why) {
  if (error != nullptr) {
    *error = why;
  }
  return false;
}
std::string Hex8(uint32_t id) {
  char text[9];
  std::snprintf(text, sizeof(text), "%08X", id);
  return text;
}
uint32_t U16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? uint32_t(b[at]) << 8 | b[at + 1] : 0; }
uint32_t U32(const Bytes& b, size_t at) { return at + 4 <= b.size() ? port::ReadBE32(b.data() + at) : 0; }
float F32(const Bytes& b, size_t at) {
  const uint32_t bits = U32(b, at);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}
void Put16(Bytes& out, uint32_t value) {
  out.push_back(uint8_t(value >> 8));
  out.push_back(uint8_t(value));
}
void Put32(Bytes& out, uint32_t value) {
  Put16(out, value >> 16);
  Put16(out, value & 0xFFFF);
}
void Set32(Bytes& out, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    out[at + size_t(i)] = uint8_t(value >> (24 - 8 * i));
  }
}
uint32_t Bits(float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  return bits;
}
void Pad32(Bytes& out) { out.resize((out.size() + 31) & ~size_t(31), 0); }
std::string Lower(std::string text) {
  for (char& c : text) {
    c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
  }
  return text;
}

// A material set in its parts: the textures, then each material.
struct Set {
  std::vector<uint32_t> textures;
  std::vector<Bytes> materials;
};
bool SplitSet(const Bytes& in, Set& out) {
  const uint32_t textures = U32(in, 0);
  if (textures > 256) {
    return false;
  }
  for (uint32_t i = 0; i < textures; ++i) {
    out.textures.push_back(U32(in, 4 + size_t(i) * 4));
  }
  const size_t at = 4 + size_t(textures) * 4;
  const uint32_t count = U32(in, at);
  const size_t first = at + 4 + size_t(count) * 4;
  uint32_t start = 0;
  for (uint32_t i = 0; i < count && count <= 256; ++i) {
    const uint32_t end = U32(in, at + 4 + size_t(i) * 4);
    if (end < start || first + end > in.size()) {
      return false;
    }
    out.materials.emplace_back(in.begin() + std::ptrdiff_t(first + start), in.begin() + std::ptrdiff_t(first + end));
    start = end;
  }
  return !out.materials.empty();
}
Bytes JoinSet(const Set& set) {
  Bytes out;
  Put32(out, uint32_t(set.textures.size()));
  for (const uint32_t id : set.textures) {
    Put32(out, id);
  }
  Put32(out, uint32_t(set.materials.size()));
  uint32_t end = 0;
  for (const Bytes& material : set.materials) {
    end += uint32_t(material.size());
    Put32(out, end);
  }
  for (const Bytes& material : set.materials) {
    out.insert(out.end(), material.begin(), material.end());
  }
  Pad32(out);
  return out;
}
uint32_t VertexFlags(const Bytes& material) { return U32(material, 8 + size_t(U32(material, 4)) * 4); }

// The triangles of `in` that lie on `keep`'s joints, each vertex with its weights on those alone; the
// vertices in runs of equal weights, as a Prime skin counts them.
bool Cut(const Body& body, const std::set<uint32_t>& keep, PrimeCmdl& out, std::vector<Weights>& weights,
         std::string* error) {
  const PrimeCmdl& in = body.cmdl;
  Set set;
  if (in.materialSets.empty() || in.arrays.size() < 4 || (U32(in.header, 8) & 0x2) != 0 ||
      !SplitSet(in.materialSets[0], set)) {
    return Fail(error, "body layout not understood");
  }
  std::vector<Weights> skin;
  size_t at = 4;
  for (uint32_t g = 0; g < U32(body.cskr, 0); ++g) {
    const uint32_t count = U32(body.cskr, at);
    if (count == 0 || count > 64) {
      return Fail(error, "body skin not understood");
    }
    Weights kept;
    float sum = 0.f;
    for (uint32_t w = 0; w < count; ++w) {
      const uint32_t joint = U32(body.cskr, at + 4 + size_t(w) * 8);
      const float weight = F32(body.cskr, at + 8 + size_t(w) * 8);
      if (keep.count(joint) != 0) {
        kept.emplace_back(joint, weight);
        sum += weight;
      }
    }
    if (sum <= 0.5f) {
      kept.clear();
    }
    for (auto& [joint, weight] : kept) {
      weight /= sum;
    }
    std::sort(kept.begin(), kept.end());
    at += 4 + size_t(count) * 8;
    const uint32_t vertices = U32(body.cskr, at);
    at += 4;
    if (skin.size() + vertices > 0x10000) {
      return Fail(error, "body skin not understood");
    }
    skin.insert(skin.end(), vertices, kept);
  }
  struct Triangle {
    std::array<Bytes, 3> corners; // each as in the list
  };
  std::vector<std::vector<Triangle>> triangles(in.surfaces.size());
  std::vector<size_t> tails(in.surfaces.size());
  std::map<std::tuple<Weights, uint32_t, uint32_t>, uint32_t> vertices;
  for (size_t s = 0; s < in.surfaces.size(); ++s) {
    const Bytes& surface = in.surfaces[s];
    const uint32_t material = U32(surface, 12), length = U32(surface, 16) & 0x7FFFFFFF;
    if (material >= set.materials.size() || length > surface.size()) {
      return Fail(error, "surface not understood");
    }
    size_t size = 0;
    for (int a = 0; a < 11; ++a) {
      const uint32_t kind = VertexFlags(set.materials[material]) >> (2 * a) & 3;
      if (kind != 0 && kind != 3) {
        return Fail(error, "vertex layout not known");
      }
      size += kind != 0 ? 2 : 0;
    }
    if (size < 4) {
      return Fail(error, "vertex layout not known");
    }
    size_t p = surface.size() - length;
    while (p + 3 <= surface.size() && surface[p] != 0) {
      const uint32_t op = surface[p] & 0xF8, count = U16(surface, p + 1);
      p += 3;
      if (p + size_t(count) * size > surface.size()) {
        return Fail(error, "display list cut short");
      }
      const auto corner = [&](uint32_t i) {
        return Bytes(surface.begin() + std::ptrdiff_t(p + size_t(i) * size),
                     surface.begin() + std::ptrdiff_t(p + size_t(i + 1) * size));
      };
      const auto add = [&](uint32_t a, uint32_t b, uint32_t c) {
        Triangle t{{corner(a), corner(b), corner(c)}};
        for (const Bytes& v : t.corners) {
          const uint32_t position = U16(v, 0);
          if (position >= skin.size() || skin[position].empty()) {
            return;
          }
        }
        for (const Bytes& v : t.corners) {
          vertices.emplace(std::make_tuple(skin[U16(v, 0)], U16(v, 0), U16(v, 2)), 0);
        }
        triangles[s].push_back(std::move(t));
      };
      if (op == 0x90) {
        for (uint32_t i = 0; i + 2 < count; i += 3) add(i, i + 1, i + 2);
      } else if (op == 0x98) {
        for (uint32_t i = 0; i + 2 < count; ++i) i % 2 == 0 ? add(i, i + 1, i + 2) : add(i + 1, i, i + 2);
      } else if (op == 0xA0) {
        for (uint32_t i = 1; i + 1 < count; ++i) add(0, i, i + 1);
      } else if (op == 0x80) {
        for (uint32_t i = 0; i + 3 < count; i += 4) {
          add(i, i + 1, i + 2);
          add(i, i + 2, i + 3);
        }
      } else {
        return Fail(error, "primitive not known");
      }
      p += size_t(count) * size;
    }
  }
  if (vertices.empty()) {
    return Fail(error, "no arm in it");
  }
  out = {};
  out.header = in.header;
  Set32(out.header, 8, U32(in.header, 8) & ~0x1u); // the caller skins it
  out.materialSets = {in.materialSets[0]};
  out.arrays = in.arrays;
  out.arrays[0].clear();
  out.arrays[1].clear();
  weights.clear();
  for (auto& [key, index] : vertices) {
    const auto& [held, position, normal] = key;
    index = uint32_t(weights.size());
    weights.push_back(held);
    for (size_t k = 0; k < 3; ++k) {
      Put32(out.arrays[0], U32(in.arrays[0], size_t(position) * 12 + k * 4));
    }
    for (size_t k = 0; k < 3; ++k) {
      Put32(out.arrays[1], U32(in.arrays[1], size_t(normal) * 12 + k * 4));
    }
  }
  for (size_t s = 0; s < in.surfaces.size(); ++s) {
    if (triangles[s].empty()) {
      continue;
    }
    Bytes list;
    for (size_t from = 0; from < triangles[s].size(); from += 20000) {
      const size_t count = std::min<size_t>(triangles[s].size() - from, 20000);
      list.push_back(0x90);
      Put16(list, uint32_t(count * 3));
      for (size_t t = from; t < from + count; ++t) {
        for (const Bytes& v : triangles[s][t].corners) {
          const uint32_t index = vertices[std::make_tuple(skin[U16(v, 0)], U16(v, 0), U16(v, 2))];
          Put16(list, index);
          Put16(list, index);
          list.insert(list.end(), v.begin() + 4, v.end());
        }
      }
    }
    list.push_back(0);
    Pad32(list);
    const Bytes& surface = in.surfaces[s];
    Bytes made(surface.begin(), surface.end() - std::ptrdiff_t(U32(surface, 16) & 0x7FFFFFFF));
    Set32(made, 16, 0x80000000u | uint32_t(list.size()));
    made.insert(made.end(), list.begin(), list.end());
    out.surfaces.push_back(std::move(made));
  }
  return true;
}

// Each vertex and its normal through `place`; the surfaces' centres and the box from the result.
void Move(PrimeCmdl& model, size_t count, const std::function<void(size_t, float*, float*)>& place) {
  float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
  for (size_t i = 0; i < count; ++i) {
    float p[3], n[3];
    for (size_t k = 0; k < 3; ++k) {
      p[k] = F32(model.arrays[0], i * 12 + k * 4);
      n[k] = F32(model.arrays[1], i * 12 + k * 4);
    }
    place(i, p, n);
    for (size_t k = 0; k < 3; ++k) {
      Set32(model.arrays[0], i * 12 + k * 4, Bits(p[k]));
      Set32(model.arrays[1], i * 12 + k * 4, Bits(n[k]));
      low[k] = std::min(low[k], p[k]);
      high[k] = std::max(high[k], p[k]);
    }
  }
  for (size_t k = 0; k < 3; ++k) {
    Set32(model.header, 12 + k * 4, Bits(low[k]));
    Set32(model.header, 24 + k * 4, Bits(high[k]));
    for (Bytes& surface : model.surfaces) {
      Set32(surface, k * 4, Bits((low[k] + high[k]) / 2.f));
    }
  }
}

int FindJoint(const PortDread::PrimeSkeleton& skeleton, const std::string& name) {
  for (size_t i = 0; i < skeleton.joints.size(); ++i) {
    if (Lower(skeleton.joints[i].name) == name) {
      return int(i);
    }
  }
  return -1;
}
// The joint of that name and all below it.
std::set<uint32_t> Below(const PortDread::PrimeSkeleton& skeleton, const std::string& name) {
  std::set<uint32_t> out;
  const int first = FindJoint(skeleton, name);
  if (first < 0) {
    return out;
  }
  out.insert(skeleton.joints[size_t(first)].id);
  for (size_t before = 0; before != out.size();) {
    before = out.size();
    for (const auto& joint : skeleton.joints) {
      if (out.count(joint.parent) != 0) {
        out.insert(joint.id);
      }
    }
  }
  return out;
}

bool WriteLeft(const Io& io, uint32_t bodyId, const Body& body, std::string* error) {
  Bytes bones;
  PortDread::PrimeSkeleton arm;
  if (!io.retail(kCINF, kArmCinf, bones) || !PortDread::ParseCinf(bones.data(), bones.size(), arm, error)) {
    return Fail(error, "Prime's arm skeleton is missing");
  }
  const int elbow = FindJoint(body.own, "l_elbow"), shoulder = FindJoint(body.own, "l_shoulder");
  const int toElbow = FindJoint(arm, "l_elbow"), toShoulder = FindJoint(arm, "l_shoulder");
  PrimeCmdl model;
  std::vector<Weights> weights;
  if (elbow < 0 || shoulder < 0 || toElbow < 0 || toShoulder < 0) {
    return Fail(error, "no left arm");
  }
  if (!Cut(body, Below(body.own, "l_shoulder"), model, weights, error)) {
    return false;
  }
  const float* const from = body.own.joints[size_t(elbow)].head;
  const float* const to = arm.joints[size_t(toElbow)].head;
  // A body's arm lies along -X with its thumb forward; Prime's points along +Y, its thumb up.
  const auto lay = [](float* v) {
    const float in[3] = {v[0], v[1], v[2]};
    v[0] = -in[2];
    v[1] = -in[0];
    v[2] = in[1];
  };
  const auto place = [&](const float* p, float* out) {
    for (int k = 0; k < 3; ++k) {
      out[k] = p[k] - from[k];
    }
    lay(out);
    for (int k = 0; k < 3; ++k) {
      out[k] += to[k];
    }
  };
  // The upper arm turned to Prime's, which comes from behind and above.
  float way[3], aim[3], length = 0.f, aimLength = 0.f;
  place(body.own.joints[size_t(shoulder)].head, way);
  for (int k = 0; k < 3; ++k) {
    way[k] -= to[k];
    aim[k] = arm.joints[size_t(toShoulder)].head[k] - to[k];
    length += way[k] * way[k];
    aimLength += aim[k] * aim[k];
  }
  length = std::sqrt(length);
  aimLength = std::sqrt(aimLength);
  if (length < 1e-4f || aimLength < 1e-4f) {
    return Fail(error, "no left arm");
  }
  for (int k = 0; k < 3; ++k) {
    way[k] /= length;
    aim[k] /= aimLength;
  }
  const float axis[3] = {way[1] * aim[2] - way[2] * aim[1], way[2] * aim[0] - way[0] * aim[2],
                         way[0] * aim[1] - way[1] * aim[0]};
  const float cosine = way[0] * aim[0] + way[1] * aim[1] + way[2] * aim[2];
  const auto turn = [&](float* v) { // the shortest from `way` to `aim`
    const float cross[3] = {axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2],
                            axis[0] * v[1] - axis[1] * v[0]};
    const float dot = (axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2]) / (1.f + cosine);
    for (int k = 0; k < 3; ++k) {
      v[k] = v[k] * cosine + cross[k] + axis[k] * dot;
    }
  };
  if (cosine < -0.9f) {
    return Fail(error, "the left arm points the other way");
  }
  // Prime's arm skeleton with the body's joints; those it has alone keep their way from their parent.
  PortDread::PrimeSkeleton own = arm;
  std::map<uint32_t, uint32_t> joints; // the body's to the arm's
  std::vector<bool> placed(arm.joints.size(), false);
  for (const uint32_t id : Below(body.own, "l_shoulder")) {
    int walk = body.own.IndexOfId(id), found = -1;
    for (size_t depth = 0; walk >= 0 && found < 0 && depth < body.own.joints.size(); ++depth) {
      found = FindJoint(arm, Lower(body.own.joints[size_t(walk)].name));
      walk = body.own.IndexOfId(body.own.joints[size_t(walk)].parent);
    }
    joints[id] = arm.joints[size_t(found >= 0 ? found : toElbow)].id;
    const auto& joint = body.own.joints[size_t(body.own.IndexOfId(id))];
    const int same = FindJoint(arm, Lower(joint.name));
    if (same >= 0) {
      place(joint.head, own.joints[size_t(same)].head);
      placed[size_t(same)] = true;
    }
  }
  for (int k = 0; k < 3; ++k) {
    own.joints[size_t(toShoulder)].head[k] = to[k] + aim[k] * length;
  }
  const std::function<void(size_t, int)> settle = [&](size_t i, int depth) {
    const int parent = placed[i] ? -1 : arm.IndexOfId(arm.joints[i].parent);
    placed[i] = true;
    if (parent < 0 || depth > 64) {
      return;
    }
    settle(size_t(parent), depth + 1);
    for (int k = 0; k < 3; ++k) {
      own.joints[i].head[k] = own.joints[size_t(parent)].head[k] + arm.joints[i].head[k] - arm.joints[size_t(parent)].head[k];
    }
  };
  // The root is where the shoulder is.
  for (size_t i = 0; i < arm.joints.size(); ++i) {
    if (Lower(arm.joints[i].name) == "skeleton_root") {
      std::copy_n(own.joints[size_t(toShoulder)].head, 3, own.joints[i].head);
      placed[i] = true;
    }
  }
  for (size_t i = 0; i < arm.joints.size(); ++i) {
    settle(i, 0);
  }
  const uint32_t upper = body.own.joints[size_t(shoulder)].id;
  Move(model, weights.size(), [&](size_t i, float* p, float* n) {
    float share = 0.f;
    for (const auto& [joint, weight] : weights[i]) {
      share += joint == upper ? weight : 0.f;
    }
    float laid[3], turned[3];
    place(p, laid);
    for (int k = 0; k < 3; ++k) {
      turned[k] = laid[k] - to[k];
    }
    turn(turned);
    lay(n);
    float turnedN[3] = {n[0], n[1], n[2]};
    turn(turnedN);
    for (int k = 0; k < 3; ++k) {
      p[k] = laid[k] * (1.f - share) + (turned[k] + to[k]) * share;
      n[k] = n[k] * (1.f - share) + turnedN[k] * share;
    }
  });
  // Eight whole entries of 12 bytes to each 32 of padding; the last run covers them.
  while (weights.size() % 8 != 0) {
    weights.push_back(weights.back());
    for (int k = 0; k < 3; ++k) {
      Put32(model.arrays[0], 0);
      Put32(model.arrays[1], 0);
    }
  }
  Bytes runs;
  uint32_t count = 0;
  for (size_t i = 0; i < weights.size();) {
    size_t end = i;
    while (end < weights.size() && weights[end] == weights[i]) {
      ++end;
    }
    std::map<uint32_t, float> sums;
    for (const auto& [joint, weight] : weights[i]) {
      sums[joints[joint]] += weight;
    }
    Put32(runs, uint32_t(sums.size()));
    for (const auto& [joint, weight] : sums) {
      Put32(runs, joint);
      Put32(runs, Bits(weight));
    }
    Put32(runs, uint32_t(end - i));
    ++count;
    i = end;
  }
  Bytes cskr;
  Put32(cskr, count);
  cskr.insert(cskr.end(), runs.begin(), runs.end());
  for (int i = 0; i < 2; ++i) {
    Put32(cskr, 0xFFFFFFFF);
    Put32(cskr, uint32_t(weights.size()));
  }
  Set32(model.header, 8, U32(model.header, 8) | 0x1);
  Bytes cinf;
  if (!PortDread::PatchCinfHeads(bones.data(), bones.size(), own, cinf, error)) {
    return false;
  }
  const uint32_t id = PortArms::LeftId(bodyId);
  return (io.write(Hex8(id) + ".CMDL", PortEchoesSuits::WriteCmdl(model)) &&
          io.write(Hex8(PortArms::LeftSkinId(bodyId)) + ".CSKR", cskr) &&
          io.write(Hex8(PortPrime3Suits::SkeletonId(id)) + ".CINF", cinf)) ||
         Fail(error, "could not write the left arm");
}

// The port's own sidearm: a shell round the hand with a short barrel over the knuckles. `hand` is where
// the wrist is, the barrel along +Y.
constexpr uint64_t kPistolPaint = 0x5053540000000001, kPistolGlow = 0x5053540000000002;
uint32_t PistolTexture(uint64_t id) { return PortModelVariant::Id(0x50535400, int(id & 0xF)); }

Bytes Swatches(const std::array<uint32_t, 4>& colours) {
  // 16x16: a colour in each quarter, brushed between it and a darker one.
  Bytes out;
  Put32(out, 10);
  Put16(out, 16);
  Put16(out, 16);
  Put32(out, 1);
  for (const uint32_t colour : colours) {
    for (int block = 0; block < 4; ++block) {
      const uint32_t r = colour >> 16 & 255, g = colour >> 8 & 255, b = colour & 255;
      const auto pack = [](uint32_t red, uint32_t green, uint32_t blue) {
        return (red >> 3) << 11 | (green >> 2) << 5 | blue >> 3;
      };
      Put16(out, pack(r, g, b));
      Put16(out, pack(r * 7 / 10, g * 7 / 10, b * 7 / 10));
      Put32(out, block < 2 ? 0x00AA00AA : 0xAAFFAA55);
    }
  }
  return out;
}

PortPrime3Suits::Model PistolModel(const float (&hand)[3], bool alongX) {
  using namespace PortPrime3Suits;
  Model model;
  model.sets.resize(1);
  model.sets[0].resize(2);
  model.sets[0][0].color = kPistolPaint;
  model.sets[0][1].glow = kPistolGlow;
  model.surfaces.resize(2);
  model.surfaces[1].material = 1;
  for (auto& surface : model.surfaces) {
    surface.primitives.emplace_back(uint8_t(0x90), std::vector<Vertex>());
  }
  // The middle of each quarter of the texture.
  model.uvs = {0.25f, 0.25f, 0.75f, 0.25f, 0.25f, 0.75f, 0.75f, 0.75f};
  const auto triangle = [&](int surface, uint32_t swatch, const std::array<float, 3>& a, const std::array<float, 3>& b,
                            const std::array<float, 3>& c) {
    float u[3], v[3], n[3], length = 0.f;
    for (size_t k = 0; k < 3; ++k) {
      u[k] = b[k] - a[k];
      v[k] = c[k] - a[k];
    }
    for (int k = 0; k < 3; ++k) {
      n[k] = u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3];
      length += n[k] * n[k];
    }
    length = std::sqrt(length);
    if (length < 1e-9f) {
      return;
    }
    const auto put = [&](std::vector<float>& to, float x, float y, float z) {
      for (const float value : {alongX ? y : x, alongX ? -x : y, z}) {
        to.push_back(value);
      }
    };
    const uint32_t normal = uint32_t(model.normals.size() / 3);
    put(model.normals, n[0] / length, n[1] / length, n[2] / length);
    for (const auto* corner : {&a, &b, &c}) {
      const uint32_t position = uint32_t(model.positions.size() / 3);
      put(model.positions, hand[0] + (*corner)[0], hand[1] + (*corner)[1], hand[2] + (*corner)[2]);
      model.surfaces[size_t(surface)].primitives[0].second.push_back({position, normal, swatch, -1});
    }
  };
  // An eight-sided tube through rings across the barrel, closed at both ends.
  struct Ring {
    float y, x, z, wide, high, corner;
  };
  const auto tube = [&](int surface, uint32_t swatch, const std::vector<Ring>& rings) {
    const auto point = [](const Ring& r, int i) {
      const float w = r.wide, h = r.high, c = r.corner;
      const float across[8] = {w - c, w, w, w - c, c - w, -w, -w, c - w};
      const float up[8] = {-h, c - h, h - c, h, h, h - c, c - h, -h};
      return std::array<float, 3>{r.x + across[i], r.y, r.z + up[i]};
    };
    for (size_t r = 0; r + 1 < rings.size(); ++r) {
      for (int i = 0; i < 8; ++i) {
        const auto a = point(rings[r], i), b = point(rings[r], (i + 1) % 8);
        const auto c = point(rings[r + 1], (i + 1) % 8), d = point(rings[r + 1], i);
        triangle(surface, swatch, a, c, b);
        triangle(surface, swatch, a, d, c);
      }
    }
    for (int i = 1; i + 1 < 8; ++i) {
      triangle(surface, swatch, point(rings.front(), 0), point(rings.front(), i), point(rings.front(), i + 1));
      triangle(surface, swatch, point(rings.back(), 0), point(rings.back(), i + 1), point(rings.back(), i));
    }
  };
  // Paint: 0 pale metal, 1 dark metal, 2 rubber, 3 accent.
  tube(0, 0, {{0.015f, 0, -0.004f, 0.036f, 0.030f, 0.014f}, {0.04f, 0, -0.004f, 0.061f, 0.045f, 0.020f},
              {0.16f, 0, -0.004f, 0.061f, 0.045f, 0.020f}, {0.205f, 0, 0.002f, 0.034f, 0.030f, 0.014f}});
  tube(0, 1, {{-0.02f, 0, 0.040f, 0.012f, 0.010f, 0.005f}, {0.02f, 0, 0.047f, 0.022f, 0.021f, 0.008f},
              {0.21f, 0, 0.044f, 0.022f, 0.021f, 0.008f}, {0.235f, 0, 0.040f, 0.018f, 0.018f, 0.007f}});
  tube(0, 1, {{0.20f, 0, 0.034f, 0.015f, 0.015f, 0.006f}, {0.285f, 0, 0.034f, 0.013f, 0.013f, 0.005f}});
  tube(0, 0, {{0.27f, 0, 0.034f, 0.018f, 0.018f, 0.007f}, {0.30f, 0, 0.034f, 0.018f, 0.018f, 0.007f}});
  tube(0, 2, {{0.20f, 0, 0.004f, 0.012f, 0.010f, 0.004f}, {0.275f, 0, 0.010f, 0.009f, 0.008f, 0.003f}});
  for (const float side : {-1.f, 1.f}) {
    tube(0, 3, {{0.055f, side * 0.059f, 0.004f, 0.006f, 0.012f, 0.003f}, {0.165f, side * 0.055f, 0.006f, 0.006f, 0.006f, 0.003f}});
    tube(1, 0, {{0.03f, side * 0.0215f, 0.050f, 0.002f, 0.004f, 0.001f}, {0.20f, side * 0.0215f, 0.047f, 0.002f, 0.004f, 0.001f}});
  }
  tube(0, 2, {{0.06f, 0, 0.069f, 0.005f, 0.004f, 0.002f}, {0.17f, 0, 0.066f, 0.005f, 0.004f, 0.002f}});
  tube(1, 0, {{0.292f, 0, 0.034f, 0.010f, 0.010f, 0.004f}, {0.303f, 0, 0.034f, 0.010f, 0.010f, 0.004f}});
  return model;
}

Bytes PistolPicture(uint64_t id) {
  return id == kPistolPaint ? Swatches({0xB9C4CE, 0x3B4350, 0x1E2126, 0x2F7FA8})
                            : Swatches({0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF});
}

bool MakePistol(const Io& io, const float (&hand)[3], bool alongX, PrimeCmdl& out, std::string* error) {
  Bytes none;
  return PortPrime3Suits::Write(PistolModel(hand, alongX), PistolTexture, out, none, error) &&
         ((io.write(Hex8(PistolTexture(kPistolPaint)) + ".TXTR", PistolPicture(kPistolPaint)) &&
           io.write(Hex8(PistolTexture(kPistolGlow)) + ".TXTR", PistolPicture(kPistolGlow))) ||
          Fail(error, "could not write the sidearm"));
}

bool WriteGun(const Io& io, uint32_t bodyId, const Body& body, bool pistol, std::string* error) {
  const int elbow = FindJoint(body.own, "r_elbow");
  int hand = FindJoint(body.own, "r_wrist");
  hand = hand >= 0 ? hand : FindJoint(body.own, "gun_lctr");
  PrimeCmdl model;
  std::vector<Weights> weights;
  if (elbow < 0 || hand < 0) {
    return Fail(error, "no right arm");
  }
  if (!Cut(body, Below(body.own, "r_elbow"), model, weights, error)) {
    return false;
  }
  const float* const from = body.own.joints[size_t(elbow)].head;
  // The arm lies along +X: forward for the gun. Its muzzle at Prime's, and no longer than fits before
  // the eyes.
  float low = 1e9f, high = -1e9f;
  for (size_t i = 0; i < weights.size(); ++i) {
    const float along = F32(model.arrays[0], i * 12) - from[0];
    low = std::min(low, along);
    high = std::max(high, along);
  }
  constexpr float kPistolReach = 0.30f, kHand = 0.19f; // from the wrist
  const float wrist = high - kHand;
  const float reach = pistol ? wrist + kPistolReach : high;
  const float scale = std::min(1.f, 0.85f / std::max(reach - low, 0.01f));
  const float shift = kMuzzle - reach * scale;
  Move(model, weights.size(), [&](size_t, float* p, float* n) {
    const float in[3] = {p[0] - from[0], p[1] - from[1], p[2] - from[2]};
    p[0] = -in[1] * scale;
    p[1] = in[0] * scale + shift;
    p[2] = in[2] * scale;
    const float nx = n[0];
    n[0] = -n[1];
    n[1] = nx;
  });
  // MergeCmdl counts the entries by the arrays' sizes.
  if (pistol) {
    // Round the middle of the hand.
    float held[3] = {0.f, wrist * scale + shift, 0.f}, count = 0.f;
    for (size_t i = 0; i < weights.size(); ++i) {
      if (F32(model.arrays[0], i * 12 + 4) > held[1] + 0.03f * scale) {
        held[0] += F32(model.arrays[0], i * 12);
        held[2] += F32(model.arrays[0], i * 12 + 8);
        count += 1.f;
      }
    }
    held[0] /= std::max(count, 1.f);
    held[2] /= std::max(count, 1.f);
    PrimeCmdl sidearm;
    if (!MakePistol(io, held, false, sidearm, error) ||
        !PortEchoesSuits::MergeCmdl(model, sidearm, error)) {
      return false;
    }
  }
  Io with = io; // the sidearm's textures too
  with.picture = [&io](uint32_t id, Bytes& out) {
    for (const uint64_t own : {kPistolPaint, kPistolGlow}) {
      if (id == PistolTexture(own)) {
        out = PistolPicture(own);
        return true;
      }
    }
    return io.picture(id, out);
  };
  Bytes retailSkin, cskr;
  uint32_t joint = 0;
  const auto& gun = PortEchoesSuits::kGuns[0];
  if (!io.retail(kCSKR, gun.cskr, retailSkin) || !PortEchoesSuits::MainJoint(retailSkin, joint, error) ||
      !BeamSets(with, model, false, error) || !PortEchoesSuits::RigidSkin(model, joint, cskr, error)) {
    return false;
  }
  const uint32_t cmdlId = PortArms::GunId(gun.cmdl, bodyId), cskrId = PortArms::GunId(gun.cskr, bodyId);
  if (!io.write(Hex8(cmdlId) + ".CMDL", PortEchoesSuits::WriteCmdl(model)) || !io.write(Hex8(cskrId) + ".CSKR", cskr)) {
    return Fail(error, "could not write the gun");
  }
  for (const uint32_t id : PortEchoesSuits::kBeamAncs) {
    Bytes ancs;
    if (!io.retail(kANCS, id, ancs) || !PatchGun(ancs, cmdlId, cskrId, error)) {
      return Fail(error, "Prime's gun " + Hex8(id) + " is not the one this importer knows");
    }
    if (!io.write(Hex8(PortArms::GunId(id, bodyId)) + ".ANCS", ancs)) {
      return Fail(error, "could not write the gun");
    }
  }
  return true;
}
} // namespace

bool Recolour(std::vector<uint8_t>& texture, const std::function<void(float (&rgb)[3])>& change) {
  if (U32(texture, 0) != 10) {
    return false;
  }
  for (size_t at = 12; at + 8 <= texture.size(); at += 8) {
    const uint32_t before[2] = {U16(texture, at), U16(texture, at + 2)};
    uint32_t after[2];
    for (int e = 0; e < 2; ++e) {
      float rgb[3] = {float(before[e] >> 11) / 31.f, float(before[e] >> 5 & 63) / 63.f, float(before[e] & 31) / 31.f};
      change(rgb);
      const auto whole = [](float v, float top) { return uint32_t(std::lround(std::clamp(v, 0.f, 1.f) * top)); };
      after[e] = whole(rgb[0], 31.f) << 11 | whole(rgb[1], 63.f) << 5 | whole(rgb[2], 31.f);
    }
    // Which end is greater says how the two between are read: kept, by trading the ends.
    const bool solid = before[0] > before[1];
    uint32_t bits = U32(texture, at + 4);
    if (solid && after[0] == after[1]) {
      bits = 0;
    } else if (solid ? after[0] < after[1] : after[0] > after[1]) {
      std::swap(after[0], after[1]);
      for (int i = 0; i < 32; i += 2) {
        if (solid || (bits >> i & 3) < 2) {
          bits ^= 1u << i;
        }
      }
    }
    Set32(texture, at, after[0] << 16 | after[1]);
    Set32(texture, at + 4, bits);
  }
  return true;
}

bool BeamSets(const Io& io, PrimeCmdl& gun, bool blue, std::string* error) {
  static constexpr float kBeams[5][3] = {
      {1.f, 0.79f, 0.2f}, {0.64f, 0.88f, 1.f}, {0.7f, 0.45f, 1.f}, {1.f, 0.24f, 0.1f}, {0.22f, 0.65f, 1.f}};
  Set plain;
  if (gun.materialSets.empty() || !SplitSet(gun.materialSets[0], plain)) {
    return Fail(error, "materials not understood");
  }
  std::vector<Bytes> sets;
  for (int beam = 0; beam < 5; ++beam) {
    Set set = plain;
    std::map<std::pair<uint32_t, bool>, uint32_t> made; // texture index and whether it glows, to its new index
    for (Bytes& material : set.materials) {
      const uint32_t flags = U32(material, 0), textures = U32(material, 4);
      size_t at = 8 + size_t(textures) * 4 + 8; // past the vertex flags and the group
      if ((flags & 0x8) != 0) {
        at += 4 + size_t(U32(material, at)) * 4;
      }
      at += 4; // the blend
      if ((flags & 0x400) != 0) {
        at += 4;
      }
      at += 4 + size_t(U32(material, at)) * 4; // the colour channels
      const uint32_t stages = U32(material, at);
      at += 4;
      for (uint32_t stage = 0; stage < stages && stages <= 16; ++stage) {
        // A stage that adds its texture, or shows it alone, is a light: 0x110F takes a TEV register
        // the game sets for the troopers.
        const uint32_t word = U32(material, at + size_t(stage) * 20) & 0xFFFFF;
        const bool glows = word == 0x310F || word == 0x110F || word == 0x7A18F;
        const uint32_t map = U32(material, at + size_t(stages) * 20 + size_t(stage) * 4) & 0xFF;
        if ((!glows && !(blue && stage == 0)) || map >= textures) {
          continue;
        }
        const uint32_t index = U32(material, 8 + size_t(map) * 4);
        if (index >= plain.textures.size()) {
          continue; // this one's already
        }
        const auto known = made.find({index, glows});
        if (known != made.end()) {
          Set32(material, 8 + size_t(map) * 4, known->second);
          continue;
        }
        Bytes picture;
        const uint32_t id = plain.textures[index];
        if (!io.picture(id, picture)) {
          return Fail(error, "texture " + Hex8(id) + " is missing");
        }
        const bool changed = Recolour(picture, [&](float (&rgb)[3]) {
          const float top = std::max({rgb[0], rgb[1], rgb[2]}), least = std::min({rgb[0], rgb[1], rgb[2]});
          // Of a texture that is not a light, only what is blue.
          if (!glows && (top <= 0.f || (top - least) / top < 0.35f || rgb[2] < top * 0.8f)) {
            return;
          }
          for (int k = 0; k < 3; ++k) {
            rgb[k] = top * kBeams[beam][k];
          }
        });
        if (!changed) {
          continue;
        }
        const uint32_t own = PortModelVariant::Id(id, 0x424D00 + beam * 2 + (glows ? 1 : 0)); // "BM"
        if (!io.write(Hex8(own) + ".TXTR", picture)) {
          return Fail(error, "could not write " + Hex8(own));
        }
        made[{index, glows}] = uint32_t(set.textures.size());
        Set32(material, 8 + size_t(map) * 4, uint32_t(set.textures.size()));
        set.textures.push_back(own);
      }
    }
    sets.push_back(JoinSet(set));
  }
  gun.materialSets = std::move(sets);
  return true;
}

bool PatchGun(std::vector<uint8_t>& ancs, uint32_t cmdl, uint32_t cskr, std::string* error) {
  if (!PortEchoesSuits::PatchGunAncs(ancs, error)) {
    return false;
  }
  // The hologram stays Prime's, the solid gun is the one given.
  for (const auto& gun : PortEchoesSuits::kGuns) {
    const bool solid = &gun == &PortEchoesSuits::kGuns[0];
    for (size_t at = 0; at + 8 <= ancs.size(); ++at) {
      if (U32(ancs, at) == PortEchoesSuits::Cannon(gun.cmdl) && U32(ancs, at + 4) == PortEchoesSuits::Cannon(gun.cskr)) {
        Set32(ancs, at, solid ? cmdl : gun.cmdl);
        Set32(ancs, at + 4, solid ? cskr : gun.cskr);
      }
    }
  }
  return true;
}

bool WriteArms(const Io& io, uint32_t bodyId, const Body& body, Gun gun, std::string* error) {
  return WriteLeft(io, bodyId, body, error) &&
         (gun == kGun_None || WriteGun(io, bodyId, body, gun == kGun_Pistol, error));
}

bool WritePistol(const Io& io, uint32_t id, std::string* error) {
  PrimeCmdl model;
  return MakePistol(io, {0.f, 0.20f, 0.f}, true, model, error) &&
         (io.write(Hex8(id) + ".CMDL", PortEchoesSuits::WriteCmdl(model)) || Fail(error, "could not write the sidearm"));
}

} // namespace PortCharacterArms
