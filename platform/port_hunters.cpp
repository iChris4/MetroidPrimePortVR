// Metroid Prime Hunters' models as Prime's. See port_hunters.h.

#include "port_hunters.h"
#include "port_gun_moves.h"

#include "port_bytes.h"
#include "port_character_arms.h"
#include "port_character_arms_mod.h"
#include "port_dread_samus_mod.h"
#include "port_echoes_suits.h"
#include "port_echoes_suits_mod.h"
#include "port_hunters_mod.h"
#include "port_prime3_suits.h"
#include "port_prime3_suits_mod.h"
#include "port_remastered_image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <tuple>

namespace PortHunters {
namespace {
using Bytes = std::vector<uint8_t>;
using PortPrime3Suits::Model;
using PortPrime3Suits::Vertex;
using PortRemastered::Image;

constexpr uint32_t kCMDL = 0x434D444C, kCSKR = 0x43534B52, kCINF = 0x43494E46, kANCS = 0x414E4353;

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
std::string Lower(std::string text) {
  for (char& c : text) {
    c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
  }
  return text;
}
// The DS is little-endian, its archives' tables big-endian. Past the end reads 0.
uint32_t L16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 : 0; }
uint32_t L32(const Bytes& b, size_t at) { return L16(b, at) | L16(b, at + 2) << 16; }
uint32_t B32(const Bytes& b, size_t at) { return at + 4 <= b.size() ? port::ReadBE32(b.data() + at) : 0; }
float Fixed(uint32_t value) { return float(int32_t(value)) / 4096.f; }
void Set32(Bytes& out, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    out[at + size_t(i)] = uint8_t(value >> (24 - 8 * i));
  }
}

// The DS BIOS' LZ77.
bool Inflate(const Bytes& in, Bytes& out) {
  const uint32_t head = L32(in, 0), size = head >> 8;
  if ((head & 0xFF) != 0x10 || size > (16u << 20)) {
    return false;
  }
  out.clear();
  out.reserve(size);
  size_t at = 4;
  while (out.size() < size) {
    if (at >= in.size()) {
      return false;
    }
    const uint32_t flags = in[at++];
    for (int bit = 7; bit >= 0 && out.size() < size; --bit) {
      if ((flags >> bit & 1) == 0) {
        if (at >= in.size()) {
          return false;
        }
        out.push_back(in[at++]);
        continue;
      }
      if (at + 2 > in.size()) {
        return false;
      }
      const uint32_t pair = uint32_t(in[at]) << 8 | in[at + 1];
      at += 2;
      const size_t back = (pair & 0xFFF) + 1;
      if (back > out.size()) {
        return false;
      }
      for (uint32_t i = 0; i < (pair >> 12) + 3; ++i) {
        out.push_back(out[out.size() - back]);
      }
    }
  }
  return true;
}

// A file of an archive ("SNDFILE").
bool FromArchive(const Bytes& archive, const std::string& name, Bytes& out) {
  Bytes data;
  if (!Inflate(archive, data)) {
    data = archive;
  }
  if (data.size() < 32 || std::memcmp(data.data(), "SNDFILE", 8) != 0) {
    return false;
  }
  for (uint32_t i = 0; i < std::min(B32(data, 8), 4096u); ++i) {
    const size_t at = 32 + size_t(i) * 64;
    if (at + 64 > data.size()) {
      return false;
    }
    const char* const text = reinterpret_cast<const char*>(data.data()) + at;
    const uint32_t start = B32(data, at + 32), size = B32(data, at + 40);
    if (Lower(std::string(text, strnlen(text, 32))) == Lower(name)) {
      if (start > data.size() || size > data.size() - start) {
        return false;
      }
      out.assign(data.begin() + start, data.begin() + start + size);
      return true;
    }
  }
  return false;
}

struct Matrix {
  float turn[9] = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
  float at[3] = {};
};
Matrix operator*(const Matrix& a, const Matrix& b) {
  Matrix out;
  for (size_t r = 0; r < 3; ++r) {
    out.at[r] = a.at[r];
    for (size_t c = 0; c < 3; ++c) {
      out.turn[r * 3 + c] = 0.f;
      out.at[r] += a.turn[r * 3 + c] * b.at[c];
      for (size_t k = 0; k < 3; ++k) {
        out.turn[r * 3 + c] += a.turn[r * 3 + k] * b.turn[k * 3 + c];
      }
    }
  }
  return out;
}

struct Material {
  bool lit = false;
  int cull = 0, alpha = 31; // cull 0 neither, 1 front, 2 back
  int palette = -1, texture = -1;
  int repeatX = 1, repeatY = 1; // 0 clamp, 1 repeat, 2 mirror
  int tint[3] = {31, 31, 31};
  int mode = 0;    // 2: see-through
  bool environment = false; // the texture by the normals
};
struct Node {
  std::string name;
  int parent = -1;
  bool billboard = false; // turned to the camera by the game
  Matrix world;
};
struct Corner {
  float position[3] = {}, normal[3] = {}, uv[2] = {}; // the uv in texels
  int node = 0;
};
struct Mesh {
  int material = 0;
  std::vector<std::array<Corner, 3>> triangles; // counterclockwise from the front
};
struct Source {
  std::vector<Material> materials;
  std::vector<Node> nodes;
  std::vector<Mesh> meshes;
};

// The words a geometry command takes; -1 for one these models have no use for.
int CommandSize(uint32_t command) {
  switch (command) {
  case 0x00: case 0x11: case 0x15: case 0x41: return 0;
  case 0x10: case 0x12: case 0x13: case 0x14: case 0x20: case 0x21: case 0x22: case 0x24: case 0x25: case 0x26:
  case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x30: case 0x31: case 0x32: case 0x33: case 0x40: return 1;
  case 0x23: return 2;
  case 0x1B: case 0x1C: return 3;
  case 0x1A: return 9;
  case 0x17: case 0x19: return 12;
  case 0x16: case 0x18: return 16;
  case 0x34: return 32;
  default: return -1;
  }
}

