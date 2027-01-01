// The Prime pirates import in the game (port_remastered_import.h, StartPrimePiratesImport): the open
// disc's own Space Pirates, through PortPrime3Suits::ImportPrimePirates, into <mods>/prime-pirates. It
// shares the Remastered import's state, thread and cancel flag; one of them runs at a time.

#include "port_remastered_import_internal.h"

#include "port_prime3_suits.h"
#include "port_prime_pirates_mod.h"
#include "port_utf8_path.h"

namespace PortRemastered {
namespace ImportDetail {
namespace {

constexpr const char* kPiratesStaging = ".prime-pirates.staging";
constexpr const char* kPiratesOld = ".prime-pirates.old";
constexpr const char* kPiratesDone = ".done"; // in the staging folder once it is complete

using PortUtf8::FromUtf8;
using PortUtf8::ToUtf8;

bool WriteFile(const fs::path& path, const std::vector<uint8_t>& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
  return bool(out);
}

// The finished staging folder in place of <mods>/prime-pirates; false (staging kept, for the next
// start) when a rename fails, as it can on Windows with a file still open.
bool MovePiratesIntoPlace(const fs::path& mods) {
  std::error_code ec;
  const fs::path staging = mods / kPiratesStaging, target = mods / PortPrimePirates::kModName, old = mods / kPiratesOld;
  if (!fs::exists(staging / kPiratesDone, ec)) {
    return false;
  }
  fs::remove_all(old, ec);
  ec.clear();
  const bool had = fs::exists(target, ec);
  if (had) {
    fs::rename(target, old, ec);
    if (ec) {
      PortLog::Write("pirates: could not set aside %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
      return false;
    }
  }
  fs::rename(staging, target, ec);
  if (ec) {
    PortLog::Write("pirates: could not move the import to %s: %s\n", ToUtf8(target).c_str(), ec.message().c_str());
    if (had) {
      std::error_code restore;
      fs::rename(old, target, restore);
    }
    return false;
  }
  fs::remove(target / kPiratesDone, ec);
  fs::remove_all(old, ec);
  return true;
}

void RunPirates(fs::path mods) {
  SetMessage("Reading the disc");
  std::string error;
  Retail retail;
  if (!retail.Index(error)) {
    Finish(false, error);
    return;
  }
  const fs::path staging = mods / kPiratesStaging;
  std::error_code ec;
  fs::remove_all(staging, ec);
  ec.clear();
  fs::create_directories(staging, ec);
  if (ec) {
    Finish(false, "Cannot write " + ToUtf8(staging) + ": " + ec.message());
    return;
  }
  SetMessage("Converting the Space Pirates");
  PortEchoesSuits::Io io;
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
  size_t converted = 0;
  bool done = PortPrime3Suits::ImportPrimePirates(io, converted, error);
  if (done) {
    const std::string stamp =
        std::to_string(PortPrimePirates::kVersion) + "\n" + std::string(MP_BUILD_REVISION) + "\n";
    done = WriteFile(staging / PortPrimePirates::kStampName, std::vector<uint8_t>(stamp.begin(), stamp.end())) &&
           WriteFile(staging / kPiratesDone, {});
    if (!done) {
      error = "Cannot write " + ToUtf8(staging);
    }
  }
  if (!done || sCancel.load()) {
    fs::remove_all(staging, ec);
    Finish(false, sCancel.load() ? "Cancelled." : error);
    return;
  }
  const bool placed = MovePiratesIntoPlace(mods);
  Finish(true, std::to_string(converted) + " Space Pirates converted" +
                   (placed ? "." : "; they are installed at the next start."));
}

} // namespace

bool ApplyPendingPiratesImport() {
  const std::string mods = PortMods::Folder();
  return !mods.empty() && MovePiratesIntoPlace(FromUtf8(mods));
}

} // namespace ImportDetail

using namespace ImportDetail;

bool StartPrimePiratesImport() {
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
  PortLog::Write("pirates: importing the disc's Space Pirates\n");
  sCancel = false;
  sState.running = true;
  sState.message = "Starting";
  sThread = std::thread(RunPirates, FromUtf8(mods));
  return true;
}

} // namespace PortRemastered
