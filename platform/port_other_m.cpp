// Metroid: Other M's models as Prime's. See port_other_m.h.

#include "port_other_m.h"

#include "port_bytes.h"
#include "port_character_arms.h"
#include "port_echoes_suits.h"
#include "port_echoes_suits_mod.h"
#include "port_hunters.h"
#include "port_other_m_mod.h"
#include "port_prime3_suits.h"
#include "port_remastered_image.h"
#include "port_prime3_suits_mod.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <tuple>

namespace PortOtherM {
namespace {
using Bytes = std::vector<uint8_t>;
using PortPrime3Suits::Model;
using PortPrime3Suits::Vertex;

constexpr uint32_t kCINF = 0x43494E46;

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
// Big-endian; past the end reads 0.
struct Reader {
  const Bytes& b;
  uint32_t U8(size_t at) const { return at < b.size() ? b[at] : 0; }
  uint32_t U16(size_t at) const { return at + 2 <= b.size() ? uint32_t(b[at]) << 8 | b[at + 1] : 0; }
  uint32_t U32(size_t at) const { return at + 4 <= b.size() ? port::ReadBE32(b.data() + at) : 0; }
  int S16(size_t at) const { return int16_t(uint16_t(U16(at))); }
  float F32(size_t at) const {
    const uint32_t bits = U32(at);
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
  }
  std::string Text(size_t at) const {
    std::string out;
    for (; at < b.size() && b[at] != 0 && out.size() < 128; ++at) {
      out += char(b[at]);
    }
    return out;
  }
  // A resource group: names and where each lies.
  std::vector<std::pair<std::string, size_t>> Group(size_t at) const {
    std::vector<std::pair<std::string, size_t>> out;
    const uint32_t count = std::min(U32(at + 4), 4096u);
    for (uint32_t i = 1; i <= count; ++i) {
      const size_t entry = at + 8 + size_t(i) * 16;
      out.emplace_back(Text(at + U32(entry + 8)), at + U32(entry + 12));
    }
    return out;
  }
};

struct Bone {
  std::string name;
  int parent = -1;
  uint32_t matrix = 0;
  float turn[9] = {}, at[3] = {};
};
// Numbers of an array as floats.
struct Numbers {
  size_t width = 3;
  std::vector<float> values;
};
struct Corner {
  uint32_t position = 0, normal = 0, uv = 0, matrix = 0;
};
struct Part {
  std::string bone, material; // what it is drawn by
  int positions = 0, normals = 0, uvs = -1;
  std::vector<std::array<Corner, 3>> triangles;
  std::string texture; // the first of its material, empty for none
  std::string shine, relief; // and the others: laid by the normals over it, and its slopes
  bool bothSides = false;
  bool shadow = false; // a plain body, its texture on every layer, which only casts the shadow
};
struct Source {
  std::vector<Bone> bones;
  std::map<uint32_t, std::vector<std::pair<uint32_t, float>>> mixes; // matrix to the bones', its weights
  std::map<int, Numbers> positions, normals, uvs;
  std::vector<Part> parts;
};

bool ReadNumbers(const Reader& r, size_t at, size_t width, Numbers& out) {
  const size_t data = at + r.U32(at + 8);
  const uint32_t type = r.U32(at + 0x18), count = r.U16(at + 0x1E), stride = r.U8(at + 0x1D);
  const float unit = type == 4 ? 1.f : 1.f / float(1u << std::min(r.U8(at + 0x1C), 30u));
  out.width = width;
  if (type > 4 || stride == 0 || data + size_t(count) * stride > r.b.size()) {
    return false;
  }
  static constexpr size_t kSizes[] = {1, 1, 2, 2, 4};
  for (uint32_t i = 0; i < count; ++i) {
    for (size_t k = 0; k < width; ++k) {
      const size_t from = data + size_t(i) * stride + k * kSizes[type];
      const float value = type == 0   ? float(r.U8(from))
                          : type == 1 ? float(int8_t(uint8_t(r.U8(from))))
                          : type == 2 ? float(r.U16(from))
                          : type == 3 ? float(r.S16(from))
                                      : r.F32(from);
      out.values.push_back(value * unit);
    }
  }
  return true;
}

bool ReadShape(const Reader& r, size_t at, Part& out, std::string* error) {
  const int single = int(r.U32(at + 8));
  out.positions = r.S16(at + 0x48);
  out.normals = r.S16(at + 0x4A);
  out.uvs = r.S16(at + 0x50);
  // The vertex layout, from the registers its first list loads.
  uint32_t low = 0, high = 0;
  const size_t setup = at + 0x18 + r.U32(at + 0x20), setupEnd = std::min(setup + r.U32(at + 0x1C), r.b.size());
  for (size_t p = setup; p < setupEnd;) {
    const uint32_t op = r.U8(p);
    if (op == 0x08) {
      const uint32_t reg = r.U8(p + 1);
      low = reg == 0x50 ? r.U32(p + 2) : low;
      high = reg == 0x60 ? r.U32(p + 2) : high;
      p += 6;
    } else if (op == 0x10) {
      p += 5 + 4 * (size_t(r.U16(p + 1)) + 1);
    } else {
      p += op == 0x61 ? 5 : 1;
    }
  }
  struct Attribute {
    int what; // 0 the matrix, 1 position, 2 normal, 3 the first UV, 4 one that is not used
    size_t size;
  };
  std::vector<Attribute> layout;
  for (int i = 0; i < 9; ++i) {
    if ((low >> i & 1) != 0) {
      layout.push_back({i == 0 ? 0 : 4, 1});
    }
  }
  const auto add = [&](uint32_t kind, int what) {
    if (kind != 0) {
      layout.push_back({what, kind == 2 ? 1u : kind == 3 ? 2u : 0u});
    }
  };
  add(low >> 9 & 3, 1);
  add(low >> 11 & 3, 2);
  add(low >> 13 & 3, 4);
  add(low >> 15 & 3, 4);
  for (int i = 0; i < 8; ++i) {
    add(high >> (2 * i) & 3, i == 0 ? 3 : 4);
  }
  size_t stride = 0;
  for (const Attribute& a : layout) {
    if (a.size == 0) {
      return Fail(error, "vertices written out in full");
    }
    stride += a.size;
  }
  const size_t lists = at + 0x24 + r.U32(at + 0x2C), listsEnd = std::min(lists + r.U32(at + 0x28), r.b.size());
  uint32_t slots[16] = {};
  for (size_t p = lists; p < listsEnd;) {
    const uint32_t op = r.U8(p);
    if (op == 0) {
      ++p;
      continue;
    }
    if (op == 0x20 || op == 0x28 || op == 0x30 || op == 0x38) {
      if (op == 0x20) {
        slots[std::min((r.U16(p + 3) & 0xFFF) / 12, 15u)] = r.U16(p + 1);
      }
      p += 5;
      continue;
    }
    const uint32_t kind = op & 0xF8, count = r.U16(p + 1);
    p += 3;
    if (stride == 0 || p + size_t(count) * stride > listsEnd) {
      return Fail(error, "display list cut short");
    }
    std::vector<Corner> list(count);
    for (Corner& corner : list) {
      corner.matrix = uint32_t(std::max(single, 0));
      for (const Attribute& a : layout) {
        const uint32_t value = a.size == 1 ? r.U8(p) : r.U16(p);
        p += a.size;
        if (a.what == 0) {
          corner.matrix = slots[std::min(value / 3, 15u)];
        } else if (a.what == 1) {
          corner.position = value;
        } else if (a.what == 2) {
          corner.normal = value;
        } else if (a.what == 3) {
          corner.uv = value;
        }
      }
    }
    const auto triangle = [&](size_t a, size_t b, size_t c) { out.triangles.push_back({list[a], list[b], list[c]}); };
    if (kind == 0x90) {
      for (size_t i = 0; i + 2 < count; i += 3) triangle(i, i + 1, i + 2);
    } else if (kind == 0x98) {
      for (size_t i = 0; i + 2 < count; ++i) i % 2 == 0 ? triangle(i, i + 1, i + 2) : triangle(i + 1, i, i + 2);
    } else if (kind == 0xA0) {
      for (size_t i = 1; i + 1 < count; ++i) triangle(0, i, i + 1);
    } else if (kind == 0x80) {
      for (size_t i = 0; i + 3 < count; i += 4) {
        triangle(i, i + 1, i + 2);
        triangle(i, i + 2, i + 3);
      }
    } else {
      return Fail(error, "primitive not known");
    }
  }
  return true;
}

// The model called `name` of a BRRES.
bool ReadModel(const Bytes& data, const std::string& name, Source& out, std::string* error) {
  const Reader r{data};
  size_t at = 0;
  if (r.U32(0) == 0x62726573) { // 'bres'
    for (const auto& [folder, where] : r.Group(size_t(r.U16(12)) + 8)) {
      for (const auto& [entry, model] : folder.rfind("3DModels", 0) == 0 ? r.Group(where) : std::vector<std::pair<std::string, size_t>>()) {
        at = entry == name ? model : at;
      }
    }
  }
  if (at == 0 || r.U32(at) != 0x4D444C30 || r.U32(at + 8) != 11) { // 'MDL0'
    return Fail(error, "there is no " + name);
  }
  const auto section = [&](size_t index) {
    const uint32_t offset = r.U32(at + 0x10 + index * 4);
    return offset != 0 ? r.Group(at + offset) : std::vector<std::pair<std::string, size_t>>();
  };
  out = {};
  std::map<size_t, int> boneAt;
  std::vector<std::pair<int, size_t>> parents;
  std::map<uint32_t, int> boneIndex;
  for (const auto& [bone, where] : section(1)) {
    Bone b;
    b.name = bone;
    b.matrix = r.U32(where + 0x10);
    for (size_t k = 0; k < 12; ++k) {
      (k % 4 == 3 ? b.at[k / 4] : b.turn[k / 4 * 3 + k % 4]) = r.F32(where + 0x70 + k * 4);
    }
    const int up = int(r.U32(where + 0x5C));
    boneAt[where] = int(out.bones.size());
    boneIndex[r.U32(where + 0xC)] = int(out.bones.size());
    parents.emplace_back(int(out.bones.size()), up == 0 ? 0 : size_t(std::ptrdiff_t(where) + up));
    out.bones.push_back(std::move(b));
  }
  for (const auto& [bone, where] : parents) {
    const auto found = boneAt.find(where);
    out.bones[size_t(bone)].parent = where != 0 && found != boneAt.end() ? found->second : -1;
  }
  const auto numbers = [&](size_t index, size_t width, std::map<int, Numbers>& to) {
    for (const auto& [ignored, where] : section(index)) {
      if (!ReadNumbers(r, where, width, to[int(r.U32(where + 0x10))])) {
        return false;
      }
    }
    return true;
  };
  if (out.bones.empty() || !numbers(2, 3, out.positions) || !numbers(3, 3, out.normals) || !numbers(5, 2, out.uvs)) {
    return Fail(error, "model not understood");
  }
  const auto materials = section(8), shapes = section(10);
  std::vector<Part> parts(shapes.size());
  for (size_t i = 0; i < shapes.size(); ++i) {
    if (!ReadShape(r, shapes[i].second, parts[i], error)) {
      return false;
    }
  }
  for (const auto& [list, where] : section(0)) {
    for (size_t p = where; p < data.size() && data[p] != 1;) {
      const uint32_t op = data[p];
      if (op == 0) {
        ++p;
      } else if (op == 2 || op == 5 || op == 6) {
        p += 5;
      } else if (op == 3) {
        auto& mix = out.mixes[r.U16(p + 1)];
        const uint32_t count = r.U8(p + 3);
        mix.clear();
        for (uint32_t i = 0; i < count; ++i) {
          mix.emplace_back(r.U16(p + 4 + size_t(i) * 6), r.F32(p + 6 + size_t(i) * 6));
        }
        p += 4 + size_t(count) * 6;
      } else if (op == 4) {
        const uint32_t material = r.U16(p + 1), shape = r.U16(p + 3);
        const auto bone = boneIndex.find(r.U16(p + 5));
        if (material >= materials.size() || shape >= parts.size() || bone == boneIndex.end()) {
          return Fail(error, "drawing order not understood");
        }
        Part part = parts[shape];
        part.bone = out.bones[size_t(bone->second)].name;
        part.material = materials[material].first;
        const size_t m = materials[material].second;
        if (r.U32(m + 0x2C) != 0) {
          const size_t layer = m + r.U32(m + 0x30);
          part.texture = r.Text(layer + r.U32(layer));
          const auto other = [&](uint32_t which) {
            const size_t one = layer + size_t(which) * 0x34;
            const std::string name = r.U32(m + 0x2C) > which ? r.Text(one + r.U32(one)) : std::string();
            return name == part.texture ? std::string() : name;
          };
          part.shine = other(1);
          part.relief = other(2);
          part.shadow = r.U32(m + 0x2C) > 1 && part.shine.empty();
        }
        part.bothSides = r.U32(m + 0x18) == 0;
        out.parts.push_back(std::move(part));
        p += 8;
      } else {
        return Fail(error, "drawing order not understood");
      }
    }
  }
  return true;
}

// A TEX0 of a BRRES as a TXTR: the texels are the same, only the format's number differs.
bool ReadTexture(const Bytes& data, const std::string& name, Bytes& out, bool& clear) {
  const Reader r{data};
  for (const auto& [folder, where] : r.Group(size_t(r.U16(12)) + 8)) {
    for (const auto& [entry, at] : folder.rfind("Textures", 0) == 0 ? r.Group(where) : std::vector<std::pair<std::string, size_t>>()) {
      if (entry != name) {
        continue;
      }
      const uint32_t format = r.U32(at + 0x20), levels = std::clamp(r.U32(at + 0x24), 1u, 11u);
      uint32_t width = r.U16(at + 0x1C), height = r.U16(at + 0x1E), number;
      size_t bits;
      switch (format) {
      case 1: number = 1; bits = 8; break;   // I8
      case 3: number = 3; bits = 16; break;  // IA8
      case 4: number = 7; bits = 16; break;  // RGB565
      case 5: number = 8; bits = 16; break;  // RGB5A3
      case 14: number = 10; bits = 4; break; // CMPR
      default: return false;
      }
      clear = format == 3 || format == 5;
      out.clear();
      for (const uint32_t value : {number, width << 16 | height, levels}) {
        for (int k = 3; k >= 0; --k) {
          out.push_back(uint8_t(value >> (8 * k)));
        }
      }
      size_t from = at + r.U32(at + 0x10);
      for (uint32_t level = 0; level < levels; ++level) {
        const uint32_t block = format == 14 || format == 1 ? 8 : 4, tall = format == 14 ? 8 : 4;
        const size_t size = size_t((width + block - 1) / block * block) * ((height + tall - 1) / tall * tall) * bits / 8;
        if (from + size > data.size()) {
          return false;
        }
        out.insert(out.end(), data.begin() + std::ptrdiff_t(from), data.begin() + std::ptrdiff_t(from + size));
        from += size;
        width = std::max(width / 2, 1u);
        height = std::max(height / 2, 1u);
      }
      return true;
    }
  }
  return false;
}

// Each texel of the first level of a CMPR, RGB565 or RGB5A3 TXTR.
bool ReadTexels(const Bytes& txtr, PortRemastered::Image& out) {
  const Reader r{txtr};
  const uint32_t format = r.U32(0);
  out.width = int(r.U16(4));
  out.height = int(r.U16(6));
  if ((format != 10 && format != 8 && format != 7) || out.width < 4 || out.height < 4) {
    return false;
  }
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 255);
  const auto put = [&](int x, int y, const std::array<uint8_t, 4>& c) {
    if (x < out.width && y < out.height) {
      std::copy_n(c.data(), 4, &out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4]);
    }
  };
  const auto wide = [](uint32_t v, uint32_t top) { return uint8_t((v & top) * 255 / top); };
  size_t at = 12;
  if (format != 10) {
    for (int y = 0; y < out.height; y += 4) {
      for (int x = 0; x < out.width; x += 4) {
        for (int i = 0; i < 16; ++i, at += 2) {
          const uint32_t v = r.U16(at);
          put(x + i % 4, y + i / 4, format == 7 ? std::array<uint8_t, 4>{wide(v >> 11, 31), wide(v >> 5, 63), wide(v, 31), 255}
                                    : (v & 0x8000) != 0 ? std::array<uint8_t, 4>{wide(v >> 10, 31), wide(v >> 5, 31), wide(v, 31), 255}
                                                      : std::array<uint8_t, 4>{wide(v >> 8, 15), wide(v >> 4, 15), wide(v, 15), wide(v >> 12, 7)});
        }
      }
    }
    return true;
  }
  for (int y = 0; y < out.height; y += 8) {
    for (int x = 0; x < out.width; x += 8) {
      for (int block = 0; block < 4; ++block, at += 8) {
        const uint32_t ends[2] = {r.U16(at), r.U16(at + 2)}, bits = r.U32(at + 4);
        std::array<uint8_t, 4> colours[4];
        for (int e = 0; e < 2; ++e) {
          colours[e] = {wide(ends[e] >> 11, 31), wide(ends[e] >> 5, 63), wide(ends[e], 31), 255};
        }
        for (size_t k = 0; k < 4; ++k) {
          const int a = colours[0][k], b = colours[1][k];
          colours[2][k] = uint8_t(ends[0] > ends[1] ? (2 * a + b) / 3 : (a + b) / 2);
          colours[3][k] = uint8_t(ends[0] > ends[1] ? (a + 2 * b) / 3 : k == 3 ? 0 : (a + b) / 2);
        }
        for (int i = 0; i < 16; ++i) {
          put(x + block % 2 * 4 + i % 4, y + block / 2 * 4 + i / 4, colours[bits >> (30 - i * 2) & 3]);
        }
      }
    }
  }
  return true;
}
// Half as wide and high, by what is not clear.
PortRemastered::Image Half(const PortRemastered::Image& in) {
  PortRemastered::Image out;
  out.width = in.width / 2;
  out.height = in.height / 2;
  out.rgba.resize(size_t(out.width) * size_t(out.height) * 4);
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      int sum[3] = {}, plain[3] = {}, alpha = 0;
      for (int i = 0; i < 4; ++i) {
        const uint8_t* const p = &in.rgba[(size_t(y * 2 + i / 2) * size_t(in.width) + size_t(x * 2 + i % 2)) * 4];
        for (int k = 0; k < 3; ++k) {
          sum[k] += p[k] * p[3];
          plain[k] += p[k];
        }
        alpha += p[3];
      }
      uint8_t* const to = &out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4];
      for (int k = 0; k < 3; ++k) {
        to[k] = uint8_t(alpha > 0 ? sum[k] / alpha : plain[k] / 4);
      }
      to[3] = uint8_t(alpha / 4);
    }
  }
  return out;
}
Bytes WriteRgb5A3(PortRemastered::Image image) {
  Bytes out;
  const auto put16 = [&out](uint32_t v) {
    out.push_back(uint8_t(v >> 8));
    out.push_back(uint8_t(v));
  };
  uint32_t levels = 1;
  for (int w = image.width, h = image.height; w > 8 && h > 8; w /= 2, h /= 2) {
    ++levels;
  }
  put16(0), put16(8), put16(uint32_t(image.width)), put16(uint32_t(image.height)), put16(0), put16(levels);
  for (uint32_t level = 0; level < levels; ++level) {
    for (int y = 0; y < image.height; y += 4) {
      for (int x = 0; x < image.width; x += 4) {
        for (int i = 0; i < 16; ++i) {
          const int px = std::min(x + i % 4, image.width - 1), py = std::min(y + i / 4, image.height - 1);
          const uint8_t* const p = &image.rgba[(size_t(py) * size_t(image.width) + size_t(px)) * 4];
          put16(p[3] >= 240 ? 0x8000u | uint32_t(p[0] >> 3) << 10 | uint32_t(p[1] >> 3) << 5 | uint32_t(p[2] >> 3)
                            : uint32_t(p[3] >> 5) << 12 | uint32_t(p[0] >> 4) << 8 | uint32_t(p[1] >> 4) << 4 | uint32_t(p[2] >> 4));
        }
      }
    }
    if (level + 1 < levels) {
      image = Half(image);
    }
  }
  return out;
}
// `picture` with every smaller size, without which its lines crawl when it is not seen close, and the
// light from above on the slopes of `relief` (IA8), which the game has bend its shine.
void FinishTexture(Bytes& picture, const Bytes& relief) {
  PortRemastered::Image image;
  const uint32_t format = Reader{picture}.U32(0);
  if (!ReadTexels(picture, image)) {
    return;
  }
  const Reader slopes{relief};
  const int wide = int(slopes.U16(4)), high = int(slopes.U16(6));
  if (relief.size() > 12 && slopes.U32(0) == 3 && wide >= 4 && high >= 4) {
    for (int y = 0; y < image.height; ++y) {
      for (int x = 0; x < image.width; ++x) {
        const int sx = x * wide / image.width, sy = y * high / image.height;
        const size_t texel = (size_t(sy / 4) * size_t((wide + 3) / 4) + size_t(sx / 4)) * 16 + size_t(sy % 4 * 4 + sx % 4);
        const float lean = float(slopes.U8(12 + texel * 2 + 1)) / 128.f - 1.f; // up and down the picture
        uint8_t* const p = &image.rgba[(size_t(y) * size_t(image.width) + size_t(x)) * 4];
        for (int k = 0; k < 3; ++k) {
          p[k] = uint8_t(std::clamp(float(p[k]) * (1.f + 0.45f * lean) + 26.f * std::max(lean, 0.f), 0.f, 255.f));
        }
      }
    }
  }
  picture = format == 10 ? PortRemastered::EncodeTxtrCmpr(image, false) : WriteRgb5A3(std::move(image));
}
// A plain grey one.
Bytes Grey(uint32_t level) {
  PortRemastered::Image image;
  image.width = image.height = 8;
  image.rgba.assign(8 * 8 * 4, uint8_t(level));
  return PortRemastered::EncodeTxtrCmpr(image, false);
}