bool ParseList(const Bytes& data, size_t offset, size_t size, float scale, const std::vector<Node>& nodes,
               const std::vector<int>& weights, int meshNode, Mesh& out) {
  if (offset > data.size() || size > data.size() - offset) {
    return false;
  }
  size_t at = offset;
  const size_t end = offset + size;
  const auto half = [](uint32_t v) { return float(int16_t(uint16_t(v))) / 4096.f; };
  const auto ten = [](uint32_t v) { return int32_t((v & 0x3FF) << 22) >> 22; };
  float place[3] = {};
  Corner now;
  now.node = weights.empty() ? meshNode : weights[0];
  uint32_t mode = 0;
  std::vector<Corner> strip;
  const auto finish = [&] {
    const size_t n = strip.size();
    const auto add = [&](size_t a, size_t b, size_t c) { out.triangles.push_back({strip[a], strip[b], strip[c]}); };
    if (mode == 0) {
      for (size_t i = 0; i + 2 < n; i += 3) add(i, i + 1, i + 2);
    } else if (mode == 1) {
      for (size_t i = 0; i + 3 < n; i += 4) {
        add(i, i + 1, i + 2);
        add(i, i + 2, i + 3);
      }
    } else if (mode == 2) {
      for (size_t i = 0; i + 2 < n; ++i) i % 2 == 0 ? add(i, i + 1, i + 2) : add(i + 1, i, i + 2);
    } else {
      for (size_t i = 0; i + 3 < n; i += 2) {
        add(i, i + 1, i + 3);
        add(i, i + 3, i + 2);
      }
    }
    strip.clear();
  };
  while (at + 4 <= end) {
    const uint32_t commands = L32(data, at);
    at += 4;
    for (int c = 0; c < 4; ++c) {
      const uint32_t command = commands >> (8 * c) & 0xFF;
      const int words = CommandSize(command);
      if (words < 0 || at + size_t(words) * 4 > end) {
        return false;
      }
      const uint32_t a = L32(data, at), b = L32(data, at + 4);
      at += size_t(words) * 4;
      if (command == 0x40) {
        mode = a & 3;
        strip.clear();
      } else if (command == 0x41) {
        finish();
      } else if (command == 0x14 && !weights.empty()) {
        if ((a & 31) >= weights.size()) {
          return false;
        }
        now.node = weights[a & 31];
      } else if (command == 0x21) {
        for (int k = 0; k < 3; ++k) {
          now.normal[k] = float(ten(a >> (10 * k))) / 512.f;
        }
      } else if (command == 0x22) {
        now.uv[0] = float(int16_t(uint16_t(a))) / 16.f;
        now.uv[1] = float(int16_t(uint16_t(a >> 16))) / 16.f;
      } else if (command >= 0x23 && command <= 0x28) {
        switch (command) {
        case 0x23: place[0] = half(a); place[1] = half(a >> 16); place[2] = half(b); break;
        case 0x24: for (int k = 0; k < 3; ++k) place[k] = float(ten(a >> (10 * k))) / 64.f; break;
        case 0x25: place[0] = half(a); place[1] = half(a >> 16); break;
        case 0x26: place[0] = half(a); place[2] = half(a >> 16); break;
        case 0x27: place[1] = half(a); place[2] = half(a >> 16); break;
        default: for (int k = 0; k < 3; ++k) place[k] += float(ten(a >> (10 * k))) / 4096.f; break;
        }
        if (now.node < 0 || size_t(now.node) >= nodes.size()) {
          return false;
        }
        const Matrix& world = nodes[size_t(now.node)].world;
        Corner corner = now;
        for (size_t r = 0; r < 3; ++r) {
          corner.position[r] = world.at[r];
          corner.normal[r] = 0.f;
          for (size_t k = 0; k < 3; ++k) {
            corner.position[r] += world.turn[r * 3 + k] * place[k] * scale;
            corner.normal[r] += world.turn[r * 3 + k] * now.normal[k];
          }
        }
        strip.push_back(corner);
      }
    }
  }
  return true;
}

// Where a node is in its parent, as an animation has it.
struct Pose {
  float scale[3], angle[3], at[3]; // turns of a whole
  float yaw = 0.f;                 // and all below it then turned about the vertical through it, in radians
};
using Poses = std::vector<Pose>;

// One animation of a file of them, a Poses for each of its frames (30 to a second).
bool ParseAnimation(const Bytes& data, uint32_t which, size_t nodes, std::vector<Poses>& out, std::string* error) {
  const size_t groups = L32(data, 0);
  const uint32_t count = L16(data, 20);
  const size_t group = which < count ? L32(data, groups + size_t(which) * 4) : 0;
  if (group == 0 || group + 20 > data.size()) {
    return Fail(error, "an animation is missing");
  }
  const uint32_t frames = L32(data, group);
  const size_t tables[3] = {L32(data, group + 4), L32(data, group + 8), L32(data, group + 12)}, at = L32(data, group + 16);
  if (frames == 0 || frames > 1000 || at + nodes * 48 > data.size()) {
    return Fail(error, "animation not understood");
  }
  out.assign(frames, Poses(nodes));
  for (size_t node = 0; node < nodes; ++node) {
    for (size_t part = 0; part < 3; ++part) { // scale, turn, place
      const size_t entry = at + node * 48 + part * 16;
      for (size_t k = 0; k < 3; ++k) {
        const uint32_t blend = data[entry + k], length = L16(data, entry + 4 + k * 2), first = L16(data, entry + 10 + k * 2);
        const auto value = [&](uint32_t i) {
          return part == 1 ? float(L16(data, tables[1] + size_t(first + i) * 2)) / 65536.f
                           : Fixed(L32(data, tables[part] + size_t(first + i) * 4));
        };
        for (uint32_t frame = 0; frame < frames; ++frame) {
          float now;
          const uint32_t last = blend > 1 ? (frames - 1) >> (blend / 2) << (blend / 2) : 0;
          if (length <= 1) {
            now = value(0);
          } else if (blend <= 1) {
            now = value(frame);
          } else if (frame >= last) {
            now = value(length - frames + frame);
          } else {
            const float a = value(frame / blend), share = float(frame % blend) / float(blend);
            float step = value(frame / blend + 1) - a;
            step -= part == 1 ? std::round(step) : 0.f; // the shorter way round
            now = a + step * share;
          }
          Pose& pose = out[frame][node];
          (part == 0 ? pose.scale : part == 1 ? pose.angle : pose.at)[k] = now;
        }
      }
    }
  }
  return true;
}
// Between two of them.
Poses Between(const Poses& a, const Poses& b, float share) {
  Poses out = a;
  for (size_t i = 0; i < a.size(); ++i) {
    for (size_t k = 0; k < 3; ++k) {
      const float turn = b[i].angle[k] - a[i].angle[k];
      out[i].scale[k] += (b[i].scale[k] - a[i].scale[k]) * share;
      out[i].angle[k] += (turn - std::round(turn)) * share;
      out[i].at[k] += (b[i].at[k] - a[i].at[k]) * share;
    }
  }
  return out;
}

