// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "port_build_info.h"
#include "port_json_writer.h"
#include "port_log.h"
#include "port_paths.h"
#include "port_utf8_path.h"
#include <chrono>
#include <filesystem>
#include <fstream>
namespace PortVr {
// Game-thread only. Kept outside the main log so rich pose samples do not
// bury crash messages. At most two 32 MiB files, flushed four times a second.
class OffhandTrace {
  using Clock = std::chrono::steady_clock;
  std::ofstream file;
  std::filesystem::path path;
  Clock::time_point start = Clock::now(), lastPose{}, lastFlush{};
  size_t bytes = 0;
  bool attempted = false;
  std::string status;
  void Open(bool rotate) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (rotate && std::filesystem::exists(path, ec)) {
      auto previous = path;
      previous += ".previous";
      std::filesystem::remove(previous, ec);
      ec.clear();
      std::filesystem::rename(path, previous, ec);
      if (ec) {
        PortLog::Write("[vr] off-hand trace: could not rotate existing trace\n");
        return;
      }
    }
    file.open(path, std::ios::binary | std::ios::out | std::ios::app);
    if (!file) {
      PortLog::Write("[vr] off-hand trace: could not open trace file\n");
      return;
    }
    bytes = 0;
    auto j = Record("session", 0);
    j.Key("schema")
        .Number(2)
        .Key("revision")
        .String(kMpBuildRevision)
        .Key("version")
        .String(kMpPrimedGunVersion)
        .Key("world_axes")
        .String("X right, Y forward, Z up; positions in game units")
        .Key("xr_axes")
        .String("X right, Y up, -Z forward; positions in metres; quaternion xyzw")
        .Key("sample_hz")
        .Number(20)
        .Key("skeleton_hz")
        .Number(5)
        .Key("utc_epoch_ms")
        .Number(std::chrono::duration_cast< std::chrono::milliseconds >(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count());
    Write(j.EndObject().Take());
  }

public:
  uint64_t poseSequence = 0, lastRenderSequence = 0;
  uint32_t poseFrame = 0;
  ~OffhandTrace() {
    if (file.is_open()) {
      auto j = Record("session_end", poseFrame);
      Write(j.EndObject().Take());
      file.flush();
    }
  }
  void Enable(bool enabled) {
    if (!enabled) {
      if (file.is_open()) {
        auto j = Record("disabled", poseFrame);
        Write(j.EndObject().Take());
        file.flush();
        file.close();
      }
      attempted = false;
      return;
    }
    if (file.is_open() || attempted)
      return;
    attempted = true;
    path = PortUtf8::FromUtf8(PortPaths::UserFolder()) / "offhand_diagnostics.jsonl";
    Open(true);
    if (file.is_open())
      PortLog::Write("[vr] detailed off-hand trace enabled: %s\n", PortUtf8::ToUtf8(path).c_str());
  }
  bool IsOpen() const { return file.is_open(); }
  double Milliseconds() const {
    return std::chrono::duration< double, std::milli >(Clock::now() - start).count();
  }
  port::JsonWriter Record(const char* event, uint32_t frame) const {
    port::JsonWriter j;
    j.BeginObject()
        .Key("event")
        .String(event)
        .Key("ms")
        .Number(Milliseconds())
        .Key("tick")
        .Number(frame);
    return j;
  }
  void Write(const std::string& record) {
    if (!file.is_open())
      return;
    if (bytes + record.size() > 32 * 1024 * 1024) {
      file.flush();
      file.close();
      Open(true);
      if (!file.is_open())
        return;
    }
    file << record << '\n';
    bytes += record.size() + 1;
    if (Clock::now() - lastFlush > std::chrono::milliseconds(250)) {
      file.flush();
      lastFlush = Clock::now();
    }
  }
  bool StatusChanged(const char* reason) {
    if (!IsOpen() || status == reason)
      return false;
    status = reason;
    return true;
  }
  bool Sample(uint32_t frame, bool force = false) {
    if (!IsOpen() || (!force && Clock::now() - lastPose < std::chrono::milliseconds(50)))
      return false;
    lastPose = Clock::now();
    poseFrame = frame;
    ++poseSequence;
    return true;
  }
};
} // namespace PortVr
