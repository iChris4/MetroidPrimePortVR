// The Trilogy HUD import: the image, the background run and the files it writes.

#include "port_trilogy_hud.h"

#include "port_bytes.h"
#include "port_disc_reader.h"
#include "port_log.h"
#include "port_mods.h"
#include "port_pal_languages.h"
#include "port_prompts.h"
#include "port_utf8_path.h"
#include "port_ws.h"

#include <aurora/dvd.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace PortTrilogyHud {
namespace {

std::mutex sMutex;
State sState;

fs::path ModFolder() { return PortUtf8::FromUtf8(PortMods::Folder()) / kModName; }
fs::path MenuFolder() { return PortUtf8::FromUtf8(PortMods::Folder()) / kMenuModName; }

void SetMessage(const std::string& message) {
  std::lock_guard lock(sMutex);
  sState.message = message;
}

// Metroid Prime's PAKs of a Trilogy image: its MP1 folder.
class Wii {
public:
  ~Wii() {
    if (m_image != nullptr) {
      aurora_disc_image_close(m_image);
    }
  }

  bool Open(const std::string& path, std::string& error) {
    char gameId[6] = {};
    m_image = aurora_disc_image_open(path.c_str(), gameId, nullptr, nullptr);
    if (m_image == nullptr) {
      error = "Could not open the image (not a Wii disc image, or unreadable).";
      return false;
    }
    if (std::memcmp(gameId, "R3M", 3) != 0) {
      error = "This is not Metroid Prime Trilogy (game " + std::string(gameId, 6) + ").";
      return false;
    }
    struct Pak {
      uint32_t index;
      uint32_t size;
      std::string name;
    };
    std::vector<Pak> paks;
    aurora_disc_image_list(
        m_image,
        [](u32 index, const char* name, u32 size, void* user) {
          std::string base(name);
          const size_t slash = base.rfind('/');
          base = slash == std::string::npos ? base : base.substr(slash + 1);
          std::string ext = base.size() > 4 ? base.substr(base.size() - 4) : std::string();
          std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
          if (ext == ".pak") {
            static_cast<std::vector<Pak>*>(user)->push_back({index, size, base});
          }
        },
        &paks);
    // RS5.pak has the Wii's own art and is mounted ahead of the rest.
    std::stable_sort(paks.begin(), paks.end(), [](const Pak& a, const Pak& b) {
      const auto rs5 = [](const Pak& pak) { return pak.name.compare(0, 3, "RS5") == 0; };
      return rs5(a) && !rs5(b);
    });
    for (const Pak& pak : paks) {
      if (aurora_disc_image_find(m_image, ("MP1/" + pak.name).c_str(), nullptr) != s32(pak.index)) {
        continue;
      }
      std::vector<uint8_t> header;
      PortMods::PakTable table;
      size_t needed = 0x10000;
      bool parsed = false;
      while (!parsed && needed <= (64u << 20)) {
        header.resize(std::min<size_t>(needed, pak.size));
        if (!ReadAt(pak.index, 0, header.data(), header.size())) {
          break;
        }
        parsed = PortMods::ParsePakTable(header.data(), header.size(), table, needed);
        if (!parsed && (header.size() >= pak.size || needed <= header.size())) {
          break;
        }
      }
      if (!parsed) {
        PortLog::Write("trilogy hud: MP1/%s has no table this reads\n", pak.name.c_str());
        continue;
      }
      ParsePakNames(header.data(), header.size(), m_names);
      for (const PortMods::PakResource& resource : table.resources) {
        m_resources.try_emplace(uint64_t(resource.type) << 32 | resource.id, Entry{pak.index, resource});
        if (resource.type == FourCC("CMDL") || resource.type == FourCC("TXTR") || resource.type == FourCC("FONT")) {
          m_types.try_emplace(resource.id, resource.type);
        }
      }
    }
    if (m_resources.empty()) {
      error = "The image has no Metroid Prime PAKs.";
      return false;
    }
    return true;
  }

  uint32_t Find(const char* name, uint32_t type) const {
    // Names keep their case on the disc; the game looks them up without it.
    for (const auto& [known, named] : m_names) {
      if (named.type == type && known.size() == std::strlen(name) &&
          std::equal(known.begin(), known.end(), name, [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
          })) {
        return named.id;
      }
    }
    return 0;
  }