// `poses`: the nodes as they are there, not as stored.
bool ParseSource(const Bytes& data, Source& out, std::string* error, const Poses* poses = nullptr) {
  constexpr size_t kMaterial = 132, kNode = 240, kList = 32;
  const float scale = Fixed(L32(data, 4)) * float(1u << std::min(L32(data, 0), 16u));
  const uint32_t materials = L16(data, 72), nodes = L16(data, 74), meshes = L16(data, 96), weights = L16(data, 28);
  const size_t materialAt = L32(data, 16), listAt = L32(data, 20), nodeAt = L32(data, 24), weightAt = L32(data, 32),
               meshAt = L32(data, 36);
  if (data.size() < 100 || materials == 0 || nodes == 0 || nodes > 256 || materials > 256 ||
      materialAt + materials * kMaterial > data.size() || nodeAt + nodes * kNode > data.size() ||
      meshAt + size_t(meshes) * 4 > data.size() || weightAt + size_t(weights) * 4 > data.size()) {
    return Fail(error, "not a Hunters model");
  }
  out = {};
  for (uint32_t i = 0; i < materials; ++i) {
    const size_t at = materialAt + i * kMaterial;
    Material m;
    m.lit = data[at + 64] != 0;
    m.cull = data[at + 65];
    m.alpha = data[at + 66];
    m.palette = int16_t(uint16_t(L16(data, at + 68)));
    m.texture = int16_t(uint16_t(L16(data, at + 70)));
    m.repeatX = data[at + 72];
    m.repeatY = data[at + 73];
    for (size_t k = 0; k < 3; ++k) {
      m.tint[k] = std::min<int>(data[at + 74 + k], 31);
    }
    m.mode = data[at + 88];
    m.environment = L32(data, at + 92) == 2;
    out.materials.push_back(m);
  }
  std::vector<int> owner(meshes, 0);
  for (uint32_t i = 0; i < nodes; ++i) {
    const size_t at = nodeAt + i * kNode;
    Node node;
    const char* const name = reinterpret_cast<const char*>(data.data()) + at;
    node.name.assign(name, strnlen(name, 64));
    node.parent = int16_t(uint16_t(L16(data, at + 64)));
    node.billboard = data[at + 140] != 0;
    const Pose* const pose = poses != nullptr && i < poses->size() ? &(*poses)[i] : nullptr;
    if (node.parent >= int(i)) {
      return Fail(error, "node before its parent");
    }
    const uint32_t count = L16(data, at + 76), first = L16(data, at + 78) / 2;
    for (uint32_t m = 0; m < count && first + m < meshes; ++m) {
      owner[first + m] = int(i);
    }
    float angle[3], s[3], c[3];
    Matrix local;
    for (size_t k = 0; k < 3; ++k) {
      angle[k] = (pose != nullptr ? pose->angle[k] : float(L16(data, at + 92 + k * 2)) / 65536.f) * 6.28318531f;
      s[k] = std::sin(angle[k]);
      c[k] = std::cos(angle[k]);
      local.at[k] = pose != nullptr ? pose->at[k] : Fixed(L32(data, at + 100 + k * 4));
    }
    // About X, then Y, then Z.
    const float turn[9] = {c[1] * c[2], s[0] * s[1] * c[2] - c[0] * s[2], c[0] * s[1] * c[2] + s[0] * s[2],
                           c[1] * s[2], s[0] * s[1] * s[2] + c[0] * c[2], c[0] * s[1] * s[2] - s[0] * c[2],
                           -s[1],       s[0] * c[1],                      c[0] * c[1]};
    for (size_t k = 0; k < 9; ++k) {
      local.turn[k] = turn[k] * (pose != nullptr ? pose->scale[k % 3] : Fixed(L32(data, at + 80 + k % 3 * 4)));
    }
    node.world = node.parent < 0 ? local : out.nodes[size_t(node.parent)].world * local;
    if (pose != nullptr && pose->yaw != 0.f) {
      Matrix about;
      about.turn[0] = about.turn[8] = std::cos(pose->yaw);
      about.turn[2] = std::sin(pose->yaw);
      about.turn[6] = -about.turn[2];
      Matrix turned = about * node.world;
      std::copy_n(node.world.at, 3, turned.at);
      node.world = turned;
    }
    out.nodes.push_back(std::move(node));
  }
  std::vector<int> table;
  for (uint32_t i = 0; i < weights; ++i) {
    table.push_back(int(L32(data, weightAt + size_t(i) * 4)));
  }
  for (uint32_t i = 0; i < meshes; ++i) {
    Mesh mesh;
    mesh.material = int(L16(data, meshAt + size_t(i) * 4));
    const size_t list = listAt + size_t(L16(data, meshAt + size_t(i) * 4 + 2)) * kList;
    if (mesh.material >= int(materials) || list + 8 > data.size() ||
        !ParseList(data, L32(data, list), L32(data, list + 4), scale, out.nodes, table, owner[i], mesh)) {
      return Fail(error, "display list not understood");
    }
    // The glows that are a picture the game turns to the camera would be seen for the squares they are.
    if (owner[i] >= 0 && out.nodes[size_t(owner[i])].billboard) {
      continue;
    }
    out.meshes.push_back(std::move(mesh));
  }
  return true;
}

// The pictures of a model and the file with their texels.
class Pictures {
public:
  Pictures(Bytes table, Bytes texels) : m_table(std::move(table)), m_texels(std::move(texels)) {}
  bool Size(int texture, int& width, int& height) const {
    const size_t at = L32(m_table, 44) + size_t(std::max(texture, 0)) * 40;
    width = int(L16(m_table, at + 2));
    height = int(L16(m_table, at + 4));
    return texture >= 0 && texture < int(L16(m_table, 40)) && width > 0 && height > 0 && width <= 1024 && height <= 1024;
  }
  bool Get(int texture, int palette, Image& out, bool& clear) const {
    if (!Size(texture, out.width, out.height)) {
      return false;
    }
    const size_t at = L32(m_table, 44) + size_t(texture) * 40;
    const uint32_t format = m_table[at];
    const size_t texels = L32(m_table, at + 8);
    const size_t colours = palette >= 0 && palette < int(L16(m_table, 48)) ? L32(m_table, L32(m_table, 52) + size_t(palette) * 16) : 0;
    out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 255);
    clear = format == 4 || format == 6;
    for (size_t i = 0; i < size_t(out.width) * size_t(out.height); ++i) {
      const auto byte = [&](size_t k) { return texels + k < m_texels.size() ? uint32_t(m_texels[texels + k]) : 0u; };
      uint32_t index = 0, alpha = 255, colour;
      switch (format) {
      case 0: index = byte(i / 4) >> (i % 4 * 2) & 3; break;
      case 1: index = byte(i / 2) >> (i % 2 * 4) & 15; break;
      case 2: index = byte(i); break;
      case 4: index = byte(i) & 7; alpha = (byte(i) >> 3) * 255 / 31; break;
      case 6: index = byte(i) & 31; alpha = (byte(i) >> 5) * 255 / 7; break;
      case 5: break;
      default: return false;
      }
      colour = format == 5 ? byte(i * 2) | byte(i * 2 + 1) << 8 : L16(m_texels, colours + size_t(index) * 2);
      for (size_t k = 0; k < 3; ++k) {
        out.rgba[i * 4 + k] = uint8_t((colour >> (5 * k) & 31) * 255 / 31);
      }
      out.rgba[i * 4 + 3] = uint8_t(alpha);
    }
    return true;
  }

private:
  Bytes m_table, m_texels;
};

