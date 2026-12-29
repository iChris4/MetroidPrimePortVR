// The Prime 3 suits import in the game (port_remastered_import.h, StartPrime3SuitsImport): the user's
// Metroid Prime 3: Corruption image (or a Trilogy image's MP3 folder) and the open disc, through
// PortPrime3Suits::Import (port_prime3_suits.h), into <mods>/prime3-suits. Like the Dread and Echoes
// imports it shares the Remastered import's state, thread and cancel flag; one of them runs at a time.

#include "port_remastered_import_internal.h"

#include "port_mods.h"
#include "port_other_m_mod.h"
#include "port_prime3_suits.h"
#include "port_utf8_path.h"

#include <aurora/dvd.h>

#include <cstring>
#include <fstream>
#include <iterator>

namespace PortRemastered {
namespace ImportDetail {
namespace {

constexpr const char* kPrime3Staging = ".prime3-suits.staging";
constexpr const char* kPrime3Old = ".prime3-suits.old";
constexpr const char* kPrime3Done = ".done";  // in the staging folder once it is complete

using PortUtf8::FromUtf8;

using PortUtf8::ToUtf8;

bool WriteFile(const fs::path& path, const std::vector<uint8_t>& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  return bool(out);
}

// The Prime 3 image's PAKs, indexed by resource; entries read and decompressed on demand.
class Prime3Disc {
public:
  ~Prime3Disc() {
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
    const bool trilogy = std::memcmp(gameId, "R3M", 3) == 0;
    if (!trilogy && std::memcmp(gameId, "RM3", 3) != 0) {
      error = "This is not Metroid Prime 3: Corruption or Metroid Prime Trilogy (game " + std::string(gameId, 6) + ").";
      return false;
    }
    // Where Samus is: her cutscene body in the first planet's PAK, the rest in the game's own.
    for (const char* name : {"InGameDVD.pak", "SamusGun.pak", "NoARAM.pak", "MiscData.pak", "Metroid1.pak"}) {
      u32 size = 0;
      const s32 index = aurora_disc_image_find(m_image, ((trilogy ? "MP3/" : "") + std::string(name)).c_str(), &size);
      if (index < 0) {
        continue;
      }
      std::vector<uint8_t> header;
      std::vector<PortPrime3Suits::Resource> resources;
      size_t needed = 0x10000;
      while (needed != 0 && needed <= (64u << 20) && header.size() < size) {
        const size_t want = std::min<size_t>(std::max<size_t>(needed, 0x10000), size);
        if (want <= header.size()) {
          break;
        }
        header.resize(want);
        resources.clear();
        if (!ReadAt(uint32_t(index), 0, header.data(), header.size()) ||
            PortPrime3Suits::ParsePak(header.data(), header.size(), resources, needed)) {
          break;
        }
      }
      for (const PortPrime3Suits::Resource& resource : resources) {
        m_resources.try_emplace({resource.type, resource.id}, Entry{uint32_t(index), resource});
      }
    }
    if (m_resources.empty()) {
      error = "The image has no Metroid Prime 3 PAKs.";
      return false;
    }
    return true;
  }