  // A file of the image, whole. False when it has none, or it could not be written.
  bool Copy(const std::string& name, const fs::path& to) const {
    u32 size = 0;
    const s32 index = aurora_disc_image_find(m_image, name.c_str(), &size);
    void* handle = index >= 0 ? aurora_disc_image_file_open(m_image, u32(index)) : nullptr;
    if (handle == nullptr) {
      return false;
    }
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    std::vector<uint8_t> block(1u << 20);
    uint64_t done = 0;
    while (out && done < size) {
      const int64_t got = aurora_dvd_base_read(handle, block.data(), std::min<uint64_t>(block.size(), size - done));
      if (got <= 0) {
        break;
      }
      out.write(reinterpret_cast<const char*>(block.data()), std::streamsize(got));
      done += uint64_t(got);
    }
    aurora_dvd_base_close(handle);
    out.flush();
    return bool(out) && size != 0 && done == size;
  }

  uint32_t Type(uint32_t id) const {
    const auto found = m_types.find(id);
    return found != m_types.end() ? found->second : 0;
  }

  bool Read(uint32_t type, uint32_t id, std::vector<uint8_t>& out) {
    const auto found = m_resources.find(uint64_t(type) << 32 | id);
    if (found == m_resources.end()) {
      return false;
    }
    const Entry& entry = found->second;
    std::vector<uint8_t> raw(entry.resource.size);
    if (!ReadAt(entry.file, entry.resource.offset, raw.data(), raw.size())) {
      return false;
    }
    if (entry.resource.compressed == 0) {
      out = std::move(raw);
      return true;
    }
    // As the GameCube discs': the length, then a zlib stream (port_disc_reader.cpp).
    if (raw.size() < 6) {
      return false;
    }
    const size_t length = port::ReadBE32(raw.data());
    PortWs::Inflater inflater;
    inflater.SetKeepWindow(false);
    std::string inflated;
    if (!inflater.InflateMessage(std::string(raw.begin() + 6, raw.end()), inflated, length) ||
        inflated.size() != length) {
      return false;
    }
    out.assign(inflated.begin(), inflated.end());
    return true;
  }

private:
  struct Entry {
    uint32_t file;
    PortMods::PakResource resource;
  };

  bool ReadAt(uint32_t file, uint64_t offset, uint8_t* out, size_t size) {
    void* handle = aurora_disc_image_file_open(m_image, file);
    if (handle == nullptr) {
      return false;
    }
    size_t done = 0;
    if (aurora_dvd_base_seek(handle, int64_t(offset), 0) == int64_t(offset)) {
      while (done < size) {
        const int64_t got = aurora_dvd_base_read(handle, out + done, size - done);
        if (got <= 0) {
          break;
        }
        done += size_t(got);
      }
    }
    aurora_dvd_base_close(handle);
    return done == size;
  }