constexpr int kEnlarged = 4;
// Each pixel as a square: the DS' look under a filter that would blur them together.
Image Squares(const Image& in) {
  Image out;
  out.width = in.width * kEnlarged;
  out.height = in.height * kEnlarged;
  out.rgba.resize(size_t(out.width) * size_t(out.height) * 4);
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      std::copy_n(&in.rgba[(size_t(y / kEnlarged) * size_t(in.width) + size_t(x / kEnlarged)) * 4], 4,
                  &out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4]);
    }
  }
  return out;
}
// The pixels gone: diagonals drawn through (Scale2x, near colours counting as one), then the steps that
// are left softened.
Image Smoothed(const Image& in) {
  Image image = in;
  const auto pixel = [](const Image& from, int x, int y) {
    return &from.rgba[(size_t((y + from.height) % from.height) * size_t(from.width) + size_t((x + from.width) % from.width)) * 4];
  };
  const auto same = [](const uint8_t* a, const uint8_t* b) {
    const int r = a[0] - b[0], g = a[1] - b[1], bl = a[2] - b[2];
    return 2 * r * r + 4 * g * g + 3 * bl * bl < 4000;
  };
  for (int size = 1; size < kEnlarged; size *= 2) {
    Image twice;
    twice.width = image.width * 2;
    twice.height = image.height * 2;
    twice.rgba.resize(size_t(twice.width) * size_t(twice.height) * 4);
    for (int y = 0; y < image.height; ++y) {
      for (int x = 0; x < image.width; ++x) {
        const uint8_t *middle = pixel(image, x, y), *up = pixel(image, x, y - 1), *down = pixel(image, x, y + 1),
                      *left = pixel(image, x - 1, y), *right = pixel(image, x + 1, y);
        const uint8_t* corners[4] = {middle, middle, middle, middle};
        if (!same(up, down) && !same(left, right)) {
          corners[0] = same(left, up) ? left : middle;
          corners[1] = same(up, right) ? right : middle;
          corners[2] = same(left, down) ? left : middle;
          corners[3] = same(down, right) ? right : middle;
        }
        for (int c = 0; c < 4; ++c) {
          uint8_t* const to = &twice.rgba[(size_t(y * 2 + c / 2) * size_t(twice.width) + size_t(x * 2 + c % 2)) * 4];
          for (int k = 0; k < 4; ++k) {
            to[k] = uint8_t((corners[c][k] * 3 + middle[k] + 2) / 4);
          }
        }
      }
    }
    image = std::move(twice);
  }
  for (int pass = 0; pass < 2; ++pass) {
    Image soft = image;
    for (int y = 0; y < image.height; ++y) {
      for (int x = 0; x < image.width; ++x) {
        static constexpr int kShare[3] = {1, 2, 1};
        for (int k = 0; k < 4; ++k) {
          int sum = 8;
          for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
              sum += pixel(image, x + dx, y + dy)[k] * kShare[dx + 1] * kShare[dy + 1];
            }
          }
          soft.rgba[(size_t(y) * size_t(image.width) + size_t(x)) * 4 + size_t(k)] = uint8_t(sum / 16);
        }
      }
    }
    image = std::move(soft);
  }
  return image;
}

// The textures of one hunter, each written twice (SmoothId).
class Textures {
public:
  Textures(const Io& io, int hunter) : m_io(io), m_hunter(hunter) {}
  // The id of a picture as a material shows it; 0 on failure. `adds` for one laid over what is behind.
  uint64_t Add(const Pictures& pictures, const std::string& file, const Material& m, bool adds, std::string* error) {
    const bool mirrorX = m.repeatX == 2, mirrorY = m.repeatY == 2;
    const auto key = std::make_tuple(file, m.texture, m.palette, m.tint[0] << 10 | m.tint[1] << 5 | m.tint[2],
                                     int(adds) | int(mirrorX) << 1 | int(mirrorY) << 2);
    if (const auto found = m_ids.find(key); found != m_ids.end()) {
      return found->second;
    }
    Image image;
    bool clear = false;
    if (m.texture < 0) {
      image.width = image.height = 8;
      image.rgba.assign(8 * 8 * 4, 255);
    } else if (!pictures.Get(m.texture, m.palette, image, clear)) {
      Fail(error, "texture " + std::to_string(m.texture) + " not understood");
      return 0;
    }
    for (size_t i = 0; i < image.rgba.size(); i += 4) {
      for (size_t k = 0; k < 3; ++k) {
        const int shown = adds ? image.rgba[i + 3] * m.alpha / 31 : 255;
        image.rgba[i + k] = uint8_t(image.rgba[i + k] * m.tint[k] / 31 * shown / 255);
      }
      image.rgba[i + 3] = 255;
    }
    // Prime's textures repeat: one that mirrors has its other half in it.
    if (mirrorX || mirrorY) {
      Image whole;
      whole.width = image.width * (mirrorX ? 2 : 1);
      whole.height = image.height * (mirrorY ? 2 : 1);
      whole.rgba.resize(size_t(whole.width) * size_t(whole.height) * 4);
      for (int y = 0; y < whole.height; ++y) {
        for (int x = 0; x < whole.width; ++x) {
          const int fromX = x < image.width ? x : 2 * image.width - 1 - x, fromY = y < image.height ? y : 2 * image.height - 1 - y;
          std::copy_n(&image.rgba[(size_t(fromY) * size_t(image.width) + size_t(fromX)) * 4], 4,
                      &whole.rgba[(size_t(y) * size_t(whole.width) + size_t(x)) * 4]);
        }
      }
      image = std::move(whole);
    }
    const uint32_t id = PortModelVariant::Id(0x48554E54, m_hunter << 12 | int(++m_count)); // "HUNT"
    m_pixels[id] = PortRemastered::EncodeTxtrCmpr(Squares(image), false);
    m_smooth[id] = PortRemastered::EncodeTxtrCmpr(Smoothed(image), false);
    if (m_io.retailId(id) || !m_io.write(Hex8(id) + ".TXTR", m_pixels[id]) ||
        !m_io.write(Hex8(SmoothId(id)) + ".TXTR", m_smooth[id])) {
      Fail(error, "could not write texture " + Hex8(id));
      return 0;
    }
    m_ids[key] = id;
    return id;
  }
  // A plain black one, for what shines by itself to lie on.
  uint64_t Black(const Pictures& pictures, std::string* error) {
    Material black;
    std::fill(std::begin(black.tint), std::end(black.tint), 0);
    return Add(pictures, "", black, false, error);
  }
  // For PortCharacterArms: the pictures with the DS' pixels, or smoothed and written as such.
  PortCharacterArms::Io Arms(bool smooth) const {
    PortCharacterArms::Io io;
    io.retail = m_io.retail;
    io.write = [this, smooth](const std::string& name, const Bytes& data) {
      if (!smooth) {
        return m_io.write(name, data);
      }
      return m_io.write(Hex8(SmoothId(uint32_t(std::strtoul(name.c_str(), nullptr, 16)))) + ".TXTR", data);
    };
    io.picture = [this, smooth](uint32_t id, Bytes& out) {
      const auto& from = smooth ? m_smooth : m_pixels;
      const auto found = from.find(id);
      out = found != from.end() ? found->second : Bytes();
      return found != from.end();
    };
    return io;
  }

private:
  const Io& m_io;
  int m_hunter;
  size_t m_count = 0;
  std::map<std::tuple<std::string, int, int, int, int>, uint64_t> m_ids;
  std::map<uint32_t, Bytes> m_pixels, m_smooth;
};