// Prime's name for a bone of these, by the part of the body its own ends in.
const char* PrimeName(const std::string& name) {
  static constexpr const char* kNames[][2] = {
      {"MOT_hips", "Skeleton_Root"}, {"MOT_waist", "Spine_1"}, {"MOT_chest", "Spine_2"}, {"MOT_neck", "Neck_1"},
      {"MOT_head", "Head_1"}, {"MOT_l_shld", "L_collar"}, {"MOT_l_bicep1", "L_shoulder"}, {"MOT_l_fore1", "L_elbow"},
      {"MOT_l_hand", "L_wrist"}, {"MOT_r_shld", "R_collar"}, {"MOT_r_bicep1", "R_shoulder"}, {"MOT_r_fore1", "R_elbow"},
      {"MOT_r_hand", "R_wrist"}, {"MOT_l_hip", "L_hip"}, {"MOT_l_shin", "L_knee"}, {"MOT_l_foot", "L_ankle"},
      {"MOT_l_toe", "L_ball"}, {"MOT_r_hip", "R_hip"}, {"MOT_r_shin", "R_knee"}, {"MOT_r_foot", "R_ankle"},
      {"MOT_r_toe", "R_ball"},
      {"MOTsamuships", "Skeleton_Root"}, {"MOTsamuswaist", "Spine_1"}, {"MOTsamuschest", "Spine_2"},
      {"MOTsamusneck", "Neck_1"}, {"MOTsamushead", "Head_1"}, {"MOTsamuslshld", "L_collar"},
      {"MOTsamuslarm", "L_shoulder"}, {"MOTsamuslfore", "L_elbow"}, {"MOTsamuslhand", "L_wrist"},
      {"MOTsamusrshld", "R_collar"}, {"MOTsamusrarm", "R_shoulder"}, {"MOTsamusrfore", "R_elbow"},
      {"MOTgeninrhand", "R_wrist"}, {"MOTsamuslhip", "L_hip"}, {"MOTsamuslshin", "L_knee"},
      {"MOTsamuslfoot", "L_ankle"}, {"MOTsamusltoe", "L_ball"}, {"MOTsamusrhip", "R_hip"},
      {"MOTsamusrshin", "R_knee"}, {"MOTsamusrfoot", "R_ankle"}, {"MOTsamusrtoe", "R_ball"},
      {"MOTzebeships", "Skeleton_Root"}, {"MOTzebeswaist", "Spine_1"}, {"MOTzebeschest", "Spine_2"},
      {"MOTzebesneck", "Neck_1"}, {"MOTzebeshead", "Head_1"}, {"MOTzebeslarm", "L_shoulder"},
      {"MOTzebeslhasamiup", "L_elbow"}, {"MOTzebesrarm", "R_shoulder"}, {"MOTzebesrhasamiup", "R_elbow"},
      {"MOTzebeslhip", "L_hip"}, {"MOTzebeslshin", "L_knee"}, {"MOTzebeslfoot", "L_ankle"}, {"MOTzebesltoe", "L_ball"},
      {"MOTzebesrhip", "R_hip"}, {"MOTzebesrshin", "R_knee"}, {"MOTzebesrfoot", "R_ankle"}, {"MOTzebesrtoe", "R_ball"},
  };
  for (const auto& entry : kNames) {
    if (name == entry[0]) {
      return entry[1];
    }
  }
  return nullptr;
}

