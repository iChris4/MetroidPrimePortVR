// The Metroid Prime Hunters import in the game (port_remastered_import.h, StartHuntersImport): the user's
// own .nds, or a file in the archives folder of one already taken apart, through PortHunters::Import, into
// <mods>/hunters. It shares the Remastered import's state, thread and cancel flag; one of them runs at a time.

#include "port_remastered_import_internal.h"

#include "port_hunters.h"
#include "port_hunters_mod.h"
#include "port_utf8_path.h"

#include <iterator>
#include <map>

namespace PortRemastered {
namespace ImportDetail {
namespace {

constexpr const char* kHuntersStaging = ".hunters.staging";
constexpr const char* kHuntersOld = ".hunters.old";
constexpr const char* kHuntersDone = ".done"; // in the staging folder once it is complete

using PortUtf8::FromUtf8;
using PortUtf8::ToUtf8;

bool WriteFile(const fs::path& path, const std::vector<uint8_t>& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  return bool(out);
}

// The finished staging folder in place of <mods>/hunters; false (staging kept, for the next
// start) when a rename fails, as it can on Windows with a file still open.
bool MoveHuntersIntoPlace(const fs::path& mods) {
  std::error_code ec;
  const fs::path staging = mods / kHuntersStaging, target = mods / PortHunters::kModName, old = mods / kHuntersOld;
  if (!fs::exists(staging / kHuntersDone, ec)) {
    return false;
  }
  fs::remove_all(old, ec);
  ec.clear();
  const bool had = fs::exists(target, ec);
  if (had) {
    fs::rename(target, old, ec);
    if (ec) {
      PortLog::Write("hunters: could not set aside %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
      return false;
    }
  }
  fs::rename(staging, target, ec);
  if (ec) {
    PortLog::Write("hunters: could not move the import to %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
    if (had) {
      std::error_code restore;
      fs::rename(old, target, restore);
    }
    return false;
  }
  fs::remove(target / kHuntersDone, ec);
  fs::remove_all(old, ec);
  return true;
}

std::string InLowerCase(std::string text) {
  for (char& c : text) {
    c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
  }
  return text;
}

// The game's files, from its image or from a folder with its archives and models.
class HuntersFiles {
public:
  bool Open(const std::string& path, std::string& error) {
    const fs::path file = FromUtf8(path);
    std::error_code ec;
    if (InLowerCase(ToUtf8(file.extension())) == ".arc" && fs::is_directory(file.parent_path().parent_path() / "models", ec)) {
      m_folder = file.parent_path().parent_path();
      return true;
    }
    m_image.open(file, std::ios::binary);
    std::vector<PortHunters::RomFile> files;
    if (!m_image) {
      error = "Could not open the image.";
      return false;
    }
    if (!PortHunters::ListRom([this](uint64_t offset, uint8_t* out, size_t size) { return ReadAt(offset, out, size); }, files, &error)) {
      return false;
    }
    for (PortHunters::RomFile& entry : files) {
      m_files[entry.path] = entry;
    }
    return true;
  }
  bool Read(const std::string& path, std::vector<uint8_t>& out) {
    if (!m_folder.empty()) {
      std::ifstream in(m_folder / FromUtf8(path), std::ios::binary);
      out.assign(std::istreambuf_iterator<char>(in), {});
      return !out.empty();
    }
    const auto found = m_files.find(InLowerCase(path));
    if (found == m_files.end() || found->second.size > (32u << 20)) {
      return false;
    }
    out.resize(found->second.size);
    return ReadAt(found->second.offset, out.data(), out.size());
  }

private:
  bool ReadAt(uint64_t offset, uint8_t* out, size_t size) {
    m_image.clear();
    m_image.seekg(std::streamoff(offset));
    m_image.read(reinterpret_cast<char*>(out), std::streamsize(size));
    return size_t(m_image.gcount()) == size;
  }
  std::ifstream m_image;
  fs::path m_folder;
  std::map<std::string, PortHunters::RomFile> m_files;
};

void RunHunters(std::string imagePath, fs::path mods) {
  SetMessage("Opening Metroid Prime Hunters");
  std::string error;
  HuntersFiles files;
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
  const fs::path staging = mods / kHuntersStaging;
  std::error_code ec;
  fs::remove_all(staging, ec);
  ec.clear();
  fs::create_directories(staging, ec);
  if (ec) {
    Finish(false, "Cannot write " + ToUtf8(staging) + ": " + ec.message());
    return;
  }
  SetMessage("Converting the hunters");
  PortHunters::Io io;
  io.file = [&files](const std::string& path, std::vector<uint8_t>& out) { return files.Read(path, out); };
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
    SetMessage("Converting the hunters (" + std::to_string(done) + " of " + std::to_string(total) + ")");
  };
  size_t converted = 0;
  bool done = PortHunters::Import(io, converted, error);
  if (done) {
    const std::string stamp =
        std::to_string(PortHunters::kVersion) + "\n" + std::string(MP_BUILD_REVISION) + "\n";
    done = WriteFile(staging / PortHunters::kStampName, std::vector<uint8_t>(stamp.begin(), stamp.end())) &&
           WriteFile(staging / kHuntersDone, {});
    if (!done) {
      error = "Cannot write " + ToUtf8(staging);
    }
  }
  if (!done || sCancel.load()) {
    fs::remove_all(staging, ec);
    Finish(false, sCancel.load() ? "Cancelled." : error);
    return;
  }
  const bool placed = MoveHuntersIntoPlace(mods);
  Finish(true, std::to_string(converted) + " hunters converted" +
                   (placed ? "." : "; they are installed at the next start."));
}

} // namespace

bool ApplyPendingHuntersImport() {
  const std::string mods = PortMods::Folder();
  return !mods.empty() && MoveHuntersIntoPlace(FromUtf8(mods));
}

} // namespace ImportDetail

using namespace ImportDetail;

bool StartHuntersImport(const std::string& imagePath) {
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
    sState.message = "Pick your Metroid Prime Hunters image.";
    return false;
  }
  PortLog::Write("hunters: importing from %s\n", imagePath.c_str());
  sCancel = false;
  sState.running = true;
  sState.message = "Starting";
  sThread = std::thread(RunHunters, imagePath, FromUtf8(mods));
  return true;
}

} // namespace PortRemastered