// `source` as a model of Prime's: Z up, +Y forward. `back`: it looks along +Z there, not -Z.
bool ToModel(const Source& source, const Pictures& pictures, const std::string& file, bool back, Textures& textures,
             Model& out, std::string* error) {
  out = {};
  out.sets.resize(1);
  for (size_t i = 0; i < source.nodes.size(); ++i) {
    out.groups.push_back({{uint32_t(i), 1.f}});
  }
  std::map<int, uint32_t> materials;
  for (const Mesh& mesh : source.meshes) {
    const Material& m = source.materials[size_t(mesh.material)];
    if (mesh.triangles.empty() || m.alpha == 0) { // the guns' glows, which the game fades in
      continue;
    }
    Image image;
    bool clear = false;
    if (m.texture >= 0 && !pictures.Get(m.texture, m.palette, image, clear)) {
      return Fail(error, "texture " + std::to_string(m.texture) + " not understood");
    }
    const bool adds = clear || m.mode == 2 || m.alpha < 31;
    if (materials.count(mesh.material) == 0) {
      PortPrime3Suits::Material material;
      const uint64_t shown = textures.Add(pictures, file, m, adds, error);
      if (shown == 0) {
        return false;
      }
      if (adds) {
        material.glow = shown;
      } else if (m.lit) {
        material.color = shown;
      } else {
        material.color = textures.Black(pictures, error);
        material.glow = shown;
      }
      materials[mesh.material] = uint32_t(out.sets[0].size());
      out.sets[0].push_back(material);
    }
    PortPrime3Suits::Surface surface;
    surface.material = materials[mesh.material];
    std::vector<Vertex> list;
    const float width = float(std::max(image.width, 1)) * (m.repeatX == 2 ? 2.f : 1.f);
    const float height = float(std::max(image.height, 1)) * (m.repeatY == 2 ? 2.f : 1.f);
    const auto lay = [back](const float* v, float* to) {
      to[0] = back ? -v[0] : v[0];
      to[1] = back ? v[2] : -v[2];
      to[2] = v[1];
    };
    const auto triangle = [&](const std::array<Corner, 3>& corners, bool front) {
      float p[3][3], face[3], length = 0.f;
      for (int c = 0; c < 3; ++c) {
        lay(corners[size_t(front ? c : 2 - c)].position, p[c]);
      }
      for (int k = 0; k < 3; ++k) {
        const int a = (k + 1) % 3, b = (k + 2) % 3;
        face[k] = (p[1][a] - p[0][a]) * (p[2][b] - p[0][b]) - (p[1][b] - p[0][b]) * (p[2][a] - p[0][a]);
        length += face[k] * face[k];
      }
      length = std::sqrt(length);
      if (length < 1e-10f) {
        return;
      }
      for (int c = 0; c < 3; ++c) {
        const Corner& corner = corners[size_t(front ? c : 2 - c)];
        float n[3], along = 0.f;
        lay(corner.normal, n);
        for (int k = 0; k < 3; ++k) {
          along += n[k] * face[k] / length;
        }
        const float size = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        Vertex vertex;
        vertex.position = uint32_t(out.positions.size() / 3);
        vertex.normal = uint32_t(out.normals.size() / 3);
        vertex.uv = uint32_t(out.uvs.size() / 2);
        vertex.group = corner.node;
        for (int k = 0; k < 3; ++k) {
          out.positions.push_back(p[c][k]);
          // What is not lit has no normals of its own.
          out.normals.push_back(size < 0.1f ? face[k] / length : (along < 0.f && !front ? -n[k] : n[k]) / size);
        }
        out.uvs.push_back(m.environment ? 0.5f + corner.normal[0] * 0.5f : corner.uv[0] / width);
        out.uvs.push_back(m.environment ? 0.5f - corner.normal[1] * 0.5f : corner.uv[1] / height);
        list.push_back(vertex);
      }
    };
    for (const auto& corners : mesh.triangles) {
      if (m.cull != 1) {
        triangle(corners, true);
      }
      if (m.cull != 2) {
        triangle(corners, false);
      }
    }
    for (size_t from = 0; from < list.size(); from += 30000) {
      surface.primitives.emplace_back(uint8_t(0x90), std::vector<Vertex>(list.begin() + std::ptrdiff_t(from),
                                                                       list.begin() + std::ptrdiff_t(std::min(from + 30000, list.size()))));
    }
    out.surfaces.push_back(std::move(surface));
  }
  // Those with something behind them go last.
  std::stable_sort(out.surfaces.begin(), out.surfaces.end(), [&](const auto& a, const auto& b) {
    return (out.sets[0][a.material].color != 0) > (out.sets[0][b.material].color != 0);
  });
  if (out.surfaces.empty()) {
    return Fail(error, "nothing to draw in it");
  }
  // A CMDL indexes 65536 of each: equal ones are one. Positions keep their group.
  const auto fold = [&](std::vector<float>& values, size_t width, const std::function<uint32_t&(Vertex&)>& index, bool byGroup) {
    std::map<std::vector<float>, uint32_t> seen;
    std::vector<float> kept;
    for (auto& surface : out.surfaces) {
      for (auto& primitive : surface.primitives) {
        for (Vertex& vertex : primitive.second) {
          std::vector<float> value(values.begin() + std::ptrdiff_t(size_t(index(vertex)) * width),
                                   values.begin() + std::ptrdiff_t(size_t(index(vertex) + 1) * width));
          if (byGroup) {
            value.push_back(float(vertex.group));
          }
          const auto [at, fresh] = seen.emplace(value, uint32_t(kept.size() / width));
          if (fresh) {
            kept.insert(kept.end(), value.begin(), value.begin() + std::ptrdiff_t(width));
          }
          index(vertex) = at->second;
        }
      }
    }
    values = std::move(kept);
  };
  fold(out.positions, 3, [](Vertex& v) -> uint32_t& { return v.position; }, true);
  fold(out.normals, 3, [](Vertex& v) -> uint32_t& { return v.normal; }, true);
  fold(out.uvs, 2, [](Vertex& v) -> uint32_t& { return v.uv; }, false);
  return true;
}

void Bounds(const std::vector<float>& positions, float* low, float* high) {
  std::fill_n(low, 3, 1e9f);
  std::fill_n(high, 3, -1e9f);
  for (size_t i = 0; i < positions.size(); ++i) {
    low[i % 3] = std::min(low[i % 3], positions[i]);
    high[i % 3] = std::max(high[i % 3], positions[i]);
  }
}

uint32_t TextureId(uint64_t id) { return uint32_t(id); }

struct Hunter {
  const char* body;   // the archives and models start with it
  bool legs = true;   // as a person's; the others' bend back
  int moves = -1, walks = -1; // its alternate form's animations: always, and going somewhere
};
// Kanden's crawls in the game's code.
constexpr Hunter kHunters[] = {{"Kanden"},      {"Nox", false, 0},      {"Samus"},         {"Spire"},
                               {"Sylux", true, 0}, {"Trace", false, 0, 3}, {"Weavel", true, 0, 3}}; // 2, 4 and 5 are to the sides and back
constexpr int kGunIdle = 2; // of every gun's animations: its charging, which starts at rest
// Those for Prime's (NWeaponTypes::EGunAnimType, from Shoot on): a shot, charging, charged, a charged shot,
// closing after the missiles, opening for them, a missile.
constexpr uint32_t kGunMoves[PortGunMoves::kClips] = {47, 2, 0, 1, 42, 43, 44};

