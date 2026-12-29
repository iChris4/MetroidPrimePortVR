// The radial menus import: which resources, and their ids (port_trilogy_radial.h).

#include "port_trilogy_radial.h"

#include "port_bytes.h"

#include <cstdio>
#include <deque>
#include <set>

namespace PortTrilogyRadial {
namespace {

std::string FileName(uint32_t id, uint32_t type) {
  char name[16];
  std::snprintf(name, sizeof(name), "%08X.%c%c%c%c", id, char(type >> 24), char(type >> 16), char(type >> 8),
                char(type));
  return name;
}

void WriteBE32(uint8_t* at, uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    at[i] = uint8_t(value >> (24 - 8 * i));
  }
}

} // namespace

bool ParsePakNames(const uint8_t* data, size_t size, std::map<std::string, Named>& out) {
  // The version, a zero, then the count and each name's type, id, length and text.
  if (size < 12) {
    return false;
  }
  const uint32_t count = port::ReadBE32(data + 8);
  size_t at = 12;
  for (uint32_t i = 0; i < count; ++i) {
    if (size - at < 12) {
      return false;
    }
    const Named named{port::ReadBE32(data + at), port::ReadBE32(data + at + 4)};
    const uint32_t length = port::ReadBE32(data + at + 8);
    at += 12;
    if (size - at < length) {
      return false;
    }
    out.emplace(std::string(reinterpret_cast<const char*>(data + at), length), named);
    at += length;
  }
  return true;
}

bool Convert(const Io& io, uint32_t visor, uint32_t beam, int& files, std::string& error) {
  constexpr uint32_t kFrame = FourCC("FRME");
  struct Resource {
    uint32_t type = 0;
    std::vector<uint8_t> data;
    std::vector<std::pair<size_t, uint32_t>> uses; // where, and which
  };
  std::map<uint32_t, Resource> found;
  std::deque<std::pair<uint32_t, uint32_t>> next{{kFrame, visor}, {kFrame, beam}};
  while (!next.empty()) {
    const auto [type, id] = next.front();
    next.pop_front();
    if (found.count(id) != 0) {
      continue;
    }
    Resource resource;
    resource.type = type;
    if (!io.wii(type, id, resource.data)) {
      error = "Could not read " + FileName(id, type) + " from the image.";
      return false;
    }
    // Ids are hashes, so four bytes that are one of the image's are that resource. A texture's
    // are pixels.
    if (type != FourCC("TXTR")) {
      for (size_t at = 0; at + 4 <= resource.data.size(); ++at) {
        const uint32_t used = port::ReadBE32(resource.data.data() + at);
        const uint32_t usedType = used != id && used != 0 && used != 0xffffffff ? io.wiiType(used) : 0;
        if (usedType != 0) {
          resource.uses.emplace_back(at, used);
          next.emplace_back(usedType, used);
          at += 3;
        }
      }
    }
    found.emplace(id, std::move(resource));
  }

  // Each one's id in the mod, 0 for the disc's own.
  std::map<uint32_t, uint32_t> ids{{visor, kVisorFrame}, {beam, kBeamFrame}};
  std::set<uint32_t> taken{kVisorFrame, kBeamFrame};
  for (const auto& [id, resource] : found) {
    if (ids.count(id) != 0) {
      continue;
    }
    uint32_t own = id;
    if (io.discHas(id)) {
      std::vector<uint8_t> disc;
      if (resource.uses.empty() && io.disc(resource.type, id, disc) && disc == resource.data) {
        own = 0;
      } else {
        own = id ^ 0x54520000; // "TR"
        while (io.discHas(own) || found.count(own) != 0 || taken.count(own) != 0) {
          ++own;
        }
      }
    }
    ids[id] = own;
    taken.insert(own);
  }

  files = 0;
  for (auto& [id, resource] : found) {
    if (ids[id] == 0) {
      continue;
    }
    for (const auto& [at, used] : resource.uses) {
      WriteBE32(resource.data.data() + at, ids[used] != 0 ? ids[used] : used);
    }
    if (!io.write(FileName(ids[id], resource.type), resource.data)) {
      error = "Could not write the mod.";
      return false;
    }
    ++files;
  }
  return true;
}

} // namespace PortTrilogyRadial
