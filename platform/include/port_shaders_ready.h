// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <utility>

// PrimedGun: tells the launchers that a start of the game built its whole shader list.
//
// The launchers' Compile Shaders runs the startup compile alone (`--compile-shaders`), then records
// that the shaders are compiled for this build and these settings; they start it by themselves when
// that record is missing. A start that is played compiles the same list at its boot (the hold on
// the first logo, port_shader_hold.h), so once that queue has drained the game writes
// <user folder>/shaders-ready.txt ("ready <built>"), and the launcher records the same thing when
// the game is gone instead of compiling again at its next opening. Nothing is written when the
// queue was never seen non-empty (MP_PIPELINE_LAZY: no startup compile) or when the player quits
// before it drains. Game thread. Same file in MetroidPrimePortVR and MetroidPrime2PortVR
// (tests/port_shaders_ready.cpp).
namespace PortShadersReady {

inline constexpr const char* kFileName = "shaders-ready.txt";

// True once, at the first update that sees the startup queue empty after it was seen non-empty.
class Tracker {
public:
  bool Update(uint32_t queued) {
    if (m_done) {
      return false;
    }
    if (queued > 0) {
      m_seenQueued = true;
      return false;
    }
    if (!m_seenQueued) {
      return false;
    }
    m_done = true;
    return true;
  }

  bool Done() const { return m_done; }

private:
  bool m_seenQueued = false;
  bool m_done = false;
};

namespace detail {
inline std::string gMarkerPath;
inline Tracker gTracker;
} // namespace detail

// The marker's full path (<user folder>/shaders-ready.txt), set once the user folder is known; an
// empty path writes nothing.
inline void SetMarkerPath(std::string path) { detail::gMarkerPath = std::move(path); }

// Once per frame with aurora's pipeline counts (AuroraStats queuedPipelines, createdPipelines).
inline void Tick(uint32_t queued, uint32_t created) {
  if (detail::gTracker.Update(queued) && !detail::gMarkerPath.empty()) {
    std::ofstream(detail::gMarkerPath, std::ios::trunc) << "ready " << created << '\n';
  }
}

} // namespace PortShadersReady