// The gun's nodes in each of those, for its model as it is written: PortGunMoves::Load has the layout.
// `out(v)` = (lay(v) - tip) * scale + to is how a point of the game's became one of the model's.
bool WriteGunMoves(const Io& io, const Bytes& moves, const Model& gun, const Source& rest,
                   const std::function<bool(const Poses&, Source&)>& posed, const float (&tip)[3], float scale,
                   const float (&to)[3], uint32_t cmdlId, std::string* error) {
  Bytes out;
  const auto put32 = [&out](uint32_t v) {
    for (int k = 0; k < 4; ++k) {
      out.push_back(uint8_t(v >> (8 * k)));
    }
  };
  // In the order PortPrime3Suits::Write gives them: one point and normal for each pair, by group.
  std::set<std::tuple<int, uint32_t, uint32_t>> pairs;
  for (const auto& surface : gun.surfaces) {
    for (const auto& primitive : surface.primitives) {
      for (const Vertex& vertex : primitive.second) {
        pairs.emplace(vertex.group, vertex.position, vertex.normal);
      }
    }
  }
  std::vector<uint8_t> ofPoint;
  for (const auto& pair : pairs) {
    ofPoint.push_back(uint8_t(std::max(std::get<0>(pair), 0)));
  }
  const std::vector<uint8_t> ofNormal = ofPoint;
  for (const uint32_t v : {PortGunMoves::kMagic, uint32_t(ofPoint.size()), uint32_t(ofNormal.size()), uint32_t(rest.nodes.size())}) {
    put32(v);
  }
  out.insert(out.end(), ofPoint.begin(), ofPoint.end());
  out.insert(out.end(), ofNormal.begin(), ofNormal.end());
  for (const uint32_t which : kGunMoves) {
    std::vector<Poses> frames;
    if (!ParseAnimation(moves, which, rest.nodes.size(), frames, error)) {
      return false;
    }
    put32(uint32_t(frames.size()));
    for (const Poses& frame : frames) {
      Source now;
      if (!posed(frame, now) || now.nodes.size() != rest.nodes.size()) {
        return Fail(error, "gun not understood");
      }
      for (size_t i = 0; i < now.nodes.size(); ++i) {
        // From where the node rests to where it is, `turn` and `way`; then as the model lies: x' = -x, y' = z, z' = y.
        const Matrix &a = rest.nodes[i].world, &b = now.nodes[i].world;
        float turn[9], way[3], laid[9], moved[3];
        for (size_t r = 0; r < 3; ++r) {
          for (size_t c = 0; c < 3; ++c) {
            turn[r * 3 + c] = b.turn[r * 3] * a.turn[c * 3] + b.turn[r * 3 + 1] * a.turn[c * 3 + 1] + b.turn[r * 3 + 2] * a.turn[c * 3 + 2];
          }
          way[r] = b.at[r];
          for (size_t c = 0; c < 3; ++c) {
            way[r] -= turn[r * 3 + c] * a.at[c];
          }
        }
        static constexpr size_t kFrom[3] = {0, 2, 1};
        static constexpr float kSign[3] = {-1.f, 1.f, 1.f};
        for (size_t r = 0; r < 3; ++r) {
          moved[r] = kSign[r] * way[kFrom[r]] - tip[r];
          for (size_t c = 0; c < 3; ++c) {
            laid[r * 3 + c] = kSign[r] * kSign[c] * turn[kFrom[r] * 3 + kFrom[c]];
            moved[r] += laid[r * 3 + c] * tip[c];
          }
          moved[r] = moved[r] * scale + to[r];
          for (size_t c = 0; c < 3; ++c) {
            moved[r] -= laid[r * 3 + c] * to[c];
          }
        }
        for (size_t r = 0; r < 3; ++r) {
          for (const float v : {laid[r * 3], laid[r * 3 + 1], laid[r * 3 + 2], moved[r]}) {
            uint32_t bits;
            std::memcpy(&bits, &v, 4);
            put32(bits);
          }
        }
      }
    }
  }
  return io.write(PortGunMoves::FileName(cmdlId), out) || Fail(error, "could not write the gun's animations");
}
static_assert(std::size(kHunters) == size_t(kCount));

