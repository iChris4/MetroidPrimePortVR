// The Prime 3 suits conversion. See port_prime3_suits.h.

#include "port_prime3_suits.h"

#include "port_bytes.h"
#include "port_character_arms.h"
#include "port_character_arms_mod.h"
#include "port_dread_samus.h"
#include "port_model_variant.h"
#include "port_other_m_mod.h"
#include "port_prime_pirates_mod.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <set>
#include <tuple>

namespace PortPrime3Suits {
namespace {

using Bytes = std::vector<uint8_t>;

constexpr uint32_t FourCC(const char (&text)[5]) {
  return uint32_t(uint8_t(text[0])) << 24 | uint32_t(uint8_t(text[1])) << 16 | uint32_t(uint8_t(text[2])) << 8 |
         uint32_t(uint8_t(text[3]));
}
constexpr uint32_t kCMDL = FourCC("CMDL"), kCSKR = FourCC("CSKR"), kCINF = FourCC("CINF"), kTXTR = FourCC("TXTR"),
                   kANCS = FourCC("ANCS");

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
std::string Hex16(uint64_t id) { return Hex8(uint32_t(id >> 32)) + Hex8(uint32_t(id)); }

// Big-endian reads; past the end they set `bad` and give 0.
struct Reader {
  const uint8_t* data;
  size_t size;
  bool bad = false;
  bool Has(size_t at, size_t length) const { return at <= size && length <= size - at; }
  uint8_t U8(size_t at) { return Has(at, 1) ? data[at] : (bad = true, 0); }
  uint16_t U16(size_t at) { return Has(at, 2) ? uint16_t(data[at] << 8 | data[at + 1]) : (bad = true, 0); }
  uint32_t U32(size_t at) { return Has(at, 4) ? port::ReadBE32(data + at) : (bad = true, 0); }
  uint64_t U64(size_t at) {
    const uint64_t high = U32(at);
    return high << 32 | U32(at + 4);
  }
  float F32(size_t at) {
    const uint32_t bits = U32(at);
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
  }
};

void Put16(Bytes& out, uint32_t value) {
  out.push_back(uint8_t(value >> 8));
  out.push_back(uint8_t(value));
}
void Put32(Bytes& out, uint32_t value) {
  Put16(out, value >> 16);
  Put16(out, value);
}
void PutF(Bytes& out, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  Put32(out, bits);
}
void Set32(Bytes& out, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    out[at + i] = uint8_t(value >> (24 - 8 * i));
  }
}
void Pad32(Bytes& out) { out.resize((out.size() + 31) & ~size_t(31), 0); }

// How a material's display lists are laid out.
struct Layout {
  bool matrices = false;
  bool uv = false;
  size_t Size() const { return (matrices ? 6u : 4u) + (uv ? 2u : 0u); }
};

bool ParseMaterial(Reader& r, size_t& at, Material& out, Layout& layout, std::string* error) {
  const uint32_t size = r.U32(at);
  const size_t end = at + 4 + size;
  if (r.bad || !r.Has(at + 4, size) || size < 32) {
    return Fail(error, "material cut short");
  }
  const uint32_t vertex = r.U32(at + 16);
  layout.uv = (vertex & 0xFFFFFF) == 0x30F;
  if (!layout.uv && (vertex & 0xFFFFFF) != 0xF) {
    return Fail(error, "vertex layout " + Hex8(vertex) + " not known");
  }
  layout.matrices = (vertex >> 24) == 0x81;
  if (!layout.matrices && (vertex >> 24) != 0) {
    return Fail(error, "vertex matrices " + Hex8(vertex) + " not known");
  }
  size_t p = at + 32;
  bool ended = false;
  while (p < end && !ended && !r.bad) {
    switch (r.U32(p)) {
    case FourCC("PASS"): {
      const uint32_t length = r.U32(p + 4);
      const uint64_t texture = r.U64(p + 16);
      switch (r.U32(p + 8)) {
      case FourCC("CLR "): out.color = texture; break;
      case FourCC("INCA"):
        // A glow read as a reflection (UV animation 3) is left out: it would lie flat on the model.
        if (r.U32(p + 28) < 4 || r.U16(p + 34) != 3) {
          out.glow = texture;
        }
        break;
      case FourCC("RFLV"): out.mask = texture; break;
      case FourCC("RFLD"): out.reflection = texture; break;
      case FourCC("TRAN"): out.cutout = texture; break;
      default: break; // no such pass on the suits
      }
      p += 8 + size_t(length);
      break;
    }
    case FourCC("INT "):
      if (r.U32(p + 4) == FourCC("OPAC")) {
        out.opacity = int(std::min<uint32_t>(r.U32(p + 8), 255));
      }
      p += 12;
      break;
    case FourCC("CLR "): p += 12; break;
    case FourCC("END "): ended = true; break;
    default: return Fail(error, "material part " + Hex8(r.U32(p)) + " not known");
    }
  }
  if (r.bad || !ended) {
    return Fail(error, "material layout not understood");
  }
  at = end;
  return true;
}

// A texture's TEV stages, as Prime's own suits have them.
struct Stage {
  uint32_t color, alpha, colorOp, alphaOp, inputs;
};
constexpr Stage kColor = {0x7A14F, 0x21CE7, 0x100, 0x100, 0x4};
constexpr Stage kColorSee = {0x7A14F, 0x31CE7, 0x100, 0x100, 0x1C0C04}; // alpha the konst colour's
constexpr Stage kGlow = {0x310F, 0x31CE7, 0x100, 0x100, 0x6};
constexpr Stage kMask = {0x43DEF, 0x31CE7, 0x700, 0x700, 0xFF};
constexpr Stage kReflection = {0x20CF, 0x1CE7, 0x100, 0x100, 0xFF};
constexpr Stage kGlowAlone = {0x7A18F, 0x31CE7, 0x100, 0x100, 0x6};
constexpr uint32_t kUvGen = 0x1EBC40, kSphereGen = 0x4010;

Bytes MaterialBytes(const Material& m, const std::function<uint32_t(uint64_t)>& index) {
  std::vector<std::pair<uint32_t, Stage>> stages;
  const bool see = m.opacity < 255 && m.color != 0;
  const bool cut = !see && m.cutout != 0;
  const bool alone = m.color == 0;
  if (alone) {
    stages.emplace_back(index(m.glow), kGlowAlone);
  } else {
    stages.emplace_back(index(m.color), see ? kColorSee : kColor);
    if (m.glow != 0) {
      stages.emplace_back(index(m.glow), kGlow);
      if (cut) {
        stages.back().second.alpha = 0x1CE7; // the first stage's
      }
    }
    if (m.mask != 0 && m.reflection != 0) {
      stages.emplace_back(index(m.mask), kMask);
      stages.emplace_back(index(m.reflection), kReflection);
    }
  }
  const bool reflects = !alone && m.mask != 0 && m.reflection != 0;
  const uint32_t count = uint32_t(stages.size());
  Bytes out;
  Put32(out, ((1u << count) - 1) << 16 | 0x1083 | (alone || see ? 0x10u : 0u) | (see ? 0x8u : 0u) |
                 (cut ? 0x20u : 0u));
  Put32(out, count);
  for (const auto& stage : stages) {
    Put32(out, stage.first);
  }
  Put32(out, 0x30F);
  Put32(out, (alone ? 8u : 0u) | (cut ? 16u : 0u) | (see ? 4u : 0u) | (reflects ? 2u : 0u) | (!alone && m.glow != 0 ? 1u : 0u));
  if (see) {
    Put32(out, 1);
    Put32(out, 0xFFFFFF00u | uint32_t(m.opacity));
  }
  Put32(out, alone ? 0x10001 : see ? 0x50004 : 1);
  Put32(out, 1);
  Put32(out, alone ? 0x3000 : 0x3001);
  Put32(out, count);
  for (const auto& [texture, s] : stages) {
    for (const uint32_t word : {s.color, s.alpha, s.colorOp, s.alphaOp, s.inputs}) {
      Put32(out, word);
    }
  }
  for (uint32_t i = 0; i < count; ++i) {
    Put32(out, i << 8 | i);
  }
  Put32(out, count);
  for (uint32_t i = 0; i < count; ++i) {
    Put32(out, reflects && i + 1 == count ? kSphereGen : kUvGen);
  }
  if (reflects) {
    Put32(out, 8);
    Put32(out, 1);
    Put32(out, 0); // the sphere map
  } else {
    Put32(out, 4);
    Put32(out, 0);
  }
  return out;
}

std::string Lower(std::string text) {
  for (char& c : text) {
    c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
  }
  return text;
}

// Prime's skeletons and Corruption's.
struct Target {
  const char* what;
  uint64_t cmdl, cskr, cinf;
  uint32_t toCmdl, toCskr, toCinf;
  bool arm = false;
};
constexpr uint64_t kLowCinf = 0xC35192E8A235DB76, kHighCinf = 0xEF06E093948E1838, kArmCinf = 0xD66A002671D9511F;
// Varia is Corruption's Varia Suit, Gravity the PED Suit and Phazon the PED Suit most corrupted. The
// detailed Varia is the cutscene body; the PED Suit's is its in-game one everywhere.
constexpr uint64_t kVaria = 0xC1778748BFD43AB6, kVariaSkin = 0x1D5606086B6D50B3;
constexpr uint64_t kVariaLow = 0x61A7F23301C36C03, kVariaLowSkin = 0x3BDE0937138630C2;
constexpr uint64_t kPed = 0xC38A544A62405984, kPedSkin = 0xBA6EBB1CADB67738;
constexpr uint64_t kPed4 = 0xD1F33C3AAC152ACC, kPed4Skin = 0x85605413F458AFCC;
constexpr Target kTargets[] = {
    {"Varia Suit, cutscenes", kVaria, kVariaSkin, kHighCinf, 0x776C1A96, 0x1C43B540, 0x19C53902},
    {"PED Suit, cutscenes", kPed, kPedSkin, kLowCinf, 0x57F5C930, 0x3CDA66E6, 0x19C53902},
    {"corrupted PED Suit, cutscenes", kPed4, kPed4Skin, kLowCinf, 0x2782648E, 0x4CADCB58, 0x19C53902},
    {"Varia Suit", kVariaLow, kVariaLowSkin, kLowCinf, 0xE449874A, 0x8F66289C, 0xA496DA02},
    {"PED Suit", kPed, kPedSkin, kLowCinf, 0x57489AD3, 0x3C673505, 0xA496DA02},
    {"corrupted PED Suit", kPed4, kPed4Skin, kLowCinf, 0x891E00FD, 0xE231AF2B, 0xA496DA02},
    {"Varia Suit, pause screen", kVaria, kVariaSkin, kHighCinf, 0xA602C954, 0xCD2D6682, 0xF76E70A6},
    {"PED Suit, pause screen", kPed, kPedSkin, kLowCinf, 0x11A5BC8A, 0x7A8A135C, 0xF76E70A6},
    {"corrupted PED Suit, pause screen", kPed4, kPed4Skin, kLowCinf, 0x5644E7A1, 0x3D6B4877, 0xF76E70A6},
    {"Varia left arm", 0x38137D8B2E1DFDE1, 0x956094C54E0A893E, kArmCinf, 0x00A6EC53, 0x6B894385, 0x516F4445, true},
    {"PED left arm", 0xB5A47211DD8153A7, 0x3B85F60ED4CAB53E, kArmCinf, 0xCBFA3FF6, 0xA0D59020, 0x516F4445, true},
    {"corrupted PED left arm", 0x2F171258C2709B15, 0xF6796B22B8DD30DC, kArmCinf, 0xD6FF0F4E, 0xBDD0A098, 0x516F4445,
     true},
};
// By Prime's suit (CPlayerState::EPlayerSuit); its Spider Ball looks the same.
struct Ball {
  const char* what;
  int suit;
  uint64_t cmdl;
};
constexpr Ball kBalls[] = {
    {"Varia Morph Ball", 2, 0x65625A4714720DFC},
    {"PED Morph Ball", 1, 0xE1DBBAD2E3292BC7},
    {"corrupted PED Morph Ball", 3, 0x90A9DEEA410B5580},
};
// In the order of kCharacters.
struct Person {
  uint64_t cmdl, cskr, cinf;
};
constexpr Person kPeople[] = {
    {0x9AB9143232B20AB2, 0x6DEBB4FEA875636F, 0xADBA16A78D7D49F7}, {0x2F59DC680B2C98A0, 0x75356ED482C60F71, 0xB751E61FE08EB79C},
    {0x4ABAF50840702709, 0xC64B63BF2E7C4576, 0xBE863AA9A66B1448}, {0x84388E673EFF2454, 0xC48B908FCDCB551F, 0x621D2731354F808F},
    {0xBA4C979E3730E594, 0x7A66775DE2B6F57B, 0x621D2731354F808F}, {0xD1466B38A70B4199, 0xA979D74D5992DA7D, 0x4E24FE05D6787B98},
    {0x526385545A33B7AB, 0xC64636AB2ED49335, 0xE52946468BDC7AB5}, {0x97E24BC0B85E7F16, 0xCA7B0217A1F6930C, 0xF655F1C5AC38B0F9},
    {0x47BED4D03EBAB3CA, 0xBD84CD66DC33CCBB, 0x6D25B82428BB4F52}, {0x1A1A86E47C868B29, 0x0297F9D61748C9FA, 0x6D25B82428BB4F52},
    {0x92274A7AD4DBF1E1, 0xA98FBD417D16185A, 0x6D25B82428BB4F52}, {0x5B9239B8B1C068E5, 0xA90AC6E1C1BF1571, 0x8ABB5956F93A6527},
};
static_assert(std::size(kPeople) == size_t(kCharacterCount));
constexpr uint32_t kSkeletons[] = {0x19C53902, 0xA496DA02, 0xF76E70A6}; // cutscenes, in game, the pause screen
constexpr uint64_t kGun = 0xACF2E405F3E829CD, kGunSkin = 0x7A0C74817F41F528, kGunCinf3 = 0x9A0C67752D5F88E9;
// The PED Troopers' arm weapon, lying as on the arm it is cut from: the way of its barrel and its
// size next to Samus'.
constexpr uint64_t kWeapon = 0x6A8F1EAD991332D0;
constexpr float kWeaponWay[3] = {-0.291f, 0.95f, -0.113f};
constexpr float kWeaponScale = 0.6f;
constexpr float kWeaponTip = 0.583f;   // LBEAM on Prime's gun
constexpr float kWeaponBack = -0.05f;  // along the forearm from GUN_LCTR

} // namespace

