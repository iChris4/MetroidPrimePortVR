// HD textures for the imported characters. See port_character_textures.h.

#include "port_character_textures.h"

#include <algorithm>
#include <charconv>
#include <cstring>

namespace PortCharacterTextures {
namespace {
constexpr uint64_t kP1 = 11400714785074694791ull, kP2 = 14029467366897019727ull, kP3 = 1609587929392839161ull,
                   kP4 = 9650029242287828579ull, kP5 = 2870177450012600261ull;
uint64_t Turn(uint64_t v, int by) { return v << by | v >> (64 - by); }
uint64_t Read(const uint8_t* at, int bytes) {
  uint64_t v = 0;
  for (int i = bytes - 1; i >= 0; --i) {
    v = v << 8 | at[i];
  }
  return v;
}
uint64_t Round(uint64_t sum, uint64_t in) { return Turn(sum + in * kP2, 31) * kP1; }
uint32_t Big(const std::vector<uint8_t>& in, size_t at) {
  return uint32_t(in[at]) << 24 | uint32_t(in[at + 1]) << 16 | uint32_t(in[at + 2]) << 8 | in[at + 3];
}
} // namespace

uint64_t Hash(const uint8_t* data, size_t size) {
  const uint8_t* at = data;
  const uint8_t* const end = data + size;
  uint64_t h = kP5;
  if (size >= 32) {
    uint64_t v[4] = {kP1 + kP2, kP2, 0, 0 - kP1};
    for (; end - at >= 32; at += 32) {
      for (int i = 0; i < 4; ++i) {
        v[i] = Round(v[i], Read(at + i * 8, 8));
      }
    }
    h = Turn(v[0], 1) + Turn(v[1], 7) + Turn(v[2], 12) + Turn(v[3], 18);
    for (const uint64_t lane : v) {
      h = (h ^ Round(0, lane)) * kP1 + kP4;
    }
  }
  h += size;
  for (; end - at >= 8; at += 8) {
    h = Turn(h ^ Round(0, Read(at, 8)), 27) * kP1 + kP4;
  }
  if (end - at >= 4) {
    h = Turn(h ^ Read(at, 4) * kP1, 23) * kP2 + kP3;
    at += 4;
  }
  for (; at < end; ++at) {
    h = Turn(h ^ *at * kP5, 11) * kP1;
  }
  h = (h ^ h >> 33) * kP2;
  h = (h ^ h >> 29) * kP3;
  return h ^ h >> 32;
}

bool HashTxtr(const std::vector<uint8_t>& txtr, uint64_t& hash, uint32_t& width, uint32_t& height) {
  if (txtr.size() < 12) {
    return false;
  }
  // I4, I8, IA4, IA8, C4, C8, C14X2, RGB565, RGB5A3, RGBA8, CMPR: bits a texel.
  static constexpr uint32_t kBits[] = {4, 8, 8, 16, 4, 8, 16, 16, 16, 32, 4};
  const uint32_t format = Big(txtr, 0), size = Big(txtr, 4);
  width = size >> 16;
  height = size & 0xFFFF;
  if (format > 10 || (format >= 4 && format <= 6) || width == 0 || height == 0) {
    return false;
  }
  const uint32_t bits = kBits[format], wide = bits == 4 || bits == 8 ? 8 : 4, high = bits == 4 ? 8 : 4;
  const size_t length = size_t((width + wide - 1) / wide * wide) * ((height + high - 1) / high * high) * bits / 8;
  if (txtr.size() < 12 + length) {
    return false;
  }
  hash = Hash(txtr.data() + 12, length);
  return true;
}

bool ParseName(std::string_view name, uint32_t& width, uint32_t& height, uint64_t& hash) {
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || dot + 4 != name.size() || name.substr(0, 5) != "tex1_") {
    return false;
  }
  std::string extension(name.substr(dot + 1));
  std::transform(extension.begin(), extension.end(), extension.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
  if (extension != "dds" && extension != "png") {
    return false;
  }
  const char* at = name.data() + 5;
  const char* const end = name.data() + dot;
  const auto number = [&](auto& out, int base, char then) {
    const auto read = std::from_chars(at, end, out, base);
    if (read.ec != std::errc() || read.ptr == end || *read.ptr != then) {
      return false;
    }
    at = read.ptr + 1;
    return true;
  };
  if (!number(width, 10, 'x') || !number(height, 10, '_')) {
    return false;
  }
  if (end - at > 2 && at[0] == 'm' && at[1] == '_') {
    at += 2;
  }
  const char* const first = at;
  // One hash and the format: two are a texture and its palette. No "_mip1" files either.
  return number(hash, 16, '_') && at - first == 17 && std::find(at, end, '_') == end;
}
} // namespace PortCharacterTextures
