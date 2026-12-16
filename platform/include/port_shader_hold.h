// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

// PrimedGun: whether the boot waits on its first logo for the startup shader compile.
//
// Aurora compiles the pipeline cache and the shipped shader lists in the background at every
// start. With the driver's binaries cached (a warm start) that takes a few seconds and the game
// goes straight in. Cold (a new install, an app or GPU driver update) it takes minutes, and until
// it is done the PC skips draws whose shader is not ready and the Quest stops for each one (a
// multiview eye pass must not skip one). This measures the first second of the compile and, when
// the rest would take longer than kHoldEtaSeconds, keeps the boot on the logo, with the compile
// toast, until the queue drains or the player presses A. Game thread; no state outside the object.
// Same file in MetroidPrimePortVR and MetroidPrime2PortVR (tests/port_shader_hold.cpp).
namespace PortShaderHold {

inline constexpr double kProbeSeconds = 1.0;
// A warm Quest 3 compiles its list in 2-3 s; a cold one needs one to two minutes.
inline constexpr double kHoldEtaSeconds = 5.0;
// No pipeline built for this long while holding: the compile is stuck (or paused); let go.
inline constexpr double kStallSeconds = 30.0;

enum class State : uint8_t { Probing, Holding, Released };
enum class Release : uint8_t { None, Done, Fast, Skipped, Disabled, Paused, Stalled };

inline const char* ReleaseName(Release why) noexcept {
  switch (why) {
  case Release::Done:
    return "compile done";
  case Release::Fast:
    return "warm start";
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
  State Update(double now, uint32_t created, uint32_t queued, bool skip, bool enabled, bool paused) noexcept {
    if (m_state == State::Released) {
      return m_state;
    }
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
  double m_start = 0.0;
  double m_holdStart = -1.0;
  double m_lastProgress = 0.0;
  double m_eta = -1.0;
  uint32_t m_startCreated = 0;
  uint32_t m_lastCreated = 0;
};

} // namespace PortShaderHold