struct Character {
  const char *file, *model;
  bool grip;          // holds a gun with the palm down: the forearm turns until the gun is upright
  const char* hide;   // the parts not drawn, by their bones, each between commas
  const char* ball = nullptr;
};
// SDW is the shape that casts the shadow; Zero Suit Samus has her hand twice, empty and on the gun, which
// is also in its holster.
constexpr Character kCharacters[] = {
    {"0", "samus_normal", false, ",SDW,", "morph_ball_normal"},
    {"335", "samus_barrier", false, ",SDW,", "morph_ball_barrier"},
    {"1", "zero_samus", true, ",SDW,zero_hand,zero_holster_gun,zero_met,polymsh1781,polymsh_detached1,polymsh_detached,"},
    {"13", "base_soldier_adam", true, ",SDW,gf_freeze_gun,gf_machine_gun_hold,"},
    {"11", "base_soldier_m", true, ",SDW,gf_freeze_gun,gf_machine_gun,"},
    {"12", "base_soldier_l", true, ",SDW,gf_freeze_gun,"},
    {"17", "mb", true, ",SDW,"}, // with Zero Suit Samus' right hand and pistol
    {"70", "zebes_cyborg", false, ",SDW,"},
};
static_assert(std::size(kCharacters) == size_t(kCount));
// Samus' arm cannon is a model of its own, from her right elbow on; without the missile launcher's jaws.
constexpr const char *kCannonFile = "673", *kCannon = "samus_rifle";
constexpr const char* kCannonHide = ",m_01,m_02,m_03,m_04,sm_01,sm_02,sm_03,sm_04,polymsh398,polymsh399,";