bool ParsePak(const uint8_t* data, size_t size, std::vector<Resource>& out, size_t& needed) {
  needed = 0x80;
  if (size < needed) {
    return false;
  }
  Reader r{data, size};
  const uint32_t start = r.U32(4);
  needed = 0;
  if (r.U32(0) != 2 || start < 0x18 || start > 0x1000) {
    return false;
  }
  const uint32_t sections = r.U32(start);
  if (r.bad || sections == 0 || sections > 16) {
    return false;
  }
  uint64_t at = (uint64_t(start) + 4 + sections * 8 + 63) & ~uint64_t(63);
  uint64_t table = 0, tableSize = 0, contents = 0;
  for (uint32_t i = 0; i < sections; ++i) {
    const uint32_t type = r.U32(start + 4 + i * 8);
    const uint32_t length = r.U32(start + 8 + i * 8);
    if (type == FourCC("RSHD")) {
      table = at;
      tableSize = length;
    } else if (type == FourCC("DATA")) {
      contents = at;
    }
    at += length;
  }
  if (r.bad || table == 0 || contents == 0 || tableSize < 4) {
    return false;
  }
  if (table + tableSize > size) {
    needed = size_t(table + tableSize);
    return false;
  }
  const uint32_t count = r.U32(size_t(table));
  if (count > (tableSize - 4) / 24) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    const size_t p = size_t(table) + 4 + i * 24;
    out.push_back({r.U32(p + 4), r.U64(p + 8), r.U32(p) != 0, contents + r.U32(p + 20), r.U32(p + 16)});
  }
  return true;
}

bool Decompress(const uint8_t* data, size_t size, std::vector<uint8_t>& out, std::string* error) {
  Reader r{data, size};
  const uint32_t blocks = r.U32(4);
  if (r.bad || r.U32(0) != FourCC("CMPD") || blocks > size / 8) {
    return Fail(error, "not a compressed resource");
  }
  out.clear();
  size_t at = 8 + size_t(blocks) * 8;
  for (uint32_t i = 0; i < blocks; ++i) {
    const uint32_t packed = r.U32(8 + i * 8) & 0xFFFFFF;
    const uint32_t length = r.U32(12 + i * 8);
    if (r.bad || !r.Has(at, packed) || length > (64u << 20)) {
      return Fail(error, "block cut short");
    }
    if (packed == length) {
      out.insert(out.end(), data + at, data + at + packed);
    } else {
      // Echoes' form is the length, then the same segments.
      Bytes whole, block;
      Put32(whole, length);
      whole.insert(whole.end(), data + at, data + at + packed);
      if (!PortEchoesSuits::Decompress(whole.data(), whole.size(), block, error)) {
        return false;
      }
      out.insert(out.end(), block.begin(), block.end());
    }
    at += packed;
  }
  return true;
}

bool ParseModel(const std::vector<uint8_t>& cmdl, const std::vector<uint8_t>& skin, Model& out, std::string* error) {
  Reader r{cmdl.data(), cmdl.size()};
  if (r.U32(0) != 0xDEADBABE || r.U32(4) != 5) {
    return Fail(error, "not a version 5 model");
  }
  const uint32_t flags = r.U32(8);
  const uint32_t count = r.U32(36), sets = r.U32(40);
  if (r.bad || count < 7 || count > 4096 || sets == 0 || sets > 16) {
    return Fail(error, "model header not understood");
  }
  std::vector<std::pair<size_t, size_t>> sections;
  size_t at = (44 + size_t(count) * 4 + 31) & ~size_t(31);
  for (uint32_t i = 0; i < count; ++i) {
    sections.emplace_back(at, r.U32(44 + i * 4));
    at += sections.back().second;
  }
  if (r.bad || at > cmdl.size()) {
    return Fail(error, "model cut short");
  }
  out = {};
  // The material sets, one after the other in the first section.
  bool matrices = false;
  std::vector<Layout> layouts; // the first set's: they are alike
  at = sections[0].first;
  for (uint32_t s = 0; s < sets; ++s) {
    const uint32_t materials = r.U32(at);
    at += 4;
    if (r.bad || materials > 256) {
      return Fail(error, "material set not understood");
    }
    auto& set = out.sets.emplace_back(materials);
    for (Material& material : set) {
      Layout layout;
      if (!ParseMaterial(r, at, material, layout, error)) {
        return false;
      }
      matrices = matrices || layout.matrices;
      if (s == 0) {
        layouts.push_back(layout);
      }
    }
  }
  const auto floats = [&](size_t section, size_t stride, std::vector<float>& to) {
    const auto [start, length] = sections[section];
    for (size_t i = 0; i < length / (4 * stride) * stride; ++i) {
      to.push_back(r.F32(start + i * 4));
    }
  };
  floats(1, 3, out.positions);
  if (flags & 0x2) {
    for (size_t i = 0; i < sections[2].second / 6 * 3; ++i) {
      out.normals.push_back(float(int16_t(r.U16(sections[2].first + i * 2))) / 16384.f);
    }
  } else {
    floats(2, 3, out.normals);
  }
  floats(4, 2, out.uvs);

  // The skin: groups of weights, then runs of ten groups that a surface's matrix slots pick from.
  std::vector<uint32_t> slots;
  if (matrices != !skin.empty()) {
    return Fail(error, "skin and vertex layout disagree");
  }
  if (!skin.empty()) {
    Reader k{skin.data(), skin.size()};
    const uint32_t groups = k.U32(8);
    if (k.bad || k.U32(0) != FourCC("SKIN") || k.U32(4) != 2 || groups > skin.size() / 8) {
      return Fail(error, "skin not understood");
    }
    size_t p = 12;
    for (uint32_t g = 0; g < groups; ++g) {
      const uint32_t weights = k.U32(p);
      if (k.bad || weights == 0 || weights > 64) {
        return Fail(error, "skin group not understood");
      }
      auto& group = out.groups.emplace_back();
      for (uint32_t w = 0; w < weights; ++w) {
        group.push_back({k.U32(p + 4 + w * 8), k.F32(p + 8 + w * 8)});
      }
      p += 8 + size_t(weights) * 8;
    }
    const uint32_t total = k.U32(p);
    for (uint32_t i = 0; i < total && !k.bad; ++i) {
      slots.push_back(k.U16(p + 4 + i * 2));
    }
    if (k.bad) {
      return Fail(error, "skin cut short");
    }
  }

  for (size_t s = 6; s < sections.size(); ++s) {
    Reader d{cmdl.data() + sections[s].first, sections[s].second};
    Surface& surface = out.surfaces.emplace_back();
    for (int i = 0; i < 3; ++i) {
      surface.centre[i] = d.F32(size_t(i) * 4);
    }
    surface.material = d.U32(12);
    const uint32_t length = d.U32(16) & 0xFFFFFF;
    const int run = int16_t(d.U16(44));
    if (d.bad || length > d.size || surface.material >= out.sets[0].size()) {
      return Fail(error, "surface header not understood");
    }
    const Layout& layout = layouts[surface.material];
    const size_t vertexSize = layout.Size();
    if (layout.matrices != matrices) {
      return Fail(error, "a part without weights");
    }
    size_t p = d.size - length;
    while (p < d.size && d.data[p] != 0) {
      auto& primitive = surface.primitives.emplace_back(uint8_t(d.data[p] & 0xF8), std::vector<Vertex>());
      const uint32_t vertices = d.U16(p + 1);
      p += 3;
      if (d.bad || !d.Has(p, vertices * vertexSize)) {
        return Fail(error, "display list cut short");
      }
      for (uint32_t v = 0; v < vertices; ++v, p += vertexSize) {
        Vertex vertex;
        const size_t q = p + (matrices ? 2 : 0);
        vertex.position = d.U16(q);
        vertex.normal = d.U16(q + 2);
        vertex.uv = layout.uv ? d.U16(q + 4) : 0;
        if (matrices) {
          const size_t slot = size_t(std::max(run, 0)) * 10 + d.data[p] / 3;
          vertex.group = run >= 0 && slot < slots.size() ? int(slots[slot]) : -1;
          if (vertex.group < 0 || size_t(vertex.group) >= out.groups.size()) {
            return Fail(error, "vertex without weights");
          }
        }
        if (size_t(vertex.position) * 3 + 2 >= out.positions.size() ||
            size_t(vertex.normal) * 3 + 2 >= out.normals.size() || size_t(vertex.uv) * 2 + 1 >= out.uvs.size()) {
          return Fail(error, "vertex index past its array");
        }
        primitive.second.push_back(vertex);
      }
    }
  }
  // Parts with neither colour nor glow (the backs of eyes) have nothing to draw.
  out.surfaces.erase(std::remove_if(out.surfaces.begin(), out.surfaces.end(),
                                    [&out](const Surface& surface) {
                                      const Material& material = out.sets[0][surface.material];
                                      return material.color == 0 && material.glow == 0;
                                    }),
                     out.surfaces.end());
  return !r.bad || Fail(error, "model cut short");
}

bool ParseHeads(const std::vector<uint8_t>& cinf, std::vector<std::vector<float>>& out) {
  Reader r{cinf.data(), cinf.size()};
  const uint32_t count = r.U32(0);
  size_t at = 4;
  for (uint32_t i = 0; i < count && !r.bad; ++i) {
    out.push_back({r.F32(at + 8), r.F32(at + 12), r.F32(at + 16)});
    at += 56 + size_t(r.U32(at + 52)) * 4;
  }
  return !r.bad;
}