bool ConvertHunter(const Io& io, int hunter, std::string* error) {
  const std::string name = kHunters[hunter - 1].body;
  const auto read = [&](const std::string& path, Bytes& out) {
    return io.file(path, out) || Fail(error, "there is no " + path);
  };
  Bytes archive, local, table, texels, gunTable, gunTexels, data;
  if (!read("archives/" + name + ".arc", archive) || !read("archives/local" + name + ".arc", local) ||
      !read("models/" + name + "_pal_01_Model.bin", table) || !read("models/" + name + "_pal_01_Tex.bin", texels) ||
      !read("models/" + name + "Gun_img_01_Model.bin", gunTable) || !read("models/" + name + "Gun_img_01_Tex.bin", gunTexels)) {
    return false;
  }
  const Pictures pictures(table, texels), gunPictures(gunTable, gunTexels);
  Textures textures(io, hunter);
  const auto open = [&](const Bytes& from, const std::string& file, Source& out, const Poses* poses = nullptr) {
    return FromArchive(from, file, data) ? ParseSource(data, out, error, poses) : Fail(error, "there is no " + file);
  };

  // The body, on each skeleton of Samus'.
  Source source;
  Model model;
  if (!open(archive, name + "_lod0_Model.bin", source) || !ToModel(source, pictures, "body", false, textures, model, error)) {
    return false;
  }
  std::vector<PortEchoesSuits::EchoesJoint> joints;
  std::vector<std::vector<float>> heads;
  uint32_t elbow = 0;
  for (size_t i = 0; i < source.nodes.size(); ++i) {
    const Node& node = source.nodes[i];
    joints.push_back({uint32_t(i), node.parent < 0 ? 0xFFFFFFFFu : uint32_t(node.parent), node.name});
    heads.push_back({node.world.at[0], -node.world.at[2], node.world.at[1]});
    elbow = Lower(node.name) == "r_elbow" ? uint32_t(i) : elbow;
  }
  // Its weapon is the right forearm: the muzzle is where that ends.
  {
    std::vector<std::pair<float, uint32_t>> far;
    for (const auto& surface : model.surfaces) {
      for (const auto& primitive : surface.primitives) {
        for (const Vertex& vertex : primitive.second) {
          float length = 0.f;
          for (size_t k = 0; k < 3; ++k) {
            const float d = model.positions[size_t(vertex.position) * 3 + k] - heads[elbow][k];
            length += d * d;
          }
          if (uint32_t(vertex.group) == elbow) {
            far.emplace_back(-length, vertex.position);
          }
        }
      }
    }
    if (far.empty()) {
      return Fail(error, "no right arm");
    }
    std::sort(far.begin(), far.end());
    far.erase(std::unique(far.begin(), far.end()), far.end());
    far.resize(std::max<size_t>(far.size() / 12, 1));
    std::vector<float> tip(3, 0.f);
    for (const auto& [length, position] : far) {
      for (size_t k = 0; k < 3; ++k) {
        tip[k] += model.positions[size_t(position) * 3 + k] / float(far.size());
      }
    }
    joints.push_back({uint32_t(source.nodes.size()), elbow, "GUN_LCTR"});
    heads.push_back(tip);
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
        !PortPrime3Suits::Reskin(fit, joints, heads, prime, &own, error, kHunters[hunter - 1].legs) ||
        !PortDread::PatchCinfHeads(bones.data(), bones.size(), own, cinf, error) ||
        !PortPrime3Suits::Write(fit, TextureId, cmdl, cskr, error)) {
      return false;
    }
    const uint32_t bodyId = BodyId(dark.cinf, hunter), skinId = SkinId(dark.cinf, hunter), cinfId = PortPrime3Suits::SkeletonId(bodyId);
    if (io.retailId(bodyId) || io.retailId(skinId) || io.retailId(cinfId)) {
      return Fail(error, "an output id is a Prime resource");
    }
    if (!io.write(Hex8(bodyId) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl)) || !io.write(Hex8(skinId) + ".CSKR", cskr) ||
        !io.write(Hex8(cinfId) + ".CINF", cinf)) {
      return Fail(error, "could not write the body");
    }
    if (skeletons.size() == 1 &&
        !PortCharacterArms::WriteArms(textures.Arms(false), bodyId, {cmdl, cskr, own}, PortCharacterArms::kGun_None, error)) {
      return false;
    }
  }

  // Its gun, the first person's own model, its lights in each beam's colour.
  {
    Model gun;
    // As it is held: stored, Samus' has its muzzle open.
    std::vector<Poses> held;
    Bytes moves;
    if (!FromArchive(local, name + "Gun_Anim.bin", moves)) {
      return Fail(error, "there is no " + name + "Gun_Anim.bin");
    }
    if (!open(local, name + "Gun_Model.bin", source) || !ParseAnimation(moves, kGunIdle, source.nodes.size(), held, error) ||
        !open(local, name + "Gun_Model.bin", source, &held[0]) || !ToModel(source, gunPictures, "gun", true, textures, gun, error)) {
      return false;
    }
    float low[3], high[3], tip[3] = {};
    Bounds(gun.positions, low, high);
    float tipLow[2] = {1e9f, 1e9f}, tipHigh[2] = {-1e9f, -1e9f};
    for (size_t i = 0; i + 2 < gun.positions.size(); i += 3) {
      if (gun.positions[i + 1] > high[1] - 0.08f * (high[1] - low[1])) {
        for (size_t k = 0; k < 2; ++k) {
          tipLow[k] = std::min(tipLow[k], gun.positions[i + k * 2]);
          tipHigh[k] = std::max(tipHigh[k], gun.positions[i + k * 2]);
        }
      }
    }
    tip[0] = (tipLow[0] + tipHigh[0]) / 2.f;
    tip[1] = high[1];
    tip[2] = (tipLow[1] + tipHigh[1]) / 2.f;
    // As long before the eyes as Prime's, its muzzle where Prime's is.
    constexpr float kMuzzle = 0.583f, kLength = 0.62f;
    const float scale = std::clamp(kLength / std::max(high[1] - low[1], 0.01f), 1.f, 1.7f);
    for (size_t i = 0; i < gun.positions.size(); ++i) {
      gun.positions[i] = (gun.positions[i] - tip[i % 3]) * scale + (i % 3 == 1 ? kMuzzle : 0.f);
    }
    const Model grouped = gun;
    gun.groups.clear();
    PortEchoesSuits::PrimeCmdl cmdl;
    Bytes retailSkin, cskr, none;
    uint32_t joint = 0;
    const auto& prime = PortEchoesSuits::kGuns[0];
    const uint32_t body = BodyId(PortEchoesSuits::kDarkBodies[0].cinf, hunter);
    const uint32_t cmdlId = PortArms::GunId(prime.cmdl, body), cskrId = PortArms::GunId(prime.cskr, body);
    if (!PortPrime3Suits::Write(gun, TextureId, cmdl, none, error)) {
      return false;
    }
    PortEchoesSuits::PrimeCmdl smooth = cmdl;
    if (!io.retail(kCSKR, prime.cskr, retailSkin) || !PortEchoesSuits::MainJoint(retailSkin, joint, error) ||
        !PortCharacterArms::BeamSets(textures.Arms(false), cmdl, false, error) ||
        !PortCharacterArms::BeamSets(textures.Arms(true), smooth, false, error) ||
        !PortEchoesSuits::RigidSkin(cmdl, joint, cskr, error)) {
      return false;
    }
    if (!io.write(Hex8(cmdlId) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl)) || !io.write(Hex8(cskrId) + ".CSKR", cskr)) {
      return Fail(error, "could not write the gun");
    }
    const float to[3] = {0.f, kMuzzle, 0.f};
    const auto posed = [&](const Poses& poses, Source& out) { return open(local, name + "Gun_Model.bin", out, &poses); };
    if (!WriteGunMoves(io, moves, grouped, source, posed, tip, scale, to, cmdlId, error)) {
      return false;
    }
    for (const uint32_t id : PortEchoesSuits::kBeamAncs) {
      Bytes ancs;
      if (!io.retail(kANCS, id, ancs) || !PortCharacterArms::PatchGun(ancs, cmdlId, cskrId, error) ||
          !io.write(Hex8(PortArms::GunId(id, body)) + ".ANCS", ancs)) {
        return Fail(error, "Prime's gun " + Hex8(id) + " is not the one this importer knows");
      }
    }
  }

  // Its alternate form as each of Prime's balls, which are as large.
  {
    const std::string file = name + "Alt_lod0_Model.bin";
    Model ball;
    if (!open(archive, file, source)) {
      return false;
    }
    std::vector<Poses> sets[2];
    if (hunter == 1) {
      // A wave along its joints, the head steady.
      constexpr int kFrames = 48;
      for (int frame = 0; frame < kFrames; ++frame) {
        Poses poses(source.nodes.size());
        for (size_t i = 0; i < poses.size(); ++i) {
          const Matrix &world = source.nodes[i].world, above = i > 0 ? source.nodes[i - 1].world : Matrix();
          for (size_t k = 0; k < 3; ++k) { // stored without turns
            poses[i].scale[k] = 1.f;
            poses[i].angle[k] = 0.f;
            poses[i].at[k] = world.at[k] - above.at[k];
          }
          poses[i].yaw = (i == 0 ? 0.12f : 0.42f) * std::sin(6.28318531f * float(frame) / float(kFrames) - 1.2f * float(i));
        }
        sets[0].push_back(std::move(poses));
      }
    }
    Bytes moves;
    for (int set = 0; set < 2; ++set) {
      const int which = set == 0 ? kHunters[hunter - 1].moves : kHunters[hunter - 1].walks;
      std::vector<Poses> frames;
      if (which < 0) {
        continue;
      }
      if (!FromArchive(archive, name + "Alt_Anim.bin", moves) ||
          !ParseAnimation(moves, uint32_t(which), source.nodes.size(), frames, error)) {
        return Fail(error, "the alternate form's animation is not understood");
      }
      // Twice as many as there are. Noxus' is not a cycle: it opens its blades.
      for (size_t i = 0; i < frames.size(); ++i) {
        const Poses& next = Spins(hunter) ? frames[std::min(i + 1, frames.size() - 1)] : frames[(i + 1) % frames.size()];
        sets[set].push_back(frames[i]);
        sets[set].push_back(Between(frames[i], next, 0.5f));
      }
    }
    if (!open(archive, file, source, sets[0].empty() ? nullptr : &sets[0][0]) ||
        !ToModel(source, pictures, "body", false, textures, ball, error)) {
      return false;
    }
    float low[3], high[3], down[3] = {};
    Bounds(ball.positions, low, high);
    if (!Rolls(hunter)) {
      // On the ground, the middle over the ball's.
      constexpr float kRadius = 0.51f;
      for (size_t k = 0; k < 3; ++k) {
        down[k] = k == 2 ? low[2] + kRadius : (low[k] + high[k]) / 2.f;
      }
    }
    const auto lower = [&](Model& model) {
      for (size_t i = 0; i < model.positions.size(); ++i) {
        model.positions[i] -= down[i % 3];
      }
    };
    lower(ball);
    for (int set = 0; set < 2; ++set) {
      for (size_t frame = 0; frame < sets[set].size(); ++frame) {
        Model moment;
        PortEchoesSuits::PrimeCmdl cmdl;
        Bytes none;
        if (!open(archive, file, source, &sets[set][frame]) || !ToModel(source, pictures, "body", false, textures, moment, error)) {
          return false;
        }
        lower(moment);
        moment.groups.clear();
        const uint32_t id = FrameId(hunter, set, int(frame));
        if (!PortPrime3Suits::Write(moment, TextureId, cmdl, none, error)) {
          return false;
        }
        if (io.retailId(id) || !io.write(Hex8(id) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl))) {
          return Fail(error, "could not write the alternate form");
        }
      }
    }
    if (!WriteBalls(io, std::move(ball), hunter, error)) {
      return false;
    }
  }
  return true;
}
} // namespace