bool Hidden(const std::string& hide, const std::string& bone) { return hide.find("," + bone + ",") != std::string::npos; }

class Builder {
public:
  Builder(const Io& io, int number) : m_io(io), m_number(number) { model.sets.resize(1); }
  Model model;
  std::function<void(const std::string& texture, uint8_t* rgb)> tint; // changes the textures read

  // `source`'s parts, Z up and +Y forward. `held`: all of it on that bone's group, moved by `shift`.
  // `only`: just the parts of those bones. `leave`: the triangles not to take, by their part's bone and where
  // they are.
  bool Add(const Bytes& data, const Source& source, const std::string& hide, int held, const float (&shift)[3],
           std::string* error, const std::string& only = "",
           const std::function<bool(const std::string& bone, const float* place)>& leave = {}) {
    std::map<uint32_t, int> byMatrix;
    for (size_t i = 0; i < source.bones.size(); ++i) {
      byMatrix.emplace(source.bones[i].matrix, int(i));
    }
    std::map<uint32_t, int> groups;
    std::map<std::tuple<int, uint32_t, int>, uint32_t> positions, normals;
    std::map<std::pair<int, uint32_t>, uint32_t> uvs;
    for (const Part& part : source.parts) {
      if (part.texture.empty() || part.uvs < 0 || part.triangles.empty() || part.shadow || Hidden(hide, part.bone) ||
          (!only.empty() && !Hidden(only, part.bone))) {
        continue;
      }
      const auto from = source.positions.find(part.positions), ways = source.normals.find(part.normals), maps = source.uvs.find(part.uvs);
      if (from == source.positions.end() || ways == source.normals.end() || maps == source.uvs.end()) {
        return Fail(error, "an array is missing");
      }
      uint32_t material = 0;
      if (!Material(data, part, material, error)) {
        return false;
      }
      PortPrime3Suits::Surface surface;
      surface.material = material;
      std::vector<Vertex> list;
      // A corner in place: its group, and where its position and normal are in the model.
      const auto place = [&](const Corner& corner, Vertex& vertex) {
        const auto mix = source.mixes.find(corner.matrix);
        const auto bone = byMatrix.find(corner.matrix);
        const auto [group, fresh] = groups.emplace(corner.matrix, held >= 0 ? held : int(model.groups.size()));
        if (fresh && held < 0) {
          std::vector<PortPrime3Suits::Weight> weights;
          if (mix != source.mixes.end()) {
            for (const auto& [matrix, weight] : mix->second) {
              const auto found = byMatrix.find(matrix);
              if (found == byMatrix.end()) {
                return false;
              }
              weights.push_back({uint32_t(found->second), weight});
            }
          } else if (bone != byMatrix.end()) {
            weights.push_back({uint32_t(bone->second), 1.f});
          }
          if (weights.empty()) {
            return false;
          }
          model.groups.push_back(std::move(weights));
        }
        vertex.group = group->second;
        const Numbers &p = from->second, &n = ways->second, &t = maps->second;
        if ((size_t(corner.position) + 1) * 3 > p.values.size() || (size_t(corner.normal) + 1) * 3 > n.values.size() ||
            (size_t(corner.uv) + 1) * 2 > t.values.size()) {
          return false;
        }
        // What one bone moves is written from that bone, what several do in the model.
        const auto put = [&](const float* v, bool way, std::vector<float>& to) {
          float in[3] = {v[0], v[1], v[2]};
          if (mix == source.mixes.end() && bone != byMatrix.end()) {
            const Bone& b = source.bones[size_t(bone->second)];
            for (size_t k = 0; k < 3; ++k) {
              in[k] = b.turn[k * 3] * v[0] + b.turn[k * 3 + 1] * v[1] + b.turn[k * 3 + 2] * v[2] + (way ? 0.f : b.at[k]);
            }
          }
          for (size_t k = 0; k < 3; ++k) {
            in[k] += way ? 0.f : shift[k];
          }
          const float size = way ? std::max(std::sqrt(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]), 1e-6f) : 1.f;
          to.insert(to.end(), {-in[0] / size, in[2] / size, in[1] / size});
        };
        const auto [position, newPosition] =
            positions.emplace(std::make_tuple(part.positions, corner.position, int(corner.matrix)), uint32_t(model.positions.size() / 3));
        if (newPosition) {
          put(&p.values[size_t(corner.position) * 3], false, model.positions);
        }
        const auto [normal, newNormal] =
            normals.emplace(std::make_tuple(part.normals, corner.normal, int(corner.matrix)), uint32_t(model.normals.size() / 3));
        if (newNormal) {
          put(&n.values[size_t(corner.normal) * 3], true, model.normals);
        }
        const auto [uv, newUv] = uvs.emplace(std::pair{part.uvs, corner.uv}, uint32_t(model.uvs.size() / 2));
        if (newUv) {
          model.uvs.insert(model.uvs.end(), t.values.begin() + std::ptrdiff_t(corner.uv) * 2, t.values.begin() + std::ptrdiff_t(corner.uv) * 2 + 2);
        }
        vertex.position = position->second;
        vertex.normal = normal->second;
        vertex.uv = uv->second;
        return true;
      };
      for (const auto& corners : part.triangles) {
        Vertex v[3];
        for (size_t c = 0; c < 3; ++c) {
          if (!place(corners[c], v[c])) {
            return Fail(error, "a vertex is not understood");
          }
        }
        if (leave && leave(part.bone, &model.positions[size_t(v[0].position) * 3])) {
          continue;
        }
        // As Prime's own: counterclockwise from where the normals point.
        const auto at = [&](int c, size_t k) { return model.positions[size_t(v[c].position) * 3 + k]; };
        float along = 0.f;
        for (size_t k = 0; k < 3; ++k) {
          const size_t a = (k + 1) % 3, b = (k + 2) % 3;
          const float face = (at(1, a) - at(0, a)) * (at(2, b) - at(0, b)) - (at(1, b) - at(0, b)) * (at(2, a) - at(0, a));
          for (int c = 0; c < 3; ++c) {
            along += face * model.normals[size_t(v[c].normal) * 3 + k];
          }
        }
        if (along < 0.f) {
          std::swap(v[1], v[2]);
        }
        list.insert(list.end(), {v[0], v[1], v[2]});
        if (part.bothSides) {
          list.insert(list.end(), {v[0], v[2], v[1]});
        }
      }
      for (size_t start = 0; start < list.size(); start += 30000) {
        surface.primitives.emplace_back(
            uint8_t(0x90), std::vector<Vertex>(list.begin() + std::ptrdiff_t(start),
                                               list.begin() + std::ptrdiff_t(std::min(start + 30000, list.size()))));
      }
      model.surfaces.push_back(std::move(surface));
    }
    // The hair and lashes, cut out of their planes, go last.
    std::stable_sort(model.surfaces.begin(), model.surfaces.end(), [&](const auto& a, const auto& b) {
      return (model.sets[0][a.material].cutout != 0) < (model.sets[0][b.material].cutout != 0);
    });
    return !model.surfaces.empty() || Fail(error, "nothing to draw in it");
  }

  PortCharacterArms::Io Arms() const {
    PortCharacterArms::Io io;
    io.retail = m_io.retail;
    io.write = m_io.write;
    io.picture = [this](uint32_t id, Bytes& out) {
      const auto found = m_pictures.find(id);
      out = found != m_pictures.end() ? found->second : Bytes();
      return found != m_pictures.end();
    };
    return io;
  }

  // Its materials whose texture's name starts with that.
  std::set<uint32_t> Named(const std::string& start) const {
    std::set<uint32_t> out;
    for (const auto& [key, material] : m_materials) {
      if (std::get<1>(key).rfind(start, 0) == 0) {
        out.insert(material);
      }
    }
    return out;
  }