  bool Read(uint32_t type, uint64_t id, std::vector<uint8_t>& out) {
    const auto found = m_resources.find({type, id});
    if (found == m_resources.end()) {
      return false;
    }
    const Entry& entry = found->second;
    std::vector<uint8_t> raw(entry.resource.size);
    if (!ReadAt(entry.file, entry.resource.offset, raw.data(), raw.size())) {
      return false;
    }
    if (!entry.resource.compressed) {
      out = std::move(raw);
      return true;
    }
    std::string why;
    if (!PortPrime3Suits::Decompress(raw.data(), raw.size(), out, &why)) {
      PortLog::Write("prime3: %08X%08X: %s\n", unsigned(id >> 32), unsigned(id), why.c_str());
      return false;
    }
    return true;
  }

private:
  struct Entry {
    uint32_t file;
    PortPrime3Suits::Resource resource;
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
  std::map<std::pair<uint32_t, uint64_t>, Entry> m_resources;
};

// The finished staging folder in place of <mods>/prime3-suits. False (staging kept, for the next
// start's ApplyPendingImport) when a rename fails, as it can on Windows with a file still open.
bool MovePrime3IntoPlace(const fs::path& mods) {
  std::error_code ec;
  const fs::path staging = mods / kPrime3Staging;
  if (!fs::exists(staging / kPrime3Done, ec)) {
    return false;
  }
  const fs::path target = mods / PortPrime3Suits::kModName;
  const fs::path old = mods / kPrime3Old;
  fs::remove_all(old, ec);
  ec.clear();
  const bool had = fs::exists(target, ec);
  if (had) {
    fs::rename(target, old, ec);
    if (ec) {
      PortLog::Write("prime3: could not set aside %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
      return false;
    }
  }
  fs::rename(staging, target, ec);
  if (ec) {
    PortLog::Write("prime3: could not move the import to %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
    if (had) {
      std::error_code restore;
      fs::rename(old, target, restore);
    }
    return false;
  }
  fs::remove(target / kPrime3Done, ec);
  fs::remove_all(old, ec);
  return true;
}

void RunPrime3(std::string imagePath, fs::path mods) {
  auto fail = [](const std::string& message) { Finish(false, sCancel ? std::string("Cancelled.") : message); };
  SetMessage("Opening the Prime 3 image");
  std::string error;
  Prime3Disc prime3;
  if (!prime3.Open(imagePath, error)) {
    fail(error);
    return;
  }
  SetMessage("Reading the disc");
  Retail retail;
  if (!retail.Index(error)) {
    fail(error);
    return;
  }
  const fs::path staging = mods / kPrime3Staging;
  std::error_code ec;
  fs::remove_all(staging, ec);
  ec.clear();
  fs::create_directories(staging, ec);
  if (ec) {
    fail("Cannot write " + ToUtf8(staging) + ": " + ec.message());
    return;
  }
  PortPrime3Suits::Io io;
  io.prime3 = [&prime3](uint32_t type, uint64_t id, std::vector<uint8_t>& out) { return prime3.Read(type, id, out); };
  io.retail = [&retail](uint32_t type, uint32_t id, std::vector<uint8_t>& out) { return retail.Read(type, id, out); };
  io.retailId = [&retail](uint32_t id) { return retail.HasId(id); };
  io.write = [&staging](const std::string& name, const std::vector<uint8_t>& data) {
    return WriteFile(staging / FromUtf8(name), data);
  };
  io.otherM = [](const std::string& name, std::vector<uint8_t>& out) {
    std::ifstream in(FromUtf8(PortMods::Folder()) / PortOtherM::kModName / name, std::ios::binary);
    out.assign(std::istreambuf_iterator<char>(in), {});
    return !out.empty();
  };
  io.log = [](const std::string& line) {
    PortLog::Write("%s\n", line.c_str());
    AddLine(line);
  };
  io.cancelled = [] { return sCancel.load(); };
  io.progress = [](size_t done, size_t total) {
    {
      std::lock_guard<std::mutex> lock(sStateMutex);
      sState.done = int(done);
      sState.total = int(total);
    }
    SetMessage("Converting Samus's suits (" + std::to_string(done) + " of " + std::to_string(total) + ")");
  };
  PortPrime3Suits::Result result;
  if (!PortPrime3Suits::Import(io, result, error)) {
    fs::remove_all(staging, ec);
    fail(error);
    return;
  }
  const std::string stamp =
      std::to_string(PortPrime3Suits::kVersion) + "\n" + std::string(MP_BUILD_REVISION) + "\n";
  if (!WriteFile(staging / PortPrime3Suits::kStampName, std::vector<uint8_t>(stamp.begin(), stamp.end())) ||
      !WriteFile(staging / kPrime3Done, {})) {
    fs::remove_all(staging, ec);
    fail("Cannot write " + ToUtf8(staging));
    return;
  }
  if (sCancel.load()) {
    fs::remove_all(staging, ec);
    fail("cancelled");
    return;
  }
  const bool placed = MovePrime3IntoPlace(mods);
  std::string message = std::to_string(result.bodies + result.arms) + " suit models, " +
                        std::to_string(result.characters) + " characters, " +
                        std::to_string(result.balls) + " Morph Balls and the arm cannon converted";
  message += placed ? "." : "; it is installed at the next start.";
  Finish(true, message);
}

}  // namespace

bool ApplyPendingPrime3Import() {
  const std::string mods = PortMods::Folder();
  return !mods.empty() && MovePrime3IntoPlace(FromUtf8(mods));
}

}  // namespace ImportDetail

using namespace ImportDetail;

bool StartPrime3SuitsImport(const std::string& imagePath) {
  {
    std::lock_guard<std::mutex> lock(sStateMutex);
    if (sState.running) {
      return false;
    }
  }
  if (sThread.joinable()) {
    sThread.join();
  }
  const std::string mods = PortMods::Folder();
  std::lock_guard<std::mutex> lock(sStateMutex);
  sState = {};
  if (mods.empty()) {
    sState.finished = true;
    sState.message = "There is no mods folder to write to.";
    return false;
  }
  if (imagePath.empty()) {
    sState.finished = true;
    sState.message = "Pick the Metroid Prime 3 or Trilogy disc image.";
    return false;
  }
  PortLog::Write("prime3: importing Samus's suits from %s\n", imagePath.c_str());
  sCancel = false;
  sState.running = true;
  sState.message = "Starting";
  sThread = std::thread(RunPrime3, imagePath, FromUtf8(mods));
  return true;
}

int RunPrime3SuitsImportFromCommandLine(const std::string& imagePath) {
  if (!StartPrime3SuitsImport(imagePath)) {
    std::fprintf(stderr, "%s\n", ImportStatus().message.c_str());
    return 1;
  }
  std::string shown;
  for (;;) {
    const ImportState state = ImportStatus();
    if (state.message != shown) {
      shown = state.message;
      std::printf("%s\n", shown.c_str());
      std::fflush(stdout);
    }
    if (!state.running) {
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
  }
  StopImport();
  const ImportState state = ImportStatus();
  for (const std::string& line : state.lines) {
    std::printf("  %s\n", line.c_str());
  }
  return state.ok ? 0 : 1;
}

}  // namespace PortRemastered
