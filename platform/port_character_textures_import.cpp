// Finds a texture pack's files for the imported characters. See port_character_textures.h.

#include "port_character_textures.h"

#include "port_characters_mod.h"
#include "port_log.h"
#include "port_mods.h"
#include "port_paths.h"
#include "port_textures.h"
#include "port_utf8_path.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace PortCharacterTextures {
namespace {
namespace fs = std::filesystem;
std::mutex sMutex;
State sState;
std::map<std::string, size_t> sInstalled;

size_t CountFiles(const std::string& name) {
  size_t count = 0;
  std::error_code ec;
  for (fs::directory_iterator it(PortUtf8::FromUtf8(Folder() + name), ec), end; !ec && it != end; it.increment(ec)) {
    ++count;
  }
  return count;
}

void Finish(bool ok, std::string message) {
  PortLog::Write("port: character textures: %s\n", message.c_str());
  std::lock_guard lock(sMutex);
  sState.running = false;
  sState.finished = true;
  sState.ok = ok;
  sState.message = std::move(message);
}

void Run(const std::string& name, const std::string& folder, const std::vector<std::string>& mods) try {
  // By hash and size, the names the characters' textures would have.
  std::set<std::tuple<uint64_t, uint32_t, uint32_t>> wanted;
  std::error_code ec;
  for (const std::string& mod : mods) {
    for (fs::directory_iterator it(PortUtf8::FromUtf8(mod), ec), end; !ec && it != end; it.increment(ec)) {
      if (it->path().extension() != ".TXTR") {
        continue;
      }
      std::ifstream in(it->path(), std::ios::binary);
      const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), {});
      uint64_t hash;
      uint32_t width, height;
      if (HashTxtr(data, hash, width, height)) {
        wanted.emplace(hash, width, height);
      }
    }
  }
  if (wanted.empty()) {
    Finish(false, "Import the game first: the pack is for its characters.");
    return;
  }
  const fs::path from = PortUtf8::FromUtf8(folder), to = PortUtf8::FromUtf8(Folder() + name);
  fs::path making = to;
  making += ".new";
  fs::remove_all(making, ec);
  fs::create_directories(making);
  size_t found = 0, seen = 0;
  for (fs::recursive_directory_iterator it(from, fs::directory_options::skip_permission_denied); it != fs::recursive_directory_iterator(); ++it) {
    const std::string file = PortUtf8::ToUtf8(it->path().filename());
    uint64_t hash;
    uint32_t width, height;
    if (!it->is_regular_file(ec) || !ParseName(file, width, height, hash)) {
      continue;
    }
    ++seen;
    if (wanted.erase({hash, width, height}) != 0) {
      fs::copy_file(it->path(), making / it->path().filename());
      ++found;
    }
  }
  if (found == 0) {
    fs::remove_all(making, ec);
    Finish(false, seen == 0 ? "That folder has no texture pack (tex1_... .dds or .png files; a zip must be unpacked)."
                            : "None of that pack's " + std::to_string(seen) + " textures is of an imported character.");
    return;
  }
  fs::remove_all(to, ec);
  fs::rename(making, to);
  {
    std::lock_guard lock(sMutex);
    sInstalled[name] = found;
  }
  PortTextures::RequestCharacterReload();
  Finish(true, std::to_string(found) + " HD textures for the characters.");
} catch (const std::exception& e) {
  Finish(false, std::string("The pack could not be read: ") + e.what());
}
} // namespace

std::string Folder() {
  return PortPaths::UserFolder().empty() ? std::string() : PortPaths::UserFolder() + "character_textures/";
}

State Status() {
  std::lock_guard lock(sMutex);
  return sState;
}

bool Start(const std::string& name, const std::string& folder) {
  if (Folder().empty() || folder.empty()) {
    return false;
  }
  std::vector<std::string> mods;
  for (const auto& game : PortCharacters::kGames) {
    if (*game.mod != '\0') {
      mods.push_back(PortMods::Folder() + "/" + game.mod);
    }
  }
  {
    std::lock_guard lock(sMutex);
    if (sState.running) {
      return false;
    }
    sState = {};
    sState.running = true;
    sState.name = name;
    sState.message = "Looking for the characters' textures";
  }
  std::thread(Run, name, folder, std::move(mods)).detach();
  return true;
}

size_t Installed(const std::string& name) {
  std::lock_guard lock(sMutex);
  const auto known = sInstalled.find(name);
  return known != sInstalled.end() ? known->second : sInstalled[name] = CountFiles(name);
}

void Remove(const std::string& name) {
  std::error_code ec;
  fs::remove_all(PortUtf8::FromUtf8(Folder() + name), ec);
  {
    std::lock_guard lock(sMutex);
    sInstalled.erase(name);
  }
  PortTextures::RequestCharacterReload();
}
} // namespace PortCharacterTextures