bool WriteBalls(const Io& io, PortPrime3Suits::Model ball, int key, std::string* error) {
  ball.groups.clear();
  PortEchoesSuits::PrimeCmdl plain;
  Bytes none;
  if (!PortPrime3Suits::Write(ball, TextureId, plain, none, error)) {
    return false;
  }
  std::set<uint32_t> done, lowDone;
  for (const auto& target : PortDreadSamus::kBallTargets) {
    if (!done.insert(target.ancs).second) {
      continue;
    }
    Bytes ancs, retailSkin, cskr;
    uint32_t joint = 0;
    if (!io.retail(kANCS, target.ancs, ancs)) {
      return Fail(error, "Prime's ball " + Hex8(target.ancs) + " is missing");
    }
    size_t at = 14; // past the first character's name
    while (at < ancs.size() && ancs[at] != 0) {
      ++at;
    }
    ++at;
    PortEchoesSuits::PrimeCmdl cmdl = plain;
    if (B32(ancs, at) != target.cmdl || !io.retail(kCSKR, B32(ancs, at + 4), retailSkin) ||
        !PortEchoesSuits::MainJoint(retailSkin, joint, error) || !PortEchoesSuits::RigidSkin(cmdl, joint, cskr, error)) {
      return Fail(error, "Prime's ball " + Hex8(target.ancs) + " is not the one this importer knows");
    }
    Set32(ancs, at, BallId(target.cmdl, key));
    Set32(ancs, at + 4, BallSkinId(target.cmdl, key));
    if (!io.write(Hex8(BallId(target.cmdl, key)) + ".CMDL", PortEchoesSuits::WriteCmdl(cmdl)) ||
        !io.write(Hex8(BallSkinId(target.cmdl, key)) + ".CSKR", cskr) ||
        !io.write(Hex8(BallId(target.ancs, key)) + ".ANCS", ancs) ||
        (lowDone.insert(target.low).second &&
         !io.write(Hex8(BallId(target.low, key)) + ".CMDL", PortEchoesSuits::WriteCmdl(plain)))) {
      return Fail(error, "could not write the alternate form");
    }
  }
  return true;
}

bool ListRom(const std::function<bool(uint64_t offset, uint8_t* out, size_t size)>& read, std::vector<RomFile>& out,
             std::string* error) {
  Bytes header(0x200);
  if (!read(0, header.data(), header.size())) {
    return Fail(error, "Could not read the image.");
  }
  if (std::memcmp(header.data() + 12, "AMH", 3) != 0) {
    return Fail(error, "This is not Metroid Prime Hunters.");
  }
  const uint32_t namesAt = L32(header, 0x40), namesSize = L32(header, 0x44), filesAt = L32(header, 0x48), filesSize = L32(header, 0x4C);
  if (namesSize > (4u << 20) || filesSize > (4u << 20)) {
    return Fail(error, "The image's file table is not understood.");
  }
  Bytes names(namesSize), files(filesSize);
  if (!read(namesAt, names.data(), names.size()) || !read(filesAt, files.data(), files.size())) {
    return Fail(error, "The image is cut short.");
  }
  out.clear();
  const std::function<bool(uint32_t, const std::string&, int)> walk = [&](uint32_t folder, const std::string& path, int depth) {
    const size_t entry = size_t(folder) * 8;
    size_t at = L32(names, entry);
    uint32_t file = L16(names, entry + 4);
    while (depth < 16 && at < names.size() && names[at] != 0) {
      const size_t length = names[at] & 0x7F;
      const bool below = (names[at] & 0x80) != 0;
      if (at + 1 + length + (below ? 2 : 0) > names.size()) {
        return false;
      }
      const std::string name = path + Lower(std::string(names.begin() + std::ptrdiff_t(at + 1), names.begin() + std::ptrdiff_t(at + 1 + length)));
      at += 1 + length;
      if (below) {
        const uint32_t next = L16(names, at) & 0xFFF;
        at += 2;
        if (!walk(next, name + "/", depth + 1)) {
          return false;
        }
      } else {
        const uint32_t start = L32(files, size_t(file) * 8), end = L32(files, size_t(file) * 8 + 4);
        if (end >= start) {
          out.push_back({name, start, end - start});
        }
        ++file;
      }
    }
    return true;
  };
  if (!walk(0, "", 0) || out.empty()) {
    return Fail(error, "The image's file table is not understood.");
  }
  return true;
}

bool Import(const Io& io, size_t& hunters, std::string& error) {
  hunters = 0;
  for (int hunter = 1; hunter <= kCount; ++hunter) {
    if (io.cancelled && io.cancelled()) {
      error = "Cancelled.";
      return false;
    }
    if (io.progress) {
      io.progress(size_t(hunter - 1), size_t(kCount));
    }
    std::string why;
    if (!ConvertHunter(io, hunter, &why)) {
      error = std::string(kNames[hunter - 1]) + ": " + why + ".";
      return false;
    }
    if (io.log) {
      io.log(std::string("hunters: ") + kNames[hunter - 1]);
    }
    ++hunters;
  }
  return true;
}

} // namespace PortHunters