  AuroraDiscImage* m_image = nullptr;
  std::map<uint64_t, Entry> m_resources;
  std::map<uint32_t, uint32_t> m_types;
  std::map<std::string, Named> m_names;
};

// The main menu's movies, beside the HUD's mod so they can be turned off alone.
bool ImportMenu(const Wii& wii) {
  SetMessage("Copying the videos");
  const fs::path staging = PortUtf8::FromUtf8(PortMods::Folder()) / (std::string(".") + kMenuModName + ".importing");
  std::error_code ec;
  fs::remove_all(staging, ec);
  fs::create_directories(staging / "Video", ec);
  bool ok = !ec;
  for (const Movie& movie : kMovies) {
    ok = ok && wii.Copy(movie.trilogy, staging / "Video" / movie.name);
  }
  if (ok) {
    fs::remove_all(MenuFolder(), ec);
    ec.clear();
    fs::rename(staging, MenuFolder(), ec);
    ok = !ec;
  }
  if (!ok) {
    PortLog::Write("trilogy hud: the videos could not be copied\n");
    fs::remove_all(staging, ec);
  }
  return ok;
}

bool Import(const std::string& path, std::string& message) {
  if (PortMods::Folder().empty()) {
    message = "There is no mods folder to write to.";
    return false;
  }
  Wii wii;
  if (!wii.Open(path, message)) {
    return false;
  }
  std::vector<Wanted> wanted;
  for (const Root& root : kRoots) {
    const uint32_t id = wii.Find(root.name, root.type);
    if (id == 0) {
      message = "The image doesn't have " + std::string(root.name) + ".";
      return false;
    }
    wanted.push_back({root.type, id, root.id});
  }
  std::vector<Root> more(std::begin(kScanRoots), std::end(kScanRoots));
  more.insert(more.end(), std::begin(kAimRoots), std::end(kAimRoots));
  more.insert(more.end(), {kConsole, kPause});
  for (const Root& root : more) {
    if (const uint32_t id = wii.Find(root.name, root.type); id != 0) {
      wanted.push_back({root.type, id, root.id});
    }
  }
  SetMessage("Reading this disc");
  PortDiscReader disc;
  disc.Index();

  SetMessage("Writing the mod");
  // Beside the mods folder's mods under a name the loader skips, then renamed.
  const fs::path staging = PortUtf8::FromUtf8(PortMods::Folder()) / (std::string(".") + kModName + ".importing");
  std::error_code ec;
  fs::remove_all(staging, ec);
  fs::create_directories(staging, ec);
  if (ec) {
    message = "Could not create " + PortUtf8::ToUtf8(staging) + ".";
    return false;
  }
  Io io;
  io.wiiType = [&wii](uint32_t id) { return wii.Type(id); };
  io.wii = [&wii](uint32_t type, uint32_t id, std::vector<uint8_t>& out) { return wii.Read(type, id, out); };
  io.discHas = [&disc](uint32_t id) { return disc.HasId(id); };
  io.prompt = [](uint32_t id) { return PortPrompts::IsPromptAsset(id); };
  io.disc = [&disc](uint32_t type, uint32_t id, std::vector<uint8_t>& out) { return disc.Read(type, id, out); };
  io.write = [&staging](const std::string& name, const std::vector<uint8_t>& data) {
    std::ofstream out(staging / name, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    out.flush();
    return bool(out);
  };
  int files = 0;
  bool ok = Convert(io, wanted, files, message);
  if (ok) {
    fs::remove_all(ModFolder(), ec);
    ec.clear();
    fs::rename(staging, ModFolder(), ec);
    if (ec) {
      message = "Could not move the files to " + PortUtf8::ToUtf8(ModFolder()) + ". Restart the game and try again.";
      ok = false;
    }
  }
  if (!ok) {
    fs::remove_all(staging, ec);
    return false;
  }
  const bool menu = ImportMenu(wii);
  message = "Added Trilogy's HUD and radial menus (" + std::to_string(files) + " files)" +
            (menu ? " and its videos" : "") + ". Restart the game. For the radial menus, bind Beam menu and Visor menu (F1 > Controls > Remap).";
  // The image has French, German, Italian and Spanish text too, on the USA disc as well.
  if (PortPalLanguages::Installed() == 0 && PortPalLanguages::Start(path)) {
    message += " Its languages are being added: F1 > Game > Language.";
  }
  return true;
}

} // namespace

bool Start(const std::string& path) {
  std::lock_guard lock(sMutex);
  if (sState.running) {
    return false;
  }
  sState = {};
  sState.running = true;
  sState.message = "Reading the Trilogy image";
  // Detached: a static joinable thread would call std::terminate at exit.
  std::thread([path] {
    std::string message;
    const bool ok = Import(path, message);
    PortLog::Write("trilogy hud: %s\n", message.c_str());
    std::lock_guard lock(sMutex);
    sState.running = false;
    sState.finished = true;
    sState.ok = ok;
    sState.message = message;
  }).detach();
  return true;
}

State Status() {
  std::lock_guard lock(sMutex);
  return sState;
}

bool Installed() {
  if (PortMods::Folder().empty()) {
    return false;
  }
  std::error_code ec;
  return fs::is_directory(ModFolder(), ec);
}

bool Complete() {
  char name[16];
  std::snprintf(name, sizeof(name), "%08X.CMDL", unsigned(kConsole.id));
  std::error_code ec;
  return Installed() && fs::exists(ModFolder() / name, ec) &&
         (!MenuInstalled() || fs::exists(MenuFolder() / "Video" / "attract0.thp", ec));
}

bool MenuInstalled() {
  if (PortMods::Folder().empty()) {
    return false;
  }
  std::error_code ec;
  return fs::is_directory(MenuFolder(), ec);
}

bool IsMenuMovie(const char* path) {
  const std::vector<PortMods::ModInfo>& mods = PortMods::CurrentStatus().mods;
  if (std::none_of(mods.begin(), mods.end(),
                   [](const PortMods::ModInfo& mod) { return mod.enabled && mod.name == kMenuModName; })) {
    return false;
  }
  const std::string name = std::string(path).substr(std::string(path).rfind('/') + 1);
  // An import made before some of them lacks those.
  std::error_code ec;
  return std::any_of(std::begin(kMovies), std::end(kMovies), [&](const Movie& movie) {
    return name == movie.name && fs::exists(MenuFolder() / "Video" / movie.name, ec);
  });
}

bool Remove() {
  {
    std::lock_guard lock(sMutex);
    if (sState.running) {
      return false;
    }
    sState = {};
  }
  std::error_code ec;
  fs::remove_all(ModFolder(), ec);
  if (!ec) {
    fs::remove_all(MenuFolder(), ec);
  }
  return !ec;
}

} // namespace PortTrilogyHud