private:
  bool Material(const Bytes& data, const Part& part, uint32_t& out, std::string* error) {
    const std::string& texture = part.texture;
    const auto key = std::make_tuple(data.data(), texture, part.shine, part.relief);
    if (const auto found = m_materials.find(key); found != m_materials.end()) {
      out = found->second;
      return true;
    }
    Bytes picture;
    bool clear = false;
    if (!ReadTexture(data, texture, picture, clear)) {
      return Fail(error, "texture " + texture + " not understood");
    }
    Bytes relief, shine;
    bool ignored = false;
    if (!part.relief.empty() && !ReadTexture(data, part.relief, relief, ignored)) {
      relief.clear();
    }
    if (tint) {
      PortRemastered::Image image;
      if (ReadTexels(picture, image)) {
        for (size_t i = 0; i + 3 < image.rgba.size(); i += 4) {
          tint(texture, &image.rgba[i]);
        }
        picture = WriteRgb5A3(std::move(image));
      }
    }
    FinishTexture(picture, relief);
    const uint32_t id = PortModelVariant::Id(0x4F54484D, m_number << 8 | int(m_materials.size())); // "OTHM"
    if (m_io.retailId(id) || !m_io.write(Hex8(id) + ".TXTR", picture)) {
      return Fail(error, "could not write texture " + Hex8(id));
    }
    m_pictures[id] = std::move(picture);
    PortPrime3Suits::Material material;
    material.color = id;
    material.cutout = clear ? id : 0;
    // The shine: a grey picture of the lights round it, on black.
    if (!clear && !part.shine.empty() && ReadTexture(data, part.shine, shine, ignored) && shine.size() > 12 && shine[3] == 1) {
      const auto [least, most] = std::minmax_element(shine.begin() + 12, shine.end());
      if (*least < 16 && *most > 48) {
        const auto add = [&](int which, Bytes made) -> uint32_t {
          const uint32_t own = PortModelVariant::Id(0x4F54484D, m_number << 8 | which | int(m_materials.size()));
          if (m_io.retailId(own) || !m_io.write(Hex8(own) + ".TXTR", made)) {
            return 0;
          }
          m_pictures[own] = std::move(made);
          return own;
        };
        const uint32_t strength = std::min(255u, 120u * 255u / uint32_t(*most));
        material.mask = add(0x40, Grey(strength));
        material.reflection = add(0x80, shine);
        if (material.mask == 0 || material.reflection == 0) {
          return Fail(error, "could not write the shine of " + texture);
        }
      }
    }
    // A visor is nothing but what it reflects: that picture by the normals, on black.
    if (texture.find("baiza_kankyo") != std::string::npos) {
      const uint32_t dark = PortModelVariant::Id(0x4F54484D, m_number << 8 | 0x40 | int(m_materials.size()));
      const uint32_t whole = PortModelVariant::Id(0x4F54484D, m_number << 8 | 0x80 | int(m_materials.size()));
      m_pictures[dark] = Grey(28);
      m_pictures[whole] = Grey(235);
      if (m_io.retailId(dark) || m_io.retailId(whole) || !m_io.write(Hex8(dark) + ".TXTR", m_pictures[dark]) ||
          !m_io.write(Hex8(whole) + ".TXTR", m_pictures[whole])) {
        return Fail(error, "could not write the visor");
      }
      material = {};
      material.color = dark;
      material.mask = whole;
      material.reflection = id;
    }
    out = m_materials[key] = uint32_t(model.sets[0].size());
    model.sets[0].push_back(material);
    return true;
  }
  const Io& m_io;
  int m_number;
  std::map<std::tuple<const uint8_t*, std::string, std::string, std::string>, uint32_t> m_materials;
  std::map<uint32_t, Bytes> m_pictures;
};