bool Reskin(Model& model, const std::vector<PortEchoesSuits::EchoesJoint>& from,
            const std::vector<std::vector<float>>& fromHeads, const PortDread::PrimeSkeleton& to,
            PortDread::PrimeSkeleton* own, std::string* error, bool legs) {
  // Prime spells some of the fingers with a capital, and the shoulder pads' joints differently.
  std::map<std::string, size_t> byName;
  for (size_t i = 0; i < to.joints.size(); ++i) {
    byName.emplace(Lower(to.joints[i].name), i);
  }
  const auto find = [&byName](const std::string& name) {
    const std::string lower = Lower(name);
    // Prime's cutscene and pause skeletons have eyes where its own Samus has hers, inside or before
    // another face: these stay with the head.
    if (lower == "l_eye" || lower == "r_eye") {
      return -1;
    }
    auto it = byName.find(lower);
    if (it == byName.end() && (lower == "l_varia_sdk" || lower == "r_varia_sdk")) {
      it = byName.find(lower.substr(0, 1) + "_varias2_sdk");
    }
    return it != byName.end() ? int(it->second) : -1;
  };
  std::map<uint32_t, size_t> index;
  for (size_t i = 0; i < from.size(); ++i) {
    index[from[i].id] = i;
  }
  if (from.size() != fromHeads.size()) {
    return Fail(error, "skeleton not understood");
  }
  // The models are at the scale of their skeletons.
  float scale = 1.f;
  for (size_t i = 0; i < from.size(); ++i) {
    const int joint = from[i].name == "Skeleton_Root" ? find(from[i].name) : -1;
    if (joint >= 0 && fromHeads[i][2] > 0.5f) {
      scale = to.joints[size_t(joint)].head[2] / fromHeads[i][2];
    }
  }
  // Each joint, or its nearest ancestor Prime has: that joint, and how far it moves.
  struct Move {
    uint32_t joint = 0;
    float turn[9] = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
    float from[3] = {}, to[3] = {};
  };
  // How each joint turns: a limb's from the way to its next joint to Prime's, a hand with its arm.
  std::map<std::string, size_t> fromName;
  for (size_t i = 0; i < from.size(); ++i) {
    fromName.emplace(Lower(from[i].name), i);
  }
  std::vector<int> turned(from.size(), -1); // the joint whose turn this one takes
  std::map<size_t, std::vector<float>> turns;
  static constexpr const char* kLimbs[][3] = {
      {"l_shoulder", "l_elbow", "l_elbow"}, {"l_elbow", "l_wrist", "l_wrist"},   {"r_shoulder", "r_elbow", "r_elbow"},
      {"r_elbow", "r_wrist", "gun_lctr"},   {"r_elbow", "gun_lctr", "gun_lctr"}, {"l_hip", "l_knee", "l_knee"},
      {"l_knee", "l_ankle", "l_ankle"},     {"r_hip", "r_knee", "r_knee"},       {"r_knee", "r_ankle", "r_ankle"},
  };
  for (const auto& limb : kLimbs) {
    const auto start = fromName.find(limb[0]), end = fromName.find(limb[1]);
    const int toStart = find(limb[0]), toEnd = find(limb[2]);
    const bool leg = limb[1][2] == 'k' || limb[1][2] == 'a'; // to a knee or an ankle
    if (own == nullptr || (leg && !legs) || start == fromName.end() || end == fromName.end() || toStart < 0 || toEnd < 0 ||
        turns.count(start->second) != 0) {
      continue;
    }
    float a[3], b[3], lengthA = 0.f, lengthB = 0.f;
    for (size_t k = 0; k < 3; ++k) {
      a[k] = fromHeads[end->second][k] - fromHeads[start->second][k];
      b[k] = to.joints[size_t(toEnd)].head[k] - to.joints[size_t(toStart)].head[k];
      lengthA += a[k] * a[k];
      lengthB += b[k] * b[k];
    }
    if (lengthA < 1e-8f || lengthB < 1e-8f) {
      continue;
    }
    for (int k = 0; k < 3; ++k) {
      a[k] /= std::sqrt(lengthA);
      b[k] /= std::sqrt(lengthB);
    }
    // The shortest turn from a to b.
    const float v[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    const float c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    if (c < -0.9f) {
      return Fail(error, "a limb points the other way");
    }
    const float h = 1.f / (1.f + c);
    turns[start->second] = {c + h * v[0] * v[0],    h * v[0] * v[1] - v[2], h * v[0] * v[2] + v[1],
                            h * v[0] * v[1] + v[2], c + h * v[1] * v[1],    h * v[1] * v[2] - v[0],
                            h * v[0] * v[2] - v[1], h * v[1] * v[2] + v[0], c + h * v[2] * v[2]};
  }
  for (size_t i = 0; i < from.size(); ++i) {
    size_t walk = i;
    for (size_t depth = 0; depth < from.size(); ++depth) {
      const std::string name = Lower(from[walk].name);
      if (turns.count(walk) != 0) {
        turned[i] = int(walk);
        break;
      }
      const auto parent = index.find(from[walk].parent);
      if (parent == index.end() || name == "l_ankle" || name == "r_ankle") {
        break;
      }
      walk = parent->second;
    }
  }
  // On a skeleton of its own the body keeps its proportions: each joint lies as far from its parent
  // as in the model, turned as the parent is.
  std::vector<std::vector<float>> places(from.size());
  if (own != nullptr) {
    const std::function<const std::vector<float>&(size_t, size_t)> place = [&](size_t i, size_t depth) -> const std::vector<float>& {
      std::vector<float>& at = places[i];
      if (!at.empty()) {
        return at;
      }
      const auto parent = index.find(from[i].parent);
      if (parent == index.end() || depth > from.size()) {
        return at = {scale * fromHeads[i][0], scale * fromHeads[i][1], scale * fromHeads[i][2]};
      }
      std::vector<float> out = place(parent->second, depth + 1);
      const float* turn = turned[parent->second] >= 0 ? turns[size_t(turned[parent->second])].data() : nullptr;
      for (size_t k = 0; k < 3; ++k) {
        for (size_t n = 0; n < 3; ++n) {
          const float way = scale * (fromHeads[i][n] - fromHeads[parent->second][n]);
          out[k] += turn != nullptr ? turn[k * 3 + n] * way : k == n ? way : 0.f;
        }
      }
      return at = out;
    };
    for (size_t i = 0; i < from.size(); ++i) {
      place(i, 0);
    }
    // Prime's hips; the feet come down to the floor once the vertices are placed.
    float shift[3] = {};
    const auto root = fromName.find("skeleton_root");
    if (const int toRoot = find("skeleton_root"); root != fromName.end() && toRoot >= 0) {
      for (int k = 0; k < 3; ++k) {
        shift[k] = to.joints[size_t(toRoot)].head[k] - places[root->second][size_t(k)];
      }
    }
    for (auto& at : places) {
      for (size_t k = 0; k < 3; ++k) {
        at[k] += shift[k];
      }
    }
    // Prime's skeleton with those places; the joints it has alone keep their way from their parent.
    *own = to;
    std::vector<bool> placed(to.joints.size(), false);
    for (size_t i = 0; i < from.size(); ++i) {
      if (const int joint = find(from[i].name); joint >= 0) {
        std::copy_n(places[i].begin(), 3, own->joints[size_t(joint)].head);
        placed[size_t(joint)] = true;
      }
    }
    const std::function<void(size_t, size_t)> settle = [&](size_t i, size_t depth) {
      const int parent = placed[i] ? -1 : to.IndexOfId(to.joints[i].parent);
      if (parent >= 0 && depth <= to.joints.size()) {
        settle(size_t(parent), depth + 1);
        for (int k = 0; k < 3; ++k) {
          own->joints[i].head[k] =
              own->joints[size_t(parent)].head[k] + to.joints[i].head[k] - to.joints[size_t(parent)].head[k];
        }
      }
      placed[i] = true;
    };
    for (size_t i = 0; i < to.joints.size(); ++i) {
      settle(i, 0);
    }
  }
  std::map<uint32_t, Move> moves;
  for (size_t i = 0; i < from.size(); ++i) {
    size_t walk = i;
    int joint = find(from[walk].name);
    for (size_t depth = 0; joint < 0 && depth < from.size(); ++depth) {
      const auto parent = index.find(from[walk].parent);
      if (parent == index.end()) {
        break;
      }
      walk = parent->second;
      joint = find(from[walk].name);
    }
    if (joint < 0) {
      continue;
    }
    Move& move = moves[from[i].id];
    move.joint = to.joints[size_t(joint)].id;
    for (int k = 0; k < 3; ++k) {
      move.from[k] = fromHeads[walk][size_t(k)];
      move.to[k] = to.joints[size_t(joint)].head[k];
    }
    if (own != nullptr) {
      std::copy_n(fromHeads[i].begin(), 3, move.from);
      std::copy_n(places[i].begin(), 3, move.to);
    }
    if (turned[i] >= 0) {
      std::copy_n(turns[size_t(turned[i])].begin(), 9, move.turn);
    }
  }
  // Positions are shared only by vertices of the same weights.
  std::vector<int> moved(model.positions.size() / 3, -1);
  for (const Surface& surface : model.surfaces) {
    for (const auto& primitive : surface.primitives) {
      for (const Vertex& vertex : primitive.second) {
        moved[vertex.position] = std::max(moved[vertex.position], vertex.group);
      }
    }
  }
  for (size_t p = 0; p < moved.size(); ++p) {
    if (moved[p] < 0) {
      continue;
    }
    float place[3] = {};
    for (const Weight& weight : model.groups[size_t(moved[p])]) {
      const auto move = moves.find(weight.joint);
      if (move == moves.end()) {
        return Fail(error, "weight on a joint Prime has nothing for");
      }
      for (int k = 0; k < 3; ++k) {
        const Move& m = move->second;
        for (int n = 0; n < 3; ++n) {
          place[k] += weight.weight * m.turn[k * 3 + n] * scale * (model.positions[p * 3 + size_t(n)] - m.from[n]);
        }
        place[k] += weight.weight * m.to[k];
      }
    }
    for (size_t k = 0; k < 3; ++k) {
      model.positions[p * 3 + k] = place[k];
    }
  }
  if (own != nullptr && fromName.count("l_ankle") != 0) {
    float floor = 1e9f;
    for (size_t p = 0; p < moved.size(); ++p) {
      floor = moved[p] >= 0 ? std::min(floor, model.positions[p * 3 + 2]) : floor;
    }
    for (size_t p = 0; p < moved.size(); ++p) {
      model.positions[p * 3 + 2] -= moved[p] >= 0 ? floor : 0.f;
    }
    for (auto& joint : own->joints) {
      joint.head[2] -= floor;
    }
  }
  for (Surface& surface : model.surfaces) {
    for (float& c : surface.centre) {
      c *= scale;
    }
  }
  // Normals turn too, one for each group that uses it.
  if (!turns.empty()) {
    std::map<std::pair<uint32_t, int>, uint32_t> normals;
    std::vector<float> out;
    for (Surface& surface : model.surfaces) {
      for (auto& primitive : surface.primitives) {
        for (Vertex& vertex : primitive.second) {
          const auto [at, fresh] = normals.emplace(std::pair{vertex.normal, vertex.group}, uint32_t(out.size() / 3));
          if (fresh) {
            float n[3] = {};
            for (const Weight& weight : model.groups[size_t(vertex.group)]) {
              for (size_t k = 0; k < 9; ++k) {
                n[k / 3] += weight.weight * moves[weight.joint].turn[k] * model.normals[vertex.normal * 3 + k % 3];
              }
            }
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (const float c : n) {
              out.push_back(length > 1e-6f ? c / length : c);
            }
          }
          vertex.normal = at->second;
        }
      }
    }
    model.normals = std::move(out);
  }
  for (auto& group : model.groups) {
    std::vector<Weight> sums;
    for (const Weight& weight : group) {
      const uint32_t joint = moves[weight.joint].joint;
      const auto same = std::find_if(sums.begin(), sums.end(), [joint](const Weight& w) { return w.joint == joint; });
      if (same == sums.end()) {
        sums.push_back({joint, weight.weight});
      } else {
        same->weight += weight.weight;
      }
    }
    group = std::move(sums);
  }
  return true;
}

bool Write(const Model& model, const std::function<uint32_t(uint64_t id)>& texture, PortEchoesSuits::PrimeCmdl& cmdl,
           std::vector<uint8_t>& cskr, std::string* error) {
  cmdl = {};
  cskr.clear();
  const bool skinned = !model.groups.empty();
  // Prime's skin counts vertices by group, over positions and normals alike: one of each per vertex.
  std::map<std::tuple<int, uint32_t, uint32_t>, uint32_t> vertices;
  for (const Surface& surface : model.surfaces) {
    for (const auto& primitive : surface.primitives) {
      for (const Vertex& v : primitive.second) {
        vertices.emplace(std::make_tuple(v.group, v.position, v.normal), 0);
      }
    }
  }
  if (vertices.empty() || vertices.size() > 0xFFFF || model.uvs.size() / 2 > 0x10000) {
    return Fail(error, "model has no vertices, or too many");
  }
  Bytes positions, normals, uvs;
  float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
  uint32_t next = 0;
  std::vector<std::pair<int, uint32_t>> runs;
  for (auto& [key, index] : vertices) {
    index = next++;
    const auto [group, position, normal] = key;
    if (runs.empty() || runs.back().first != group) {
      runs.emplace_back(group, 0);
    }
    ++runs.back().second;
    for (size_t k = 0; k < 3; ++k) {
      const float value = model.positions[size_t(position) * 3 + k];
      low[k] = std::min(low[k], value);
      high[k] = std::max(high[k], value);
      PutF(positions, value);
      PutF(normals, model.normals[size_t(normal) * 3 + k]);
    }
  }
  for (const float uv : model.uvs) {
    PutF(uvs, uv);
  }
  if (skinned) {
    // The arrays are padded to 32 bytes: eight whole entries fill three times that, so the last
    // group covers the padding.
    while (next % 8 != 0) {
      for (int k = 0; k < 3; ++k) {
        PutF(positions, 0.f);
        PutF(normals, 0.f);
      }
      ++next;
      ++runs.back().second;
    }
    Put32(cskr, uint32_t(runs.size()));
    for (const auto& [group, count] : runs) {
      const auto& weights = model.groups[size_t(group)];
      Put32(cskr, uint32_t(weights.size()));
      for (const Weight& weight : weights) {
        Put32(cskr, weight.joint);
        PutF(cskr, weight.weight);
      }
      Put32(cskr, count);
    }
    for (int i = 0; i < 2; ++i) {
      Put32(cskr, 0xFFFFFFFF);
      Put32(cskr, next);
    }
  }
  Bytes colours(32, 0);
  for (Bytes* array : {&positions, &normals, &colours, &uvs}) {
    Pad32(*array);
    cmdl.arrays.push_back(std::move(*array));
  }

  for (const auto& set : model.sets) {
    std::vector<uint64_t> textures;
    const auto index = [&textures](uint64_t id) {
      const auto at = std::find(textures.begin(), textures.end(), id);
      const uint32_t found = uint32_t(at - textures.begin());
      if (at == textures.end()) {
        textures.push_back(id);
      }
      return found;
    };
    std::vector<Bytes> materials;
    for (const Material& material : set) {
      // No surface uses one without a texture (ParseModel); any does to keep the numbering.
      Material drawn = material;
      if (drawn.color == 0 && drawn.glow == 0) {
        drawn = set.front();
      }
      if (drawn.color == 0 && drawn.glow == 0) {
        return Fail(error, "material without a texture");
      }
      materials.push_back(MaterialBytes(drawn, index));
    }
    Bytes out;
    Put32(out, uint32_t(textures.size()));
    for (const uint64_t id : textures) {
      Put32(out, texture(id));
    }
    Put32(out, uint32_t(materials.size()));
    uint32_t end = 0;
    for (const Bytes& material : materials) {
      end += uint32_t(material.size());
      Put32(out, end);
    }
    for (const Bytes& material : materials) {
      out.insert(out.end(), material.begin(), material.end());
    }
    Pad32(out);
    cmdl.materialSets.push_back(std::move(out));
  }

  for (const Surface& surface : model.surfaces) {
    Bytes list;
    for (const auto& [op, primitive] : surface.primitives) {
      list.push_back(op);
      Put16(list, uint32_t(primitive.size()));
      for (const Vertex& v : primitive) {
        const uint32_t vertex = vertices[std::make_tuple(v.group, v.position, v.normal)];
        Put16(list, vertex);
        Put16(list, vertex);
        Put16(list, v.uv);
      }
    }
    list.push_back(0);
    Pad32(list);
    Bytes out;
    for (const float c : surface.centre) {
      PutF(out, c);
    }
    Put32(out, surface.material);
    Put32(out, 0x80000000u | uint32_t(list.size()));
    Put32(out, 0);
    Put32(out, 0);
    Put32(out, 0); // no extra data
    PutF(out, 0.f);
    PutF(out, 0.f);
    PutF(out, 1.f); // the reflection plane's normal
    Pad32(out);
    out.insert(out.end(), list.begin(), list.end());
    cmdl.surfaces.push_back(std::move(out));
  }

  Put32(cmdl.header, 0xDEADBABE);
  Put32(cmdl.header, 2);
  Put32(cmdl.header, skinned ? 1 : 0);
  for (const float v : low) {
    PutF(cmdl.header, v);
  }
  for (const float v : high) {
    PutF(cmdl.header, v);
  }
  Put32(cmdl.header, uint32_t(cmdl.materialSets.size() + cmdl.arrays.size() + 1 + cmdl.surfaces.size()));
  Put32(cmdl.header, uint32_t(cmdl.materialSets.size()));
  return true;
}

namespace {
// A CMPR texture's top image as RGBA.
bool Unpack(const Bytes& texture, uint32_t& width, uint32_t& height, Bytes& rgba) {
  Reader r{texture.data(), texture.size()};
  width = r.U16(4);
  height = r.U16(6);
  if (r.U32(0) != 10 || width == 0 || height == 0 || width % 8 != 0 || height % 8 != 0 ||
      !r.Has(12, size_t(width) * height / 2)) {
    return false;
  }
  rgba.assign(size_t(width) * height * 4, 0);
  size_t at = 12;
  for (uint32_t block = 0; block < width * height / 16; ++block, at += 8) {
    // Blocks of 4x4 in twos, those in rows of 8x8.
    const uint32_t group = block / 4;
    const uint32_t left = group % (width / 8) * 8 + block % 2 * 4, top = group / (width / 8) * 8 + block / 2 % 2 * 4;
    const uint32_t ends[2] = {r.U16(at), r.U16(at + 2)};
    int palette[4][4] = {};
    for (int e = 0; e < 2; ++e) {
      palette[e][0] = int((ends[e] >> 11) * 255 / 31);
      palette[e][1] = int((ends[e] >> 5 & 63) * 255 / 63);
      palette[e][2] = int((ends[e] & 31) * 255 / 31);
      palette[e][3] = 255;
    }
    for (int k = 0; k < 4; ++k) {
      const int a = palette[0][k], b = palette[1][k];
      palette[2][k] = ends[0] > ends[1] ? (2 * a + b) / 3 : (a + b) / 2;
      palette[3][k] = ends[0] > ends[1] ? (a + 2 * b) / 3 : 0;
    }
    const uint32_t bits = r.U32(at + 4);
    for (uint32_t i = 0; i < 16; ++i) {
      uint8_t* pixel = &rgba[((top + i / 4) * size_t(width) + left + i % 4) * 4];
      for (int k = 0; k < 4; ++k) {
        pixel[k] = uint8_t(palette[bits >> (30 - 2 * i) & 3][k]);
      }
    }
  }
  return true;
}
} // namespace

bool Cutout(const std::vector<uint8_t>& color, const std::vector<uint8_t>& cutout, std::vector<uint8_t>& out) {
  uint32_t width, height, cutWidth, cutHeight;
  Bytes image, clear;
  if (!Unpack(color, width, height, image) || !Unpack(cutout, cutWidth, cutHeight, clear)) {
    return false;
  }
  for (uint32_t y = 0; y < height; ++y) {
    for (uint32_t x = 0; x < width; ++x) {
      const uint8_t* c = &clear[(size_t(y * cutHeight / height) * cutWidth + x * cutWidth / width) * 4];
      image[(size_t(y) * width + x) * 4 + 3] = uint8_t(255 - (c[0] + c[1] + c[2]) / 3);
    }
  }
  out.clear();
  Put32(out, 8); // RGB5A3 (CTexture's kTF_RGB5A3, not GX's 5: a 5 is C8, whose palette is read next)
  Put16(out, width);
  Put16(out, height);
  Put32(out, 0);
  uint32_t levels = 0;
  for (;;) {
    ++levels;
    for (uint32_t top = 0; top < height; top += 4) {
      for (uint32_t left = 0; left < width; left += 4) {
        for (uint32_t i = 0; i < 16; ++i) {
          const uint8_t* p = &image[((top + i / 4) * size_t(width) + left + i % 4) * 4];
          Put16(out, p[3] >= 0xE0 ? 0x8000u | uint32_t(p[0] >> 3) << 10 | uint32_t(p[1] >> 3) << 5 | uint32_t(p[2] >> 3)
                                  : uint32_t(p[3] >> 5) << 12 | uint32_t(p[0] >> 4) << 8 | uint32_t(p[1] >> 4) << 4 |
                                        uint32_t(p[2] >> 4));
        }
      }
    }
    if (width < 16 || height < 16) {
      break;
    }
    Bytes half(size_t(width / 2) * (height / 2) * 4);
    for (uint32_t y = 0; y < height / 2; ++y) {
      for (uint32_t x = 0; x < width / 2; ++x) {
        for (uint32_t k = 0; k < 4; ++k) {
          const size_t p = (size_t(y) * 2 * width + x * 2) * 4 + k;
          half[(size_t(y) * (width / 2) + x) * 4 + k] =
              uint8_t((image[p] + image[p + 4] + image[p + width * 4] + image[p + width * 4 + 4]) / 4);
        }
      }
    }
    image = std::move(half);
    width /= 2;
    height /= 2;
  }
  Set32(out, 8, levels);
  return true;
}

namespace {
// The Federation weapon's vertices: its barrel along +Y and its tip at LBEAM, or, in the hand, along
// +X from the elbow's side of GUN_LCTR.
void LayWeapon(Model& model, bool hand) {
  // The shortest turn from the barrel's way to +Y.
  const float length = std::sqrt(kWeaponWay[0] * kWeaponWay[0] + kWeaponWay[1] * kWeaponWay[1] + kWeaponWay[2] * kWeaponWay[2]);
  const float x = kWeaponWay[0] / length, y = kWeaponWay[1] / length, z = kWeaponWay[2] / length;
  const float h = 1.f / (1.f + y);
  const float turn[9] = {1.f - h * x * x, -x, -h * x * z, x, y, z, -h * x * z, -z, 1.f - h * z * z};
  const auto rotate = [&turn](float* v) {
    const float in[3] = {v[0], v[1], v[2]};
    for (int k = 0; k < 3; ++k) {
      v[k] = turn[k * 3] * in[0] + turn[k * 3 + 1] * in[1] + turn[k * 3 + 2] * in[2];
    }
  };
  float low = 1e9f, high = -1e9f;
  for (size_t i = 0; i + 2 < model.positions.size(); i += 3) {
    rotate(&model.positions[i]);
    for (size_t k = 0; k < 3; ++k) {
      model.positions[i + k] *= kWeaponScale;
    }
    low = std::min(low, model.positions[i + 1]);
    high = std::max(high, model.positions[i + 1]);
  }
  for (size_t i = 0; i + 2 < model.normals.size(); i += 3) {
    rotate(&model.normals[i]);
  }
  // The middle of the muzzle's end on the axis.
  float ends[4] = {1e9f, -1e9f, 1e9f, -1e9f};
  for (size_t i = 0; i + 2 < model.positions.size(); i += 3) {
    if (model.positions[i + 1] > high - 0.12f * (high - low)) {
      ends[0] = std::min(ends[0], model.positions[i]);
      ends[1] = std::max(ends[1], model.positions[i]);
      ends[2] = std::min(ends[2], model.positions[i + 2]);
      ends[3] = std::max(ends[3], model.positions[i + 2]);
    }
  }
  const float shift[3] = {-(ends[0] + ends[1]) / 2.f, hand ? kWeaponBack - low : kWeaponTip - high,
                          -(ends[2] + ends[3]) / 2.f};
  const auto turnHand = [hand](float* v) {
    if (hand) {
      const float across = v[0];
      v[0] = v[1];
      v[1] = -across;
    }
  };
  for (size_t i = 0; i + 2 < model.positions.size(); i += 3) {
    for (size_t k = 0; k < 3; ++k) {
      model.positions[i + k] += shift[k];
    }
    turnHand(&model.positions[i]);
  }
  for (size_t i = 0; i + 2 < model.normals.size(); i += 3) {
    turnHand(&model.normals[i]);
  }
  for (Surface& surface : model.surfaces) {
    rotate(surface.centre);
    for (size_t k = 0; k < 3; ++k) {
      surface.centre[k] = surface.centre[k] * kWeaponScale + shift[k];
    }
    turnHand(surface.centre);
  }
}
} // namespace

namespace {
// `model` moved by `by`, its box too; the end of it along X.
float Shift(PortEchoesSuits::PrimeCmdl& model, const float (&by)[3]) {
  const auto add = [](Bytes& out, size_t at, float by_) {
    Reader r{out.data(), out.size()};
    const float value = r.F32(at) + by_;
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    Set32(out, at, bits);
    return value;
  };
  float end = 0.f;
  for (size_t k = 0; k < 3; ++k) {
    for (size_t at = k * 4; at + 4 <= model.arrays[0].size() / 12 * 12; at += 12) {
      add(model.arrays[0], at, by[k]);
    }
    add(model.header, 12 + k * 4, by[k]);
    const float high = add(model.header, 24 + k * 4, by[k]);
    end = k == 0 ? high : end;
    for (Bytes& surface : model.surfaces) {
      add(surface, k * 4, by[k]);
    }
  }
  return end;
}

// Zero Suit Samus' right hand closed on a grip, before Prime's skeleton takes its joints away: the arm
// lies along +X with its palm down, so the fingers curl down and back, and the forearm turns until the
// thumb is up.
bool GripPose(Model& model, const std::vector<PortEchoesSuits::EchoesJoint>& joints,
              const std::vector<std::vector<float>>& heads, std::string* error) {
  struct Turn {
    const char* joint;
    int axis;
    float degrees;
  };
  static constexpr Turn kTurns[] = {
      {"R_index_1", 1, 38.f},  {"R_index_2", 1, 52.f},  {"R_index_3", 1, 25.f},  {"R_middle_1", 1, 72.f},
      {"R_middle_2", 1, 88.f}, {"R_middle_3", 1, 50.f}, {"R_ring_1", 1, 76.f},   {"R_ring_2", 1, 90.f},
      {"R_ring_3", 1, 50.f},   {"R_pinky_1", 1, 80.f},  {"R_pinky_2", 1, 90.f},  {"R_pinky_3", 1, 50.f},
      {"R_thumb_1", 0, -55.f}, {"R_thumb_2", 2, -20.f}, {"R_thumb_3", 2, -15.f},
  };
  // Round an axis through `at`.
  const auto rotate = [](float* p, const float* at, int axis, float radians) {
    const size_t a = size_t(axis + 1) % 3, b = size_t(axis + 2) % 3;
    const float x = p[a] - at[a], y = p[b] - at[b], c = std::cos(radians), s = std::sin(radians);
    p[a] = at[a] + x * c - y * s;
    p[b] = at[b] + x * s + y * c;
  };
  constexpr float kRadians = 3.14159265f / 180.f, kNone[3] = {};
  std::map<uint32_t, size_t> index;
  int elbow = -1, wrist = -1;
  for (size_t i = 0; i < joints.size(); ++i) {
    index[joints[i].id] = i;
    elbow = joints[i].name == "R_elbow" ? int(i) : elbow;
    wrist = joints[i].name == "R_wrist" ? int(i) : wrist;
  }
  if (elbow < 0 || wrist < 0 || heads.size() != joints.size()) {
    return Fail(error, "no right hand");
  }
  const std::vector<float>&from = heads[size_t(elbow)], &to = heads[size_t(wrist)];
  // What a joint of the arm does to a point (or, with `way`, a direction): its own turn, then those
  // above. Whether it is one of the arm's.
  const auto pose = [&](uint32_t joint, float* p, bool way) {
    for (size_t depth = 0; depth < joints.size() && index.count(joint) != 0; ++depth) {
      const size_t i = index[joint];
      for (const Turn& turn : kTurns) {
        if (joints[i].name == turn.joint) {
          rotate(p, way ? kNone : heads[i].data(), turn.axis, turn.degrees * kRadians);
        }
      }
      if (int(i) == elbow) {
        return true;
      }
      joint = joints[i].parent;
    }
    return false;
  };
  std::vector<bool> moved(model.positions.size() / 3, false), turned(model.normals.size() / 3, false);
  const std::vector<float> positions = model.positions, normals = model.normals;
  for (const Surface& surface : model.surfaces) {
    for (const auto& [op, vertices] : surface.primitives) {
      for (const Vertex& vertex : vertices) {
        if (vertex.group < 0 || size_t(vertex.group) >= model.groups.size() || vertex.position >= moved.size() ||
            vertex.normal >= turned.size()) {
          return Fail(error, "skin not understood");
        }
        const float* const p = &positions[size_t(vertex.position) * 3];
        const float* const n = &normals[size_t(vertex.normal) * 3];
        // The forearm twists on its way to the wrist, as a real one does.
        const float along = std::clamp((p[0] - from[0]) / (to[0] - from[0]), 0.f, 1.f);
        const float twist = 90.f * kRadians * along * along * (3.f - 2.f * along);
        const float middle[3] = {0.f, from[1] + (to[1] - from[1]) * along, from[2] + (to[2] - from[2]) * along};
        float place[3] = {}, way[3] = {};
        bool any = false;
        for (const Weight& weight : model.groups[size_t(vertex.group)]) {
          float point[3] = {p[0], p[1], p[2]}, normal[3] = {n[0], n[1], n[2]};
          if (pose(weight.joint, point, false)) {
            pose(weight.joint, normal, true);
            rotate(point, middle, 0, twist);
            rotate(normal, kNone, 0, twist);
            any = true;
          }
          for (int k = 0; k < 3; ++k) {
            place[k] += point[k] * weight.weight;
            way[k] += normal[k] * weight.weight;
          }
        }
        if (!any) {
          continue;
        }
        const float length = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        for (size_t k = 0; k < 3; ++k) {
          if (!moved[vertex.position]) {
            model.positions[size_t(vertex.position) * 3 + k] = place[k];
          }
          if (!turned[vertex.normal] && length > 1e-4f) {
            model.normals[size_t(vertex.normal) * 3 + k] = way[k] / length;
          }
        }
        moved[vertex.position] = true;
        turned[vertex.normal] = true;
      }
    }
  }
  return true;
}
} // namespace

namespace {
bool SplitCmdl(const Bytes& in, PortEchoesSuits::PrimeCmdl& out, std::string* error);
// The two ways Zero Suit Samus is in a body and in first person: `arms` has a pistol or the port's sidearm.
bool ArmZeroSuit(const PortCharacterArms::Io& arms, uint32_t skeleton, PortCharacterArms::Body body, std::string* error) {
  const uint32_t modelId = CharacterId(kZeroSuit, skeleton), skinId = CharacterSkinId(kZeroSuit, skeleton);
  Bytes primeBones, cinf;
  return (skeleton != kSkeletons[0] ||
          PortCharacterArms::WriteArms(arms, modelId, body, PortCharacterArms::kGun_Pistol, error)) &&
         PortCharacterArms::AttachPistol(arms, body, error) &&
         (arms.retail(kCINF, skeleton, primeBones) || Fail(error, "Prime's skeleton is missing")) &&
         PortDread::PatchCinfHeads(primeBones.data(), primeBones.size(), body.own, cinf, error) &&
         ((arms.write(Hex8(modelId) + ".CMDL", PortEchoesSuits::WriteCmdl(body.cmdl)) &&
           arms.write(Hex8(skinId) + ".CSKR", body.cskr) && arms.write(Hex8(SkeletonId(modelId)) + ".CINF", cinf)) ||
          Fail(error, "could not write it"));
}
// Without either, for WithOtherMPistol to start from.
std::string Unarmed(uint32_t skeleton, const char* extension) {
  return "." + Hex8(CharacterId(kZeroSuit, skeleton)) + ".unarmed." + extension;
}
} // namespace

bool Import(const Io& io, Result& result, std::string& error) {
  std::map<uint64_t, uint32_t> textures;
  std::set<uint32_t> taken;
  const auto texture = [&](uint64_t id) {
    const auto known = textures.find(id);
    if (known != textures.end()) {
      return known->second;
    }
    uint32_t own = uint32_t(id >> 32) ^ uint32_t(id) ^ 0x4D503300; // "MP3"
    while (own == 0 || own == 0xFFFFFFFF || io.retailId(own) || !taken.insert(own).second) {
      ++own;
    }
    return textures[id] = own;
  };
  const auto read = [&](uint32_t type, uint64_t id, const char* what, Bytes& out) {
    if (io.prime3(type, id, out)) {
      return true;
    }
    error = "The disc has no " + std::string(what) + " (" + Hex16(id) + "): is it Metroid Prime 3 (USA) or Trilogy?";
    return false;
  };
  const auto retail = [&](uint32_t type, uint32_t id, Bytes& out) {
    if (io.retail(type, id, out)) {
      return true;
    }
    error = "Prime's " + Hex8(id) + " is missing.";
    return false;
  };
  const auto write = [&](uint32_t id, const char* type, const Bytes& data) {
    if (io.write(Hex8(id) + "." + type, data)) {
      return true;
    }
    error = "Could not write " + Hex8(id) + "." + type + ".";
    return false;
  };
  // Colours with a cutout, under ids of their own.
  std::map<uint64_t, std::pair<uint64_t, uint64_t>> cutouts;
  const size_t total = std::size(kTargets) + std::size(kPeople) + std::size(kBalls) + 2;
  size_t done = 0;
  const auto step = [&] {
    if (io.cancelled && io.cancelled()) {
      error = "Cancelled.";
      return false;
    }
    if (io.progress) {
      io.progress(done, total);
    }
    ++done;
    return true;
  };
  const auto log = [&](const std::string& line) {
    if (io.log) {
      io.log("prime3: " + line);
    }
  };
  // A skinned model of the disc on a skeleton of Prime's, as Prime's files, and the skeleton of its
  // own that a whole body has. A person's hair is cut out; the suits only have a visor to see through.
  const auto convert = [&](const char* what, uint64_t cmdl, uint64_t cskr, uint64_t cinf, uint32_t toCinf,
                           PortEchoesSuits::PrimeCmdl& outCmdl, Bytes& outCskr, Bytes* outCinf, bool person = false) {
    Bytes model, skin, bones, primeBones;
    std::vector<PortEchoesSuits::EchoesJoint> joints;
    std::vector<std::vector<float>> heads;
    PortDread::PrimeSkeleton prime, own;
    Model parsed;
    std::string why;
    if (!read(kCMDL, cmdl, what, model) || !read(kCSKR, cskr, what, skin) || !read(kCINF, cinf, what, bones) ||
        !retail(kCINF, toCinf, primeBones)) {
      return false;
    }
    if (!PortEchoesSuits::ParseCinf(bones.data(), bones.size(), joints, &why) || !ParseHeads(bones, heads) ||
        !PortDread::ParseCinf(primeBones.data(), primeBones.size(), prime, &why) ||
        !ParseModel(model, skin, parsed, &why) || (cmdl == kPeople[1].cmdl && !GripPose(parsed, joints, heads, &why)) ||
        !Reskin(parsed, joints, heads, prime, outCinf != nullptr ? &own : nullptr, &why) ||
        (outCinf != nullptr &&
         !PortDread::PatchCinfHeads(primeBones.data(), primeBones.size(), own, *outCinf, &why))) {
      error = std::string(what) + ": " + why;
      return false;
    }
    for (auto& set : parsed.sets) {
      for (Material& material : set) {
        if (material.cutout == 0 || material.color == 0) {
          material.cutout = 0;
        } else if (person) {
          const uint64_t both = material.color ^ (material.cutout << 1 | material.cutout >> 63);
          cutouts[both] = {material.color, material.cutout};
          material.color = both;
        } else {
          material.opacity = std::min(material.opacity, 112);
        }
      }
    }
    if (!Write(parsed, texture, outCmdl, outCskr, &why)) {
      error = std::string(what) + ": " + why;
      return false;
    }
    log(std::string(what) + ": " + std::to_string(outCmdl.arrays[0].size() / 12) + " vertices, " +
        std::to_string(outCmdl.surfaces.size()) + " surfaces");
    return true;
  };

  for (const Target& target : kTargets) {
    PortEchoesSuits::PrimeCmdl cmdl;
    Bytes cskr, cinf;
    if (!step() || !convert(target.what, target.cmdl, target.cskr, target.cinf, target.toCinf, cmdl, cskr,
                            target.arm ? nullptr : &cinf)) {
      return false;
    }
    if (!target.arm && !write(SkeletonId(target.toCmdl), "CINF", cinf)) {
      return false;
    }
    const Bytes model = PortEchoesSuits::WriteCmdl(cmdl);
    if (!write(target.toCmdl, "CMDL", model) || !write(target.toCskr, "CSKR", cskr)) {
      return false;
    }
    // The same bodies under a second id, as the other suit imports write them.
    for (const auto& copy : PortEchoesSuits::kCopies) {
      if ((copy.from == target.toCmdl &&
           (!write(copy.to, "CMDL", model) || !write(SkeletonId(copy.to), "CINF", cinf))) ||
          (copy.from == target.toCskr && !write(copy.to, "CSKR", cskr))) {
        return false;
      }
    }
    ++(target.arm ? result.arms : result.bodies);
  }

  // What the arms' conversion reads and writes.
  PortCharacterArms::Io arms;
  arms.retail = io.retail;
  arms.write = io.write;
  arms.picture = [&](uint32_t own, Bytes& out) {
    for (const auto& [id, mine] : textures) {
      if (mine != own) {
        continue;
      }
      const auto cutout = cutouts.find(id);
      Bytes color, clear;
      return cutout == cutouts.end() ? io.prime3(kTXTR, id, out)
                                     : io.prime3(kTXTR, cutout->second.first, color) &&
                                           io.prime3(kTXTR, cutout->second.second, clear) && Cutout(color, clear, out);
    }
    return false;
  };
  // The Federation's arm weapon as they wear it: a sleeve with the forearm in it.
  PortEchoesSuits::PrimeCmdl worn;
  {
    Bytes data, none;
    Model parsed;
    std::string why;
    if (!read(kCMDL, kWeapon, "Federation weapon", data)) {
      return false;
    }
    if (!ParseModel(data, {}, parsed, &why)) {
      error = "Federation weapon: " + why;
      return false;
    }
    LayWeapon(parsed, true);
    parsed.sets.resize(1);
    if (!Write(parsed, texture, worn, none, &why)) {
      error = "Federation weapon: " + why;
      return false;
    }
  }
  for (int person = 0; person < kCharacterCount; ++person) {
    if (!step()) {
      return false;
    }
    for (const uint32_t skeleton : kSkeletons) {
      const uint32_t modelId = CharacterId(person, skeleton), skinId = CharacterSkinId(person, skeleton);
      PortEchoesSuits::PrimeCmdl cmdl;
      Bytes cskr, cinf;
      if (!convert(kCharacters[person], kPeople[person].cmdl, kPeople[person].cskr, kPeople[person].cinf, skeleton, cmdl,
                   cskr, &cinf, true)) {
        return false;
      }
      if (io.retailId(modelId) || io.retailId(skinId) || io.retailId(SkeletonId(modelId))) {
        error = std::string(kCharacters[person]) + ": an output id is a Prime resource.";
        return false;
      }
      PortCharacterArms::Body body{std::move(cmdl), std::move(cskr), {}};
      std::string why;
      if (!PortDread::ParseCinf(cinf.data(), cinf.size(), body.own, &why)) {
        error = std::string(kCharacters[person]) + ": " + why;
        return false;
      }
      if (person == kZeroSuit) {
        if (!io.write(Unarmed(skeleton, "CMDL"), PortEchoesSuits::WriteCmdl(body.cmdl)) ||
            !io.write(Unarmed(skeleton, "CSKR"), body.cskr) || !io.write(Unarmed(skeleton, "CINF"), cinf) ||
            !ArmZeroSuit(arms, skeleton, std::move(body), &why)) {
          error = std::string(kCharacters[person]) + ": " + (why.empty() ? "could not write it" : why);
          return false;
        }
        continue;
      }
      // Its arms in first person: the Federation's weapon for those who carry it, and what the others
      // have in their own.
      const bool wears = person >= 2 && person <= 5;
      const auto gun = wears ? PortCharacterArms::kGun_None : PortCharacterArms::kGun_Own;
      if (skeleton == kSkeletons[0] && !PortCharacterArms::WriteArms(arms, modelId, body, gun, &why)) {
        error = std::string(kCharacters[person]) + ", arms: " + why;
        return false;
      }
      // The same weapon is part of the body, for every way it is drawn in.
      bool made = true;
      if (wears) {
        const int locator = body.own.Find("GUN_LCTR"), elbow = body.own.Find("R_elbow");
        made = locator >= 0 && elbow >= 0;
        if (made) {
          const float* const at = body.own.joints[size_t(locator)].head;
          const float place[3] = {at[0], at[1], at[2]};
          PortEchoesSuits::PrimeCmdl sleeve = worn;
          const float end = Shift(sleeve, place);
          const float muzzle[3] = {end, place[1], place[2]};
          made = PortCharacterArms::Trim(body, place[0] - body.own.joints[size_t(elbow)].head[0] + 0.03f, &why) &&
                 PortCharacterArms::Attach(body, std::move(sleeve), muzzle, &why);
        }
      }
      if (made && wears) {
        Bytes primeBones;
        made = retail(kCINF, skeleton, primeBones) &&
               PortDread::PatchCinfHeads(primeBones.data(), primeBones.size(), body.own, cinf, &why);
      }
      if (!made) {
        error = std::string(kCharacters[person]) + ", weapon: " + why;
        return false;
      }
      if (!write(modelId, "CMDL", PortEchoesSuits::WriteCmdl(body.cmdl)) || !write(skinId, "CSKR", body.cskr) ||
          !write(SkeletonId(modelId), "CINF", cinf)) {
        return false;
      }
    }
    ++result.characters;
  }

  for (const Ball& ball : kBalls) {
    Bytes data, none;
    Model parsed;
    PortEchoesSuits::PrimeCmdl plain;
    std::string why;
    if (!step() || !read(kCMDL, ball.cmdl, ball.what, data)) {
      return false;
    }
    if (!ParseModel(data, {}, parsed, &why)) {
      error = std::string(ball.what) + ": " + why;
      return false;
    }
    parsed.sets.resize(1); // the others are the multiplayer colours
    if (!Write(parsed, texture, plain, none, &why)) {
      error = std::string(ball.what) + ": " + why;
      return false;
    }
    const Bytes low = PortEchoesSuits::WriteCmdl(plain);
    for (const auto& target : PortDreadSamus::kBallTargets) {
      if (target.suit != ball.suit) {
        continue;
      }
      // Prime's ball character, its first model and skin after the name from byte 14.
      Bytes ancs, retailSkin, cskr;
      if (!retail(kANCS, target.ancs, ancs)) {
        return false;
      }
      size_t at = 14;
      while (at < ancs.size() && ancs[at] != 0) {
        ++at;
      }
      ++at;
      Reader a{ancs.data(), ancs.size()};
      const uint32_t skin = a.U32(at + 4);
      if (a.bad || a.U32(at) != target.cmdl || !retail(kCSKR, skin, retailSkin)) {
        error = "Prime's ball " + Hex8(target.ancs) + " is not the one this importer knows.";
        return false;
      }
      const uint32_t modelId = PortModelVariant::Id(target.cmdl, ball.suit);
      const uint32_t skinId = PortModelVariant::Id(skin, ball.suit);
      const uint32_t ancsId = PortModelVariant::Id(target.ancs, ball.suit);
      const uint32_t lowId = PortModelVariant::Id(target.low, ball.suit);
      for (const uint32_t id : {modelId, skinId, ancsId, lowId}) {
        if (io.retailId(id)) {
          error = std::string(ball.what) + ": output id " + Hex8(id) + " is a Prime resource.";
          return false;
        }
      }
      PortEchoesSuits::PrimeCmdl model = plain;
      uint32_t joint = 0;
      if (!PortEchoesSuits::MainJoint(retailSkin, joint, &why) ||
          !PortEchoesSuits::RigidSkin(model, joint, cskr, &why)) {
        error = std::string(ball.what) + ": " + why;
        return false;
      }
      Set32(ancs, at, modelId);
      Set32(ancs, at + 4, skinId);
      if (!write(modelId, "CMDL", PortEchoesSuits::WriteCmdl(model)) || !write(skinId, "CSKR", cskr) ||
          !write(lowId, "CMDL", low) || !write(ancsId, "ANCS", ancs)) {
        return false;
      }
      ++result.balls;
    }
  }

  // The arm cannon, under the ids the Echoes one has (PortEchoesSuits::Cannon); its hologram stays
  // Prime's. Corruption's gun has five looks, as Prime has five beams.
  if (!step()) {
    return false;
  }
  {
    const auto& gun = PortEchoesSuits::kGuns[0];
    const auto& hologram = PortEchoesSuits::kGuns[1];
    PortEchoesSuits::PrimeCmdl cmdl;
    Bytes cskr, holoCmdl, holoCskr;
    if (!convert("arm cannon", kGun, kGunSkin, kGunCinf3, PortEchoesSuits::kGunCinf, cmdl, cskr, nullptr) ||
        !retail(kCMDL, hologram.cmdl, holoCmdl) || !retail(kCSKR, hologram.cskr, holoCskr)) {
      return false;
    }
    if (cmdl.materialSets.size() != std::size(PortEchoesSuits::kBeamAncs)) {
      error = "The arm cannon has " + std::to_string(cmdl.materialSets.size()) + " looks, not five.";
      return false;
    }
    // Its looks are yellow, red, green, blue and the last: each Prime beam takes the nearest its own.
    static constexpr size_t kLooks[] = {0, 3, 2, 1, 4};
    auto looks = cmdl.materialSets;
    for (size_t i = 0; i < std::size(kLooks); ++i) {
      looks[i] = cmdl.materialSets[kLooks[i]];
    }
    cmdl.materialSets = std::move(looks);
    if (!write(PortEchoesSuits::Cannon(gun.cmdl), "CMDL", PortEchoesSuits::WriteCmdl(cmdl)) ||
        !write(PortEchoesSuits::Cannon(gun.cskr), "CSKR", cskr) ||
        !write(PortEchoesSuits::Cannon(hologram.cmdl), "CMDL", holoCmdl) ||
        !write(PortEchoesSuits::Cannon(hologram.cskr), "CSKR", holoCskr)) {
      return false;
    }
    for (const uint32_t id : PortEchoesSuits::kBeamAncs) {
      Bytes ancs;
      std::string why;
      if (!retail(kANCS, id, ancs)) {
        return false;
      }
      if (!PortEchoesSuits::PatchGunAncs(ancs, &why)) {
        error = "Prime's gun " + Hex8(id) + ": " + why;
        return false;
      }
      if (!write(PortEchoesSuits::Cannon(id), "ANCS", ancs)) {
        return false;
      }
      ++result.guns;
    }
  }

  // The Federation's weapon, its lights in each beam's colour.
  {
    Bytes data, none, retailSkin, cskr;
    Model parsed;
    std::string why;
    if (!read(kCMDL, kWeapon, "Federation weapon", data) || !retail(kCSKR, PortEchoesSuits::kGuns[0].cskr, retailSkin)) {
      return false;
    }
    PortEchoesSuits::PrimeCmdl cmdl;
    uint32_t joint = 0;
    bool made = ParseModel(data, {}, parsed, &why);
    if (made) {
      LayWeapon(parsed, false);
      parsed.sets.resize(1);
      made = Write(parsed, texture, cmdl, none, &why) &&
             PortEchoesSuits::MainJoint(retailSkin, joint, &why) &&
             PortCharacterArms::BeamSets(arms, cmdl, true, &why) &&
             PortEchoesSuits::RigidSkin(cmdl, joint, cskr, &why);
    }
    if (!made) {
      error = "Federation weapon: " + why;
      return false;
    }
    const auto& gun = PortEchoesSuits::kGuns[0];
    if (!write(Weapon(gun.cmdl), "CMDL", PortEchoesSuits::WriteCmdl(cmdl)) || !write(Weapon(gun.cskr), "CSKR", cskr)) {
      return false;
    }
    for (const uint32_t id : PortEchoesSuits::kBeamAncs) {
      Bytes ancs;
      if (!retail(kANCS, id, ancs)) {
        return false;
      }
      if (!PortCharacterArms::PatchGun(ancs, Weapon(gun.cmdl), Weapon(gun.cskr), &why)) {
        error = "Prime's gun " + Hex8(id) + ": " + why;
        return false;
      }
      if (!write(Weapon(id), "ANCS", ancs)) {
        return false;
      }
    }
  }

  if (!step()) {
    return false;
  }
  for (const auto& [id, own] : textures) {
    Bytes data;
    const auto cutout = cutouts.find(id);
    if (cutout != cutouts.end()) {
      Bytes color, clear;
      if (!read(kTXTR, cutout->second.first, "texture", color) || !read(kTXTR, cutout->second.second, "texture", clear)) {
        return false;
      }
      if (!Cutout(color, clear, data)) {
        error = "Texture " + Hex16(cutout->second.first) + " is not of a known format.";
        return false;
      }
    } else if (!read(kTXTR, id, "texture", data)) {
      return false;
    }
    if (!write(own, "TXTR", data)) {
      return false;
    }
    ++result.textures;
  }
  if (io.progress) {
    io.progress(total, total);
  }
  return true;
}

namespace {
struct Pirate {
  uint32_t cmdl, cskr;
  uint32_t cinf = 0x0C9669BC;
};
constexpr uint32_t kFlyingBones = 0x75296FF8;
// By form, from PortPrimePirates' 1 and PortEchoesSuits::kFirstPirate on; most share a skeleton.
constexpr Pirate kPrimePirates[] = {
    {0x7B3904EB, 0x1016AB3D}, {0xF8691B86, 0x9346B450}, {0x45E6DE5B, 0x2EC9718D},
    {0x5EB5ADFA, 0x359A022C}, {0x202AC74C, 0x4B05689A}, {0x5D2E422C, 0x3601EDFA},
    {0x0AF13E64, 0x61DE91B2, kFlyingBones}, {0x392A6CF7, 0x5205C321, kFlyingBones},
    {0x45E6DE5B, 0x2EC9718D},
};
static_assert(std::size(kPrimePirates) + 1 == size_t(PortPrimePirates::kFormCount));
constexpr Pirate kEchoesPirates[] = {
    {0x7B3904EB, 0x1016AB3D}, {0xE7DAD275, 0x8CF57DA3}, {0xAC8BD901, 0xC7A476D7},
    {0x09F6C961, 0x62D966B7, 0xC43C667A},
};
static_assert(std::size(kEchoesPirates) + PortEchoesSuits::kFirstPirate == size_t(PortEchoesSuits::kFormCount));
// The game draws the Power Trooper's lights in this colour (CSpacePirate's x8cc_trooperColor, a TEV
// register); as Samus' body it has no such register, so their textures take it.
constexpr uint32_t kPowerLights[] = {0x2B688D6D, 0xEE6241CB, 0xC27C648E};
constexpr uint32_t kPowerColour[3] = {253, 239, 86};
// The Phazon Trooper's: the Ice Trooper's white lights in blue.
constexpr int kPhazonTrooper = 9;
constexpr uint32_t kIceLights[] = {0xCBF8B2C0, 0xAC6BAEE7, 0xBA05652C};
constexpr uint32_t kPhazonColour[3] = {40, 130, 255};

bool Tint(Bytes& texture, const uint32_t (&colour)[3]) {
  return PortCharacterArms::Recolour(texture, [&colour](float (&rgb)[3]) {
    for (int k = 0; k < 3; ++k) {
      rgb[k] *= float(colour[k]) / 255.f;
    }
  });
}

// A Prime CMDL in its parts.
bool SplitCmdl(const Bytes& in, PortEchoesSuits::PrimeCmdl& out, std::string* error) {
  Reader r{in.data(), in.size()};
  const uint32_t count = r.U32(36), sets = r.U32(40), arrays = (r.U32(8) & 0x4) != 0 ? 5 : 4;
  if (r.bad || r.U32(0) != 0xDEADBABE || r.U32(4) != 2 || count > in.size() / 4 || sets + arrays + 1 >= count) {
    return Fail(error, "not a Prime model");
  }
  out = {};
  out.header.assign(in.begin(), in.begin() + 44);
  size_t at = (44 + size_t(count) * 4 + 31) & ~size_t(31);
  for (uint32_t i = 0; i < count; ++i) {
    const size_t length = r.U32(44 + size_t(i) * 4);
    if (!r.Has(at, length)) {
      return Fail(error, "model cut short");
    }
    if (i != sets + arrays) { // the surfaces' offsets are written anew
      auto& part = i < sets ? out.materialSets : i < sets + arrays ? out.arrays : out.surfaces;
      part.emplace_back(in.begin() + std::ptrdiff_t(at), in.begin() + std::ptrdiff_t(at + length));
    }
    at += length;
  }
  return true;
}

// Where the fire of a pirate's eyes is on the body: a joint of Prime's, and how far from it.
struct Eyes {
  std::string joint;
  float at[3] = {};
  float scale = 1.f; // of the body to what it was, there
};
// `cmdl` and its `cskr` on Prime's skeleton through Reskin: a Prime skin covers the vertices in runs,
// positions and normals alike.
bool Refit(PortEchoesSuits::PrimeCmdl& cmdl, Bytes& cskr, const std::vector<PortEchoesSuits::EchoesJoint>& joints,
           const std::vector<std::vector<float>>& heads, const PortDread::PrimeSkeleton& prime,
           PortDread::PrimeSkeleton& own, std::string* error, Eyes* eyes = nullptr) {
  if (!PortEchoesSuits::FloatNormals(cmdl, error)) {
    return false;
  }
  Model model;
  for (int a = 0; a < 2; ++a) {
    Reader r{cmdl.arrays[size_t(a)].data(), cmdl.arrays[size_t(a)].size()};
    auto& to = a == 0 ? model.positions : model.normals;
    for (size_t i = 0; i < r.size / 12 * 3; ++i) {
      to.push_back(r.F32(i * 4));
    }
  }
  for (const Bytes& surface : cmdl.surfaces) {
    Reader r{surface.data(), surface.size()};
    model.surfaces.push_back({0, {r.F32(0), r.F32(4), r.F32(8)}, {}});
  }
  if (model.surfaces.empty()) {
    return Fail(error, "model has no surfaces");
  }
  std::vector<Vertex> vertices;
  std::vector<uint32_t> runs;
  Reader k{cskr.data(), cskr.size()};
  const uint32_t groups = k.U32(0);
  size_t at = 4;
  uint32_t next = 0;
  for (uint32_t g = 0; g < groups && !k.bad; ++g) {
    const uint32_t weights = k.U32(at);
    if (k.bad || weights == 0 || weights > 64) {
      return Fail(error, "skin group not understood");
    }
    auto& group = model.groups.emplace_back();
    for (uint32_t w = 0; w < weights; ++w) {
      group.push_back({k.U32(at + 4 + w * 8), k.F32(at + 8 + w * 8)});
    }
    at += 4 + size_t(weights) * 8;
    runs.push_back(k.U32(at));
    at += 4;
    for (uint32_t v = 0; v < runs.back() && !k.bad; ++v, ++next) {
      if (size_t(next) * 3 + 2 >= model.positions.size() || size_t(next) * 3 + 2 >= model.normals.size()) {
        return Fail(error, "skin covers more vertices than the model has");
      }
      // Not the padding of the arrays, all zeros.
      const float* const p = &model.positions[size_t(next) * 3];
      const float* const n = &model.normals[size_t(next) * 3];
      if (p[0] != 0.f || p[1] != 0.f || p[2] != 0.f || n[0] != 0.f || n[1] != 0.f || n[2] != 0.f) {
        vertices.push_back({next, next, 0, int(g)});
      }
    }
  }
  if (k.bad || vertices.empty()) {
    return Fail(error, "skin cut short");
  }
  // The eyes' locator goes along as one more vertex.
  bool locator = false;
  std::array<float, 3> eye{};
  for (size_t i = 0; eyes != nullptr && !locator && i < joints.size(); ++i) {
    if (joints[i].name == "LEye_LCTR" || joints[i].name == "Eyes_LCTR") {
      eye = {heads[i][0], heads[i][1], heads[i][2]};
      const uint32_t at = uint32_t(model.positions.size() / 3), way = uint32_t(model.normals.size() / 3);
      model.positions.insert(model.positions.end(), heads[i].begin(), heads[i].end());
      model.normals.insert(model.normals.end(), {0.f, 1.f, 0.f});
      vertices.push_back({at, way, 0, int(model.groups.size())});
      model.groups.push_back({{joints[i].id, 1.f}});
      locator = true;
    }
  }
  std::vector<Vertex> before = vertices;
  model.surfaces.front().primitives.emplace_back(uint8_t(0x90), std::move(vertices));
  if (!Reskin(model, joints, heads, prime, &own, error)) {
    return false;
  }
  auto& after = model.surfaces.front().primitives.front().second;
  if (locator) {
    const Weight on = model.groups.back().front();
    for (const auto& joint : own.joints) {
      if (joint.id == on.joint) {
        eyes->joint = joint.name;
        float is = 0.f, was = 0.f;
        for (size_t c = 0; c < 3; ++c) {
          eyes->at[c] = model.positions[size_t(before.back().position) * 3 + c] - joint.head[c];
          is += eyes->at[c] * eyes->at[c];
        }
        for (size_t i = 0; i < joints.size(); ++i) {
          for (size_t c = 0; c < 3 && joints[i].name == joint.name; ++c) {
            was += (eye[c] - heads[i][c]) * (eye[c] - heads[i][c]);
          }
        }
        eyes->scale = was > 0.f ? std::sqrt(is / was) : 1.f;
      }
    }
    before.pop_back();
    after.pop_back();
    model.groups.pop_back();
  }
  const auto put = [](Bytes& out, size_t offset, float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    Set32(out, offset, bits);
  };
  float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
  for (size_t i = 0; i < after.size(); ++i) {
    for (size_t c = 0; c < 3; ++c) {
      const float value = model.positions[size_t(before[i].position) * 3 + c];
      low[c] = std::min(low[c], value);
      high[c] = std::max(high[c], value);
      put(cmdl.arrays[0], size_t(before[i].position) * 12 + c * 4, value);
      put(cmdl.arrays[1], size_t(before[i].position) * 12 + c * 4, model.normals[size_t(after[i].normal) * 3 + c]);
    }
  }
  for (size_t c = 0; c < 3; ++c) {
    put(cmdl.header, 12 + c * 4, low[c]);
    put(cmdl.header, 24 + c * 4, high[c]);
    for (size_t s = 0; s < cmdl.surfaces.size(); ++s) {
      put(cmdl.surfaces[s], c * 4, model.surfaces[s].centre[c]);
    }
  }
  cskr.clear();
  Put32(cskr, groups);
  for (size_t g = 0; g < model.groups.size(); ++g) {
    Put32(cskr, uint32_t(model.groups[g].size()));
    for (const Weight& weight : model.groups[g]) {
      Put32(cskr, weight.joint);
      PutF(cskr, weight.weight);
    }
    Put32(cskr, runs[g]);
  }
  // Prime's footer, which an Echoes skin has in another form.
  for (int i = 0; i < 2; ++i) {
    Put32(cskr, 0xFFFFFFFF);
    Put32(cskr, next);
  }
  return true;
}
// The fire in the eyes of the Space Pirate, and of the Flying and Aqua ones, as their characters have it
// (TwoEyes, Eyes), and its texture.
constexpr uint32_t kEyes = 0x273375E3, kFlyingEyes = 0x66CD9E79, kEyesPicture = 0x38A733B0;
constexpr int kEyesKey = 0x504945; // "PIE"

// What is see-through solid: the Aqua Pirate's skin, a quarter there before water, is not enough of an arm.
void Solid(PortEchoesSuits::PrimeCmdl& cmdl) {
  for (Bytes& set : cmdl.materialSets) {
    Reader r{set.data(), set.size()};
    const size_t count = 4 + size_t(r.U32(0)) * 4;
    const uint32_t materials = r.U32(count);
    const size_t base = count + 4 + size_t(materials) * 4;
    for (uint32_t m = 0; m < materials && !r.bad; ++m) {
      const size_t at = base + (m == 0 ? 0 : r.U32(count + size_t(m) * 4));
      const uint32_t flags = r.U32(at);
      size_t blend = at + 8 + size_t(r.U32(at + 4)) * 4 + 8;
      blend += (flags & 0x8) != 0 ? 4 + size_t(r.U32(blend)) * 4 : 0;
      if (!r.bad && r.U32(blend) == 0x00050004) { // by its alpha
        Set32(set, blend, 0x00000001);
        Set32(set, at, (flags & ~0x10u) | 0x80);
      }
    }
  }
}

// A trooper's lights in the colour the game gives (GX_TEVREG1, as CSpacePirate's x8cc_trooperColor, which
// PortTrooperLights sets): `lights` has, for each of its light textures, the one to be coloured.
void Colourable(PortEchoesSuits::PrimeCmdl& cmdl, const std::map<uint32_t, uint32_t>& lights) {
  for (Bytes& set : cmdl.materialSets) {
    Reader r{set.data(), set.size()};
    const uint32_t textures = r.U32(0);
    for (uint32_t t = 0; t < textures && !r.bad; ++t) {
      if (const auto light = lights.find(r.U32(4 + size_t(t) * 4)); light != lights.end()) {
        Set32(set, 4 + size_t(t) * 4, light->second);
      }
    }
    for (size_t at = 8 + size_t(textures) * 4; at + 4 <= set.size() && !r.bad; at += 4) {
      if (r.U32(at) == 0x310F) { // the stage that adds a light: times one, now times the colour
        Set32(set, at, 0x110F);
      }
    }
  }
}

bool ConvertPirates(const PortEchoesSuits::Io& io, bool echoes, size_t& converted, std::string& error) {
  if (!echoes) {
    // Under ids of their own: Prime's are only in the PAKs its pirates are in.
    Bytes picture;
    const uint32_t pictureId = PortModelVariant::Id(kEyesPicture, kEyesKey);
    bool made = io.retail(kTXTR, kEyesPicture, picture) && io.write(Hex8(pictureId) + ".TXTR", picture);
    for (const uint32_t id : {kEyes, kFlyingEyes}) {
      Bytes fire;
      made = made && io.retail(0x50415254, id, fire); // 'PART'
      for (size_t at = 0; at + 4 <= fire.size(); ++at) {
        if (Reader{fire.data(), fire.size()}.U32(at) == kEyesPicture) {
          Set32(fire, at, pictureId);
        }
      }
      made = made && io.write(Hex8(PortModelVariant::Id(id, kEyesKey)) + ".PART", fire);
    }
    if (!made) {
      error = "The disc has no fire for the pirates' eyes.";
      return false;
    }
  }
  std::set<uint32_t> written; // textures, by their own ids
  std::map<uint32_t, Bytes> pictures;
  std::map<uint32_t, PortCharacterArms::Body> armed; // the Space Pirate on each skeleton
  constexpr int kShadow = 6;                         // of PortPrimePirates::kForms
  PortCharacterArms::Io arms;
  arms.retail = io.retail;
  arms.write = io.write;
  arms.picture = [&pictures](uint32_t id, Bytes& out) {
    const auto found = pictures.find(id);
    out = found != pictures.end() ? found->second : Bytes();
    return found != pictures.end();
  };
  for (size_t i = 0; i < (echoes ? std::size(kEchoesPirates) : std::size(kPrimePirates)); ++i) {
    const Pirate& pirate = echoes ? kEchoesPirates[i] : kPrimePirates[i];
    const int form = (echoes ? PortEchoesSuits::kFirstPirate : 1) + int(i);
    const std::string what = echoes ? PortEchoesSuits::kForms[form] : PortPrimePirates::kForms[form];
    const auto& read = echoes ? io.echoes : io.retail;
    if (io.cancelled && io.cancelled()) {
      error = "Cancelled.";
      return false;
    }
    Bytes data, skin, bones;
    if (!read(kCMDL, pirate.cmdl, data) || !read(kCSKR, pirate.cskr, skin) || !read(kCINF, pirate.cinf, bones)) {
      error = "The disc has no " + what + " (" + Hex8(pirate.cmdl) + ").";
      return false;
    }
    std::string why;
    PortEchoesSuits::PrimeCmdl model;
    std::vector<uint32_t> ignored;
    std::vector<PortEchoesSuits::EchoesJoint> joints;
    std::vector<std::vector<float>> heads;
    bool good = echoes ? PortEchoesSuits::ConvertCmdl(data, model, ignored, &why) : SplitCmdl(data, model, &why);
    if (good && echoes) {
      good = PortEchoesSuits::ParseCinf(bones.data(), bones.size(), joints, &why) && ParseHeads(bones, heads);
    } else if (good) {
      PortDread::PrimeSkeleton skeleton;
      good = PortDread::ParseCinf(bones.data(), bones.size(), skeleton, &why);
      for (const auto& joint : skeleton.joints) {
        joints.push_back({joint.id, joint.parent, joint.name});
        heads.push_back({joint.head[0], joint.head[1], joint.head[2]});
      }
      // The Flying Pirates have their gun on the left arm: turned round, it is where Samus has hers.
      if (pirate.cinf == kFlyingBones) {
        std::map<uint32_t, uint32_t> others;
        const auto places = heads;
        for (size_t i = 0; i < joints.size(); ++i) {
          std::string other = joints[i].name;
          if (other.rfind("L_", 0) == 0 || other.rfind("R_", 0) == 0) {
            other[0] = other[0] == 'L' ? 'R' : 'L';
            if (const size_t toe = other.rfind("toe"); toe != std::string::npos && toe > 2) { // L_rtoe, R_ltoe
              other[toe - 1] = other[toe - 1] == 'l' ? 'r' : 'l';
            }
          }
          size_t from = i;
          for (size_t j = 0; j < joints.size(); ++j) {
            if (joints[j].name == other) {
              from = j;
            }
          }
          others[joints[i].id] = joints[from].id;
          heads[i] = {-places[from][0], places[from][1], places[from][2]};
        }
        good = PortEchoesSuits::FloatNormals(model, &why) && PortCharacterArms::Mirror(model, skin, others, &why);
      }
      for (auto& joint : joints) {
        joint.name = joint.name == "R_gun_LCTR" ? "GUN_LCTR" : joint.name;
      }
    }
    if (!good) {
      error = what + ": " + why;
      return false;
    }
    const bool trooper = !echoes && PortPrimePirates::Trooper(form);
    std::map<uint32_t, uint32_t> originals, lights; // of its textures' own ids
    // Its textures under ids of their own: Prime's are only in the PAKs its pirates are in.
    for (Bytes& set : model.materialSets) {
      const uint32_t count = Reader{set.data(), set.size()}.U32(0);
      if (count > set.size() / 4 - 1) {
        error = what + ": material set not understood";
        return false;
      }
      for (uint32_t t = 0; t < count; ++t) {
        const uint32_t id = Reader{set.data(), set.size()}.U32(4 + size_t(t) * 4);
        const bool blue = !echoes && form == kPhazonTrooper &&
                          std::find(std::begin(kIceLights), std::end(kIceLights), id) != std::end(kIceLights);
        const uint32_t own = PortModelVariant::Id(id, echoes ? 0x504952 : blue ? 0x504939 : 0x504931); // "PIR", "PI9", "PI1"
        Set32(set, 4 + size_t(t) * 4, own);
        originals[own] = id;
        if (!written.insert(own).second) {
          continue;
        }
        Bytes picture;
        if (io.retailId(own) || !read(kTXTR, id, picture)) {
          error = what + ": texture " + Hex8(id) + " is missing.";
          return false;
        }
        const bool yellow = !echoes && std::find(std::begin(kPowerLights), std::end(kPowerLights), id) != std::end(kPowerLights);
        if ((yellow && !Tint(picture, kPowerColour)) || (blue && !Tint(picture, kPhazonColour))) {
          error = what + ": texture " + Hex8(id) + " is not of a known format.";
          return false;
        }
        pictures[own] = picture;
        if (!io.write(Hex8(own) + ".TXTR", picture)) {
          error = "Could not write " + Hex8(own) + ".TXTR.";
          return false;
        }
      }
    }
    if (trooper) {
      // The second texture of each material is its light. Power's and Ice's are grey as the disc has them.
      const Bytes& set = model.materialSets.front();
      Reader r{set.data(), set.size()};
      const uint32_t textures = r.U32(0);
      const size_t count = 4 + size_t(textures) * 4;
      const uint32_t materials = r.U32(count);
      for (uint32_t m = 0; m < materials && !r.bad; ++m) {
        const size_t at = count + 4 + size_t(materials) * 4 + (m == 0 ? 0 : r.U32(count + size_t(m) * 4));
        const uint32_t second = r.U32(at + 12);
        if (r.U32(at + 4) < 2 || second >= textures) {
          continue;
        }
        const uint32_t own = r.U32(4 + size_t(second) * 4), id = originals[own];
        const uint32_t light = PortModelVariant::Id(id, 0x50494C); // "PIL"
        lights[own] = light;
        Bytes picture;
        if (!written.insert(light).second) {
          continue;
        }
        const bool grey = form != 4 && form != 5;
        // Wave's and Plasma's have some of the light's colour under it too, in the first texture.
        if (const uint32_t first = r.U32(at + 8); !grey && first < textures) {
          const uint32_t under = r.U32(4 + size_t(first) * 4), plain = PortModelVariant::Id(originals[under], 0x50494C);
          Bytes metal, before;
          if (!read(kTXTR, originals[under], metal)) {
            error = what + ": texture " + Hex8(under) + " is missing.";
            return false;
          }
          before = metal;
          PortCharacterArms::Recolour(metal, [](float (&rgb)[3]) {
            const float top = std::max({rgb[0], rgb[1], rgb[2]}), least = std::min({rgb[0], rgb[1], rgb[2]});
            if (top - least > top * 0.2f) {
              rgb[0] = rgb[1] = rgb[2] = (top + least) / 2.f;
            }
          });
          if (metal != before) {
            lights[under] = plain;
            if (!io.write(Hex8(plain) + ".TXTR", metal)) {
              error = "Could not write " + Hex8(plain) + ".TXTR.";
              return false;
            }
          }
        }
        if (!read(kTXTR, id, picture) ||
            (!grey && !PortCharacterArms::Recolour(picture,
                                                   [](float (&rgb)[3]) {
                                                     rgb[0] = rgb[1] = rgb[2] = std::max({rgb[0], rgb[1], rgb[2]});
                                                   })) ||
            !io.write(Hex8(light) + ".TXTR", picture)) {
          error = what + ": light " + Hex8(id) + " could not be made.";
          return false;
        }
      }
      arms.left = [&lights](PortEchoesSuits::PrimeCmdl& arm) { Colourable(arm, lights); };
    }
    for (const uint32_t skeleton : kSkeletons) {
      PortEchoesSuits::PrimeCmdl body = model;
      Bytes weights = skin, primeBones, cinf;
      PortDread::PrimeSkeleton prime, own;
      Eyes eyes;
      if (!io.retail(kCINF, skeleton, primeBones) ||
          !PortDread::ParseCinf(primeBones.data(), primeBones.size(), prime, &why) ||
          !Refit(body, weights, joints, heads, prime, own, &why, &eyes)) {
        error = what + ": " + why;
        return false;
      }
      PortCharacterArms::Body whole{std::move(body), std::move(weights), std::move(own)};
      // The Space Pirate's, for the one of the same shape that has no weapon.
      if (!echoes && i == 0) {
        armed[skeleton] = whole;
      } else if (!echoes && form == kShadow && !PortCharacterArms::Graft(whole, armed[skeleton], &why)) {
        error = what + ", weapon: " + why;
        return false;
      }
      if (!PortDread::PatchCinfHeads(primeBones.data(), primeBones.size(), whole.own, cinf, &why)) {
        error = what + ": " + why;
        return false;
      }
      const uint32_t modelId =
          echoes ? PortEchoesSuits::DarkSamusId(skeleton, form) : PortPrimePirates::BodyId(skeleton, form);
      const uint32_t skinId =
          echoes ? PortEchoesSuits::DarkSamusSkinId(skeleton, form) : PortPrimePirates::SkinId(skeleton, form);
      if (io.retailId(modelId) || io.retailId(skinId) || io.retailId(SkeletonId(modelId))) {
        error = what + ": an output id is a Prime resource.";
        return false;
      }
      PortEchoesSuits::PrimeCmdl shown = whole.cmdl;
      if (trooper) {
        Colourable(shown, lights);
      }
      if (!io.write(Hex8(modelId) + ".CMDL", PortEchoesSuits::WriteCmdl(shown)) ||
          !io.write(Hex8(skinId) + ".CSKR", whole.cskr) || !io.write(Hex8(SkeletonId(modelId)) + ".CINF", cinf)) {
        error = "Could not write " + what + ".";
        return false;
      }
      if (!echoes && !eyes.joint.empty()) {
        // The Shadow Pirate and the troopers have none in the game: the Space Pirate's.
        const bool flying = pirate.cinf == kFlyingBones;
        char text[128];
        std::snprintf(text, sizeof(text), "%08X %s %.5f %.5f %.5f %.4f %d\n",
                      PortModelVariant::Id(flying ? kFlyingEyes : kEyes, kEyesKey), eyes.joint.c_str(), eyes.at[0],
                      eyes.at[1], eyes.at[2], eyes.scale, flying ? 2 : 1);
        if (!io.write(PortPrimePirates::EyesFile(modelId), Bytes(text, text + std::strlen(text)))) {
          error = "Could not write " + what + ".";
          return false;
        }
      }
      // The Flying and Aqua Pirates' lights are their suits' with the Power Beam.
      arms.ownLights = !echoes && pirate.cinf == kFlyingBones;
      if (skeleton == kSkeletons[0] && arms.ownLights) {
        Solid(whole.cmdl);
      }
      if (skeleton == kSkeletons[0] &&
          !PortCharacterArms::WriteArms(arms, modelId, whole, PortCharacterArms::kGun_Own, &why)) {
        error = what + ", arms: " + why;
        return false;
      }
    }
    arms.left = nullptr;
    ++converted;
    if (io.log) {
      io.log((echoes ? "echoes: " : "pirates: ") + what + ", " + std::to_string(model.surfaces.size()) + " surfaces");
    }
  }
  return true;
}
} // namespace

bool ImportPirates(const PortEchoesSuits::Io& io, size_t& converted, std::string& error) {
  if (!ConvertPirates(io, true, converted, error)) {
    return false;
  }
  // Dark Samus' arms in both her forms, whose bodies PortEchoesSuits::Import writes on Prime's skeleton.
  PortCharacterArms::Io arms;
  arms.retail = io.retail;
  arms.write = io.write;
  arms.picture = [&io](uint32_t id, Bytes& out) { return io.echoes(kTXTR, id, out); };
  for (const auto& target : PortEchoesSuits::kTargets) {
    for (int form = 1; form < PortEchoesSuits::kFirstPirate; ++form) {
      if (target.cinf != kSkeletons[0] || target.cmdl != PortEchoesSuits::DarkSamusId(kSkeletons[0], form)) {
        continue;
      }
      Bytes model, skin, bones, primeBones;
      std::vector<uint32_t> ignored;
      std::vector<PortEchoesSuits::EchoesJoint> joints;
      PortCharacterArms::Body body;
      std::string why;
      if (!io.echoes(kCMDL, target.echoesCmdl, model) || !io.echoes(kCSKR, target.echoesCskr, skin) ||
          !io.echoes(kCINF, target.echoesCinf, bones) || !io.retail(kCINF, target.cinf, primeBones) ||
          !PortEchoesSuits::ParseCinf(bones.data(), bones.size(), joints, &why) ||
          !PortDread::ParseCinf(primeBones.data(), primeBones.size(), body.own, &why) ||
          !PortEchoesSuits::ConvertCmdl(model, body.cmdl, ignored, &why) ||
          !PortEchoesSuits::FloatNormals(body.cmdl, &why) ||
          !PortEchoesSuits::ConvertCskr(skin, joints, body.own, body.cskr, nullptr, &why) ||
          !PortCharacterArms::WriteArms(arms, target.cmdl, body, PortCharacterArms::kGun_Own, &why)) {
        error = std::string(PortEchoesSuits::kForms[form]) + ", arms: " + why;
        return false;
      }
    }
  }
  return true;
}
bool WithOtherMPistol(const PistolIo& io, std::string& error) {
  Bytes data;
  PortEchoesSuits::PrimeCmdl pistol;
  if (!io.otherM(Hex8(PortOtherM::PistolId()) + ".CMDL", data) || !SplitCmdl(data, pistol, nullptr) ||
      pistol.materialSets.size() != 1) {
    return true;
  }
  PortCharacterArms::Io arms;
  arms.retail = io.retail;
  arms.pistol = [&pistol](PortEchoesSuits::PrimeCmdl& out) {
    out = pistol;
    return true;
  };
  arms.picture = [&io](uint32_t id, Bytes& out) {
    const std::string name = Hex8(id) + ".TXTR";
    return io.otherM(name, out) || io.prime3(name, out);
  };
  // Under ids of their own but the textures.
  arms.write = [&io](const std::string& name, const Bytes& out) {
    if (name.size() < 9 || name.compare(8, std::string::npos, ".TXTR") == 0) {
      return io.write(name, out);
    }
    const uint32_t id = uint32_t(std::stoul(name.substr(0, 8), nullptr, 16));
    return io.write(Hex8(PistolId(id)) + name.substr(8), out);
  };
  for (const uint32_t skeleton : kSkeletons) {
    PortCharacterArms::Body body;
    Bytes model, cinf;
    std::string why;
    if (!io.prime3(Unarmed(skeleton, "CMDL"), model) || !io.prime3(Unarmed(skeleton, "CSKR"), body.cskr) ||
        !io.prime3(Unarmed(skeleton, "CINF"), cinf)) {
      return true; // not imported, or by an older version
    }
    if (!SplitCmdl(model, body.cmdl, &why) || !PortDread::ParseCinf(cinf.data(), cinf.size(), body.own, &why) ||
        !ArmZeroSuit(arms, skeleton, std::move(body), &why)) {
      error = "Zero Suit Samus with Other M's pistol: " + why;
      return false;
    }
  }
  return true;
}
bool ImportPrimePirates(const PortEchoesSuits::Io& io, size_t& converted, std::string& error) {
  return ConvertPirates(io, false, converted, error);
}

} // namespace PortPrime3Suits
