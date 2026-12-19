// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

// PrimedGun: whether the boot waits on its first logo for the startup shader compile.
//
// Aurora compiles the pipeline cache and the shipped shader lists in the background at every
// start. With the driver's binaries cached (a warm start) that only loads them: a few seconds,
// and the game goes straight in while the rest loads ("Loading shaders"). Cold (a new install, an
// app or GPU driver update) it compiles them: minutes, and until it is done the PC skips draws
// whose shader is not ready and the Quest stops for each one (a multiview eye pass must not skip
// one). This measures the first second and, when the rest would take longer than kHoldEtaSeconds
// and is a compile (the Dawn cache misses), keeps the boot on the logo, with the compile toast,
// until the queue drains or the player presses A. Game thread; no state outside the object.
// Same file in MetroidPrimePortVR and MetroidPrime2PortVR (tests/port_shader_hold.cpp).
namespace PortShaderHold {

inline constexpr double kProbeSeconds = 1.0;
// A warm Quest 3 loads its startup list (about 4,000 pipelines) in 7-10 s; a cold one compiles it in
// one to two minutes.
inline constexpr double kHoldEtaSeconds = 5.0;
// A start that loads cached binaries holds only past this: the game's first area is prefetched
// ahead of the rest, so a few seconds more in the background cost no visible hitch.
inline constexpr double kWarmHoldEtaSeconds = 20.0;
// A start is warm when at most 1 in kWarmMissShare of its Dawn cache lookups missed, out of at
// least kWarmMinLookups (a shader module and a pipeline per draw config: two or three each).
inline constexpr uint64_t kWarmMissShare = 20;
inline constexpr uint64_t kWarmMinLookups = 16;
// No pipeline built for this long while holding: the compile is stuck (or paused); let go.
inline constexpr double kStallSeconds = 30.0;

enum class State : uint8_t { Probing, Holding, Released };
enum class Release : uint8_t { None, Done, Fast, Cached, Skipped, Disabled, Paused, Stalled };

inline const char* ReleaseName(Release why) noexcept {
  switch (why) {
  case Release::Done:
    return "compile done";
  case Release::Fast:
    return "warm start";
  case Release::Cached:
    return "cached binaries, loading in the background";
  case Release::Skipped:
    return "skipped";
  case Release::Disabled:
    return "off";
  case Release::Paused:
    return "background builds paused";
  case Release::Stalled:
    return "no progress";
  case Release::None:
    break;
  }
  return "";
}

class Decider {
public:
  // now: seconds, any monotonic origin. created/queued: aurora's createdPipelines and
  // queuedPipelines. skip: A or Start was pressed since the last call. enabled: the setting.
  // paused: aurora holds background builds (aurora_set_background_pipelines_paused).
  // cacheHits/cacheMisses: the Dawn cache's lookups this session (aurora_get_dawn_cache_lookups);
  // none counted (0, 0) is a compile.
  State Update(double now, uint32_t created, uint32_t queued, bool skip, bool enabled, bool paused,
               uint64_t cacheHits = 0, uint64_t cacheMisses = 0) noexcept {
    if (m_state == State::Released) {
      return m_state;
    }
    m_warm = IsWarm(cacheHits, cacheMisses);
    if (!m_started) {
      m_started = true;
      m_start = now;
      m_startCreated = created;
      m_lastProgress = now;
      m_lastCreated = created;
    }
    if (created != m_lastCreated) {
      m_lastCreated = created;
      m_lastProgress = now;
    }
    if (!enabled) {
      return ReleaseFor(Release::Disabled);
    }
    if (paused) {
      return ReleaseFor(Release::Paused);
    }
    if (queued == 0) {
      return ReleaseFor(Release::Done);
    }
    if (m_state == State::Probing) {
      if (now - m_start < kProbeSeconds) {
        return m_state;
      }
      m_eta = EtaSeconds(now, created, queued);
      if (m_eta <= kHoldEtaSeconds) {
        return ReleaseFor(Release::Fast);
      }
      if (m_warm && m_eta <= kWarmHoldEtaSeconds) {
        return ReleaseFor(Release::Cached);
      }
      m_state = State::Holding;
      m_holdStart = now;
    }
    if (skip) {
      return ReleaseFor(Release::Skipped);
    }
    if (now - m_lastProgress >= kStallSeconds) {
      return ReleaseFor(Release::Stalled);
    }
    return m_state;
  }

  State state() const noexcept { return m_state; }
  Release released() const noexcept { return m_release; }
  // The estimate the probe made (seconds), or a negative value before it ends.
  double eta() const noexcept { return m_eta; }
  // The shaders come from the driver's cached binaries (the last Update's lookups): the toasts
  // say "Loading shaders" rather than "Compiling shaders".
  bool warm() const noexcept { return m_warm; }

  static bool IsWarm(uint64_t cacheHits, uint64_t cacheMisses) noexcept {
    const uint64_t lookups = cacheHits + cacheMisses;
    return lookups >= kWarmMinLookups && cacheMisses * kWarmMissShare <= lookups;
  }
  // When the hold began, for the log.
  double holdStart() const noexcept { return m_holdStart; }

  // Pipelines per second since the first call, and what the rest would take at that rate. A
  // probe that built none gives an estimate past any threshold.
  double EtaSeconds(double now, uint32_t created, uint32_t queued) const noexcept {
    const double elapsed = now - m_start;
    const double built = created >= m_startCreated ? static_cast<double>(created - m_startCreated) : 0.0;
    if (elapsed <= 0.0 || built <= 0.0) {
      return 1.0e9;
    }
    return static_cast<double>(queued) / (built / elapsed);
  }

private:
  State ReleaseFor(Release why) noexcept {
    m_state = State::Released;
    m_release = why;
    return m_state;
  }

  State m_state = State::Probing;
  Release m_release = Release::None;
  bool m_started = false;
  bool m_warm = false;
  double m_start = 0.0;
  double m_holdStart = -1.0;
  double m_lastProgress = 0.0;
  double m_eta = -1.0;
  uint32_t m_startCreated = 0;
  uint32_t m_lastCreated = 0;
};

} // namespace PortShaderHold
