// The Trilogy HUD import: which resources, and their ids (port_trilogy_hud.h).

#include "port_trilogy_hud.h"

#include "port_bytes.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <set>

namespace PortTrilogyHud {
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

const Root* FindRoot(const char* name) {
  for (const Root& root : kRoots) {
    if (std::strcmp(root.name, name) == 0) {
      return &root;
    }
  }
  return nullptr;
}

bool Convert(const Io& io, const std::vector<Wanted>& wanted, int& files, std::string& error) {
  struct Resource {
    uint32_t type = 0;
    std::vector<uint8_t> data;
    std::vector<std::pair<size_t, uint32_t>> uses; // where, and which
  };
  std::map<uint32_t, Resource> found;
  std::deque<std::pair<uint32_t, uint32_t>> next;
  // Each one's id in the mod, 0 for the disc's own.
  std::map<uint32_t, uint32_t> ids;
  std::set<uint32_t> taken;
  for (const Wanted& want : wanted) {
    next.emplace_back(want.type, want.from);
    ids[want.from] = want.to;
    taken.insert(want.to);
  }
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
    // are pixels, a table's text.
    if (type != FourCC("TXTR") && type != FourCC("STRG")) {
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

  for (const auto& [id, resource] : found) {
    if (ids.count(id) != 0) {
      continue;
    }
    uint32_t own = id;
    if (io.discHas(id)) {
      std::vector<uint8_t> disc;
      if (resource.type == FourCC("TXTR") && io.prompt && io.prompt(id)) {
        own = 0;
      } else if (resource.uses.empty() && io.disc(resource.type, id, disc) && disc == resource.data) {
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

} // namespace PortTrilogyHud