bool Convert(const Io& io, int number, std::string* error) {
  const Character& character = kCharacters[number - 1];
  Bytes data, cannonData, handData;
  Source source, cannon;
  if (!io.file(character.file, data)) {
    return Fail(error, std::string("there is no file ") + character.file);
  }
  if (!ReadModel(data, character.model, source, error)) {
    return false;
  }
  Builder body(io, number);
  constexpr float kNone[3] = {};
  // Melissa's right hand gives way to one that holds a pistol.
  const bool lent = number == 7;
  const auto rightHand = [](const std::string& bone, const float* place) { return bone == "mb_hand" && place[0] > 0.f; };
  if (!body.Add(data, source, character.hide, -1, kNone, error, "", lent ? rightHand : std::function<bool(const std::string&, const float*)>())) {
    return false;
  }
  int wrist = -1, elbow = -1;
  for (size_t i = 0; i < source.bones.size(); ++i) {
    const char* const name = PrimeName(source.bones[i].name);
    wrist = name != nullptr && std::strcmp(name, "R_wrist") == 0 ? int(i) : wrist;
    elbow = name != nullptr && std::strcmp(name, "R_elbow") == 0 ? int(i) : elbow;
  }
  if (elbow < 0) {
    return Fail(error, "no right arm");
  }
  const uint32_t hand = uint32_t(wrist >= 0 ? wrist : elbow);
  Model& model = body.model;
  if (character.ball != nullptr) {
    if (!io.file(kCannonFile, cannonData) || !ReadModel(cannonData, kCannon, cannon, error)) {
      return Fail(error, "there is no arm cannon");
    }
    const int group = int(model.groups.size());
    // Made around the elbow, it is the forearm too.
    model.groups.push_back({{uint32_t(elbow), 1.f}});
    if (!body.Add(cannonData, cannon, kCannonHide, group, source.bones[size_t(elbow)].at, error)) {
      return false;
    }
  }

  if (lent) {
    Source zero;
    if (!io.file(kCharacters[2].file, handData) || !ReadModel(handData, kCharacters[2].model, zero, error)) {
      return Fail(error, "there is no hand for the pistol");
    }
    const auto from = std::find_if(zero.bones.begin(), zero.bones.end(), [](const Bone& bone) {
      const char* const name = PrimeName(bone.name);
      return name != nullptr && std::strcmp(name, "R_wrist") == 0;
    });
    if (from == zero.bones.end() || wrist < 0) {
      return Fail(error, "no right hand");
    }
    // Its glove in the colour of her skin, by how light each spot of it is.
    float skin[3] = {}, count = 0.f;
    Bytes picture;
    bool clear = false;
    PortRemastered::Image image;
    if (!ReadTexture(data, "mb_hand", picture, clear) || !ReadTexels(picture, image)) {
      return Fail(error, "no skin");
    }
    const auto light = [](const uint8_t* c) { return 0.3f * float(c[0]) + 0.59f * float(c[1]) + 0.11f * float(c[2]); };
    for (size_t i = 0; i + 3 < image.rgba.size(); i += 4) {
      if (light(&image.rgba[i]) > 90.f && image.rgba[i] > image.rgba[i + 2] + 12) {
        for (size_t k = 0; k < 3; ++k) {
          skin[k] += float(image.rgba[i + k]);
        }
        count += 1.f;
      }
    }
    if (count > 0.f) {
      body.tint = [&](const std::string& texture, uint8_t* rgb) {
        if (texture != "zero_body_all") {
          return;
        }
        const float shade = std::clamp(0.62f + 0.38f * light(rgb) / 118.f, 0.f, 1.12f);
        for (size_t k = 0; k < 3; ++k) {
          rgb[k] = uint8_t(std::clamp(skin[k] / count * shade, 0.f, 255.f));
        }
      };
    }
    const int group = int(model.groups.size());
    model.groups.push_back({{hand, 1.f}});
    const float* const at = source.bones[hand].at;
    const float shift[3] = {at[0] - from->at[0], at[1] - from->at[1], at[2] - from->at[2]};
    const bool added = body.Add(handData, zero, "", group, shift, error, ",zero_hand_gun,zero_gun,");
    body.tint = {};
    if (!added) {
      return false;
    }
  }

  // The bones, from the floor up: these have their hips at the origin.
  float floor = 1e9f;
  for (size_t i = 2; i < model.positions.size(); i += 3) {
    floor = std::min(floor, model.positions[i]);
  }
  for (size_t i = 2; i < model.positions.size(); i += 3) {
    model.positions[i] -= floor;
  }
  std::vector<PortEchoesSuits::EchoesJoint> joints;
  std::vector<std::vector<float>> heads;
  for (size_t i = 0; i < source.bones.size(); ++i) {
    const Bone& bone = source.bones[i];
    const char* const name = bone.parent < 0 ? "Skeleton_Root" : PrimeName(bone.name);
    joints.push_back({uint32_t(i), bone.parent < 0 ? 0xFFFFFFFFu : uint32_t(bone.parent), name != nullptr ? name : bone.name});
    heads.push_back({-bone.at[0], bone.at[2], bone.at[1] - floor});
  }
  const auto below = [&](uint32_t joint, uint32_t top) {
    for (size_t depth = 0; depth < joints.size() && joint < joints.size(); ++depth) {
      if (joint == top) {
        return true;
      }
      joint = joints[joint].parent;
    }
    return false;
  };
  std::vector<int> groupOf(model.positions.size() / 3, -1), groupOfNormal(model.normals.size() / 3, -1);
  std::vector<uint32_t> positionOf(model.normals.size() / 3, 0);
  for (const auto& surface : model.surfaces) {
    for (const auto& primitive : surface.primitives) {
      for (const Vertex& vertex : primitive.second) {
        groupOf[vertex.position] = vertex.group;
        groupOfNormal[vertex.normal] = vertex.group;
        positionOf[vertex.normal] = vertex.position;
      }
    }
  }
  const auto share = [&](int group, uint32_t top) {
    float sum = 0.f;
    for (const auto& weight : group >= 0 ? model.groups[size_t(group)] : std::vector<PortPrime3Suits::Weight>()) {
      sum += below(weight.joint, top) ? weight.weight : 0.f;
    }
    return sum;
  };
  // The arm lies along +X with its palm down. To hold a gun upright its thumb goes up, the forearm twisting
  // on the way as a real one does.
  if (character.grip) {
    const std::vector<float> &from = heads[size_t(elbow)], &to = heads[hand];
    const std::vector<float> before = model.positions;
    const auto turn = [&](const float* place, float* v, bool way, float part) {
      const float along = std::clamp((place[0] - from[0]) / (to[0] - from[0]), 0.f, 1.f);
      const float angle = 1.57079633f * along * along * (3.f - 2.f * along) * part;
      const float y = way ? 0.f : from[1] + (to[1] - from[1]) * along, z = way ? 0.f : from[2] + (to[2] - from[2]) * along;
      const float a = v[1] - y, b = v[2] - z;
      v[1] = y + a * std::cos(angle) - b * std::sin(angle);
      v[2] = z + a * std::sin(angle) + b * std::cos(angle);
    };
    for (size_t i = 0; i < groupOf.size(); ++i) {
      turn(&before[i * 3], &model.positions[i * 3], false, share(groupOf[i], uint32_t(elbow)));
    }
    for (size_t i = 0; i < groupOfNormal.size(); ++i) {
      turn(&before[size_t(positionOf[i]) * 3], &model.normals[i * 3], true, share(groupOfNormal[i], uint32_t(elbow)));
    }
  }
  // Zero Suit Samus' pistol by itself, from the middle of the hand that holds it: the barrel along +Y.
  if (number == 3) {
    const std::set<uint32_t> metal = body.Named("zero_samus_gun");
    std::set<uint32_t> ofGun;
    Model pistol = model;
    pistol.surfaces.clear();
    for (const auto& surface : model.surfaces) {
      if (metal.count(surface.material) == 0) {
        continue;
      }
      pistol.surfaces.push_back(surface);
      for (const auto& primitive : surface.primitives) {
        for (const Vertex& vertex : primitive.second) {
          ofGun.insert(vertex.position);
        }
      }
    }
    constexpr float kFist = 0.095f; // as PortCharacterArms'
    float end = -1e9f, low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f};
    for (int pass = 0; pass < 2; ++pass) {
      for (size_t i = 0; i < groupOf.size(); ++i) {
        const float* const p = &model.positions[i * 3];
        if (share(groupOf[i], hand) < 0.99f || ofGun.count(uint32_t(i)) != 0) {
          continue;
        }
        end = pass == 0 ? std::max(end, p[0]) : end;
        for (size_t k = 0; k < 3 && pass == 1 && p[0] >= end - kFist; ++k) {
          low[k] = std::min(low[k], p[k]);
          high[k] = std::max(high[k], p[k]);
        }
      }
    }
    // Only what it uses of the arrays.
    std::map<uint32_t, uint32_t> places, ways;
    std::vector<float> positions, normals;
    const auto lay = [](const std::vector<float>& from, uint32_t i, const float (&origin)[3], std::vector<float>& to) {
      const float p[3] = {from[size_t(i) * 3] - origin[0], from[size_t(i) * 3 + 1] - origin[1], from[size_t(i) * 3 + 2] - origin[2]};
      to.insert(to.end(), {-p[1], p[0], p[2]});
      return uint32_t(to.size() / 3 - 1);
    };
    const float middle[3] = {(low[0] + high[0]) / 2.f, (low[1] + high[1]) / 2.f, (low[2] + high[2]) / 2.f};
    for (auto& surface : pistol.surfaces) {
      for (auto& primitive : surface.primitives) {
        for (Vertex& vertex : primitive.second) {
          if (places.count(vertex.position) == 0) {
            places[vertex.position] = lay(model.positions, vertex.position, middle, positions);
          }
          if (ways.count(vertex.normal) == 0) {
            ways[vertex.normal] = lay(model.normals, vertex.normal, kNone, normals);
          }
          vertex = {places[vertex.position], ways[vertex.normal], vertex.uv, -1};
        }
      }
    }
    pistol.positions = std::move(positions);
    pistol.normals = std::move(normals);
    pistol.groups.clear();
    PortEchoesSuits::PrimeCmdl cmdl;
    Bytes none;
    if (pistol.surfaces.empty()) {
      return Fail(error, "no pistol");
    }
    if (!PortPrime3Suits::Write(pistol, [](uint64_t id) { return uint32_t(id); }, cmdl, none, error)) {
      return false;
    }
    if (io.retailId(PistolId()) || !io.write(Hex8(PistolId()) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl))) {
      return Fail(error, "could not write the pistol");
    }
  }
  // The muzzle: the middle of where the right arm, or what it holds, ends.
  {
    float end = -1e9f, low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (int pass = 0; pass < 2; ++pass) {
      for (size_t i = 0; i < groupOf.size(); ++i) {
        const float* const p = &model.positions[i * 3];
        if (share(groupOf[i], character.ball != nullptr ? uint32_t(elbow) : hand) < 0.99f) {
          continue;
        }
        if (pass == 0) {
          end = std::max(end, p[0]);
        } else if (p[0] > end - 0.03f) {
          for (size_t k = 0; k < 2; ++k) {
            low[k] = std::min(low[k], p[k + 1]);
            high[k] = std::max(high[k], p[k + 1]);
          }
        }
      }
    }
    joints.push_back({uint32_t(source.bones.size()), uint32_t(elbow), "GUN_LCTR"});
    heads.push_back({end, (low[0] + high[0]) / 2.f, (low[1] + high[1]) / 2.f});
  }

  std::set<uint32_t> skeletons;
  for (const auto& dark : PortEchoesSuits::kDarkBodies) {
    if (!skeletons.insert(dark.cinf).second) {
      continue;
    }
    Bytes bones, cinf, cskr;
    PortDread::PrimeSkeleton prime, own;
    PortEchoesSuits::PrimeCmdl cmdl;
    Model fit = model;
    if (!io.retail(kCINF, dark.cinf, bones) || !PortDread::ParseCinf(bones.data(), bones.size(), prime, error) ||
        !PortPrime3Suits::Reskin(fit, joints, heads, prime, &own, error) ||
        !PortDread::PatchCinfHeads(bones.data(), bones.size(), own, cinf, error) ||
        !PortPrime3Suits::Write(fit, [](uint64_t id) { return uint32_t(id); }, cmdl, cskr, error)) {
      return false;
    }
    const uint32_t bodyId = BodyId(dark.cinf, number), skinId = SkinId(dark.cinf, number);
    const uint32_t cinfId = PortPrime3Suits::SkeletonId(bodyId);
    if (io.retailId(bodyId) || io.retailId(skinId) || io.retailId(cinfId)) {
      return Fail(error, "an output id is a Prime resource");
    }
    if (!io.write(Hex8(bodyId) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl)) || !io.write(Hex8(skinId) + ".CSKR", cskr) ||
        !io.write(Hex8(cinfId) + ".CINF", cinf)) {
      return Fail(error, "could not write the body");
    }
    if (skeletons.size() == 1 &&
        !PortCharacterArms::WriteArms(body.Arms(), bodyId, {std::move(cmdl), std::move(cskr), std::move(own)},
                                      character.grip ? PortCharacterArms::kGun_Level : PortCharacterArms::kGun_Own, error)) {
      return false;
    }
  }

  if (character.ball != nullptr) {
    Builder ball(io, 32 + number);
    if (!ReadModel(data, character.ball, source, error) || !ball.Add(data, source, "", -1, kNone, error)) {
      return false;
    }
    // Other M's is smaller next to its Samus.
    float reach = 0.01f;
    for (const float v : ball.model.positions) {
      reach = std::max(reach, std::fabs(v));
    }
    for (float& v : ball.model.positions) {
      v *= 0.52f / reach;
    }
    PortHunters::Io write;
    write.retail = io.retail;
    write.write = io.write;
    if (!PortHunters::WriteBalls(write, ball.model, BallKey(number), error)) {
      return false;
    }
  }
  return true;
}
} // namespace

bool Import(const Io& io, size_t& characters, std::string& error) {
  characters = 0;
  for (int number = 1; number <= kCount; ++number) {
    if (io.cancelled && io.cancelled()) {
      error = "Cancelled.";
      return false;
    }
    if (io.progress) {
      io.progress(size_t(number - 1), size_t(kCount));
    }
    std::string why;
    if (!Convert(io, number, &why)) {
      error = std::string(kNames[number - 1]) + ": " + why + ".";
      return false;
    }
    if (io.log) {
      io.log(std::string("other m: ") + kNames[number - 1]);
    }
    ++characters;
  }
  return true;
}

} // namespace PortOtherM
