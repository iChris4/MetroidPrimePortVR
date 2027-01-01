// The Metroid: Other M import in the game (port_remastered_import.h, StartOtherMImport): the user's own disc
// image, through PortOtherM::Import, into <mods>/other-m. It shares the Remastered import's state, thread and cancel flag; one of them runs at a time.

#include "port_remastered_import_internal.h"

#include "port_other_m.h"
#include "port_other_m_mod.h"
#include "port_prime3_suits.h"
#include "port_prime3_suits_mod.h"
#include "port_utf8_path.h"

#include <aurora/dvd.h>

#include <cstring>

namespace PortRemastered {
namespace ImportDetail {
namespace {

constexpr const char* kOtherMStaging = ".other-m.staging";
constexpr const char* kOtherMOld = ".other-m.old";
constexpr const char* kOtherMDone = ".done"; // in the staging folder once it is complete

using PortUtf8::FromUtf8;
using PortUtf8::ToUtf8;

bool WriteFile(const fs::path& path, const std::vector<uint8_t>& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  return bool(out);
}

// The finished staging folder in place of <mods>/other-m; false (staging kept, for the next
// start) when a rename fails, as it can on Windows with a file still open.
bool MoveOtherMIntoPlace(const fs::path& mods) {
  std::error_code ec;
  const fs::path staging = mods / kOtherMStaging, target = mods / PortOtherM::kModName, old = mods / kOtherMOld;
  if (!fs::exists(staging / kOtherMDone, ec)) {
    return false;
  }
  fs::remove_all(old, ec);
  ec.clear();
  const bool had = fs::exists(target, ec);
  if (had) {
    fs::rename(target, old, ec);
    if (ec) {
      PortLog::Write("other m: could not set aside %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
      return false;
    }
  }
  fs::rename(staging, target, ec);
  if (ec) {
    PortLog::Write("other m: could not move the import to %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
    if (had) {
      std::error_code restore;
      fs::rename(old, target, restore);
    }
    return false;
  }
  fs::remove(target / kOtherMDone, ec);
  fs::remove_all(old, ec);
  return true;
}

class OtherMDisc {
public:
  ~OtherMDisc() {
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
    if (std::memcmp(gameId, "R3O", 3) != 0) {
      error = "This is not Metroid: Other M (game " + std::string(gameId, 6) + ").";
      return false;
    }
    return true;
  }
  bool Read(const std::string& name, std::vector<uint8_t>& out) {
    u32 size = 0;
    const s32 index = aurora_disc_image_find(m_image, name.c_str(), &size);
    void* const handle = index < 0 || size > (64u << 20) ? nullptr : aurora_disc_image_file_open(m_image, u32(index));
    if (handle == nullptr) {
      return false;
    }
    out.resize(size);
    size_t done = 0;
    while (done < out.size()) {
      const int64_t got = aurora_dvd_base_read(handle, out.data() + done, out.size() - done);
      if (got <= 0) {
        break;
      }
      done += size_t(got);
    }
    aurora_dvd_base_close(handle);
    return done == out.size();
  }

private:
  AuroraDiscImage* m_image = nullptr;
};

void RunOtherM(std::string imagePath, fs::path mods) {
  SetMessage("Opening Metroid: Other M");
  std::string error;
  OtherMDisc files;
  if (!files.Open(imagePath, error)) {
    Finish(false, error);
    return;
  }
  SetMessage("Reading the disc");
  Retail retail;
  if (!retail.Index(error)) {
    Finish(false, error);
    return;
  }
  const fs::path staging = mods / kOtherMStaging;
  std::error_code ec;
  fs::remove_all(staging, ec);
  ec.clear();
  fs::create_directories(staging, ec);
  if (ec) {
    Finish(false, "Cannot write " + ToUtf8(staging) + ": " + ec.message());
    return;
  }
  SetMessage("Converting the characters");
  PortOtherM::Io io;
  io.file = [&files](const std::string& name, std::vector<uint8_t>& out) { return files.Read(name, out); };
  io.retail = [&retail](uint32_t type, uint32_t id, std::vector<uint8_t>& out) { return retail.Read(type, id, out); };
  io.retailId = [&retail](uint32_t id) { return retail.HasId(id); };
  io.write = [&staging](const std::string& name, const std::vector<uint8_t>& data) {
    return WriteFile(staging / FromUtf8(name), data);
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
    SetMessage("Converting the characters (" + std::to_string(done) + " of " + std::to_string(total) + ")");
  };
  size_t converted = 0;
  bool done = PortOtherM::Import(io, converted, error) &&
              PortPrime3Suits::WithOtherMPistol(
                  {FilesOf(mods / PortPrime3Suits::kModName), FilesOf(staging), io.retail, io.write}, error);
  if (done) {
    const std::string stamp =
        std::to_string(PortOtherM::kVersion) + "\n" + std::string(MP_BUILD_REVISION) + "\n";
    done = WriteFile(staging / PortOtherM::kStampName, std::vector<uint8_t>(stamp.begin(), stamp.end())) &&
           WriteFile(staging / kOtherMDone, {});
    if (!done) {
      error = "Cannot write " + ToUtf8(staging);
    }
  }
  if (!done || sCancel.load()) {
    fs::remove_all(staging, ec);
    Finish(false, sCancel.load() ? "Cancelled." : error);
    return;
  }
  const bool placed = MoveOtherMIntoPlace(mods);
  Finish(true, std::to_string(converted) + " characters converted" +
                   (placed ? "." : "; they are installed at the next start."));
}

} // namespace

bool ApplyPendingOtherMImport() {
  const std::string mods = PortMods::Folder();
  return !mods.empty() && MoveOtherMIntoPlace(FromUtf8(mods));
}

} // namespace ImportDetail

using namespace ImportDetail;

bool StartOtherMImport(const std::string& imagePath) {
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
    sState.message = "Pick your Metroid: Other M disc image.";
    return false;
  }
  PortLog::Write("other m: importing from %s\n", imagePath.c_str());
  sCancel = false;
  sState.running = true;
  sState.message = "Starting";
  sThread = std::thread(RunOtherM, imagePath, FromUtf8(mods));
  return true;
}

} // namespace PortRemastered
