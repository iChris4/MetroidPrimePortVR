// SPDX-License-Identifier: MIT
// PrimedGun: the boot's wait for the startup shader compile (platform/include/port_shader_hold.h):
// a warm start goes straight in, one loading cached binaries goes in while they load, a cold one
// holds until the queue drains, A ends the hold, and the setting, paused builds and a stuck compile
// let go. Same file in both PrimedGun forks.

#include "port_shader_hold.h"

#include <cstdio>
#include <cstdlib>

namespace {

using PortShaderHold::Decider;
using PortShaderHold::Release;
using PortShaderHold::State;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "shader hold regression failed: %s\n", what);
    std::abort();
  }
}

// Ticks at 60 Hz from t, building `rate` pipelines a second out of `queued`.
struct Compile {
  double t = 10.0;
  double rate = 0.0;
  double created = 100.0;
  double queued = 0.0;
  // Dawn cache lookups per pipeline built: found (cached binaries) and not found (compiled).
  double hitsPerPipeline = 0.0;
  double missesPerPipeline = 0.0;
  double hits = 0.0;
  double misses = 0.0;
  State Tick(Decider& hold, bool skip = false, bool enabled = true, bool paused = false) {
    const double step = 1.0 / 60.0;
    const double built = rate * step < queued ? rate * step : queued;
    created += built;
    queued -= built;
    hits += built * hitsPerPipeline;
    misses += built * missesPerPipeline;
    t += step;
    return hold.Update(t, static_cast<uint32_t>(created), static_cast<uint32_t>(queued + 0.999), skip, enabled,
                       paused, static_cast<uint64_t>(hits), static_cast<uint64_t>(misses));
  }
};

void WarmStartGoesStraightIn() {
  // A warm Quest 3: about 2,000 pipelines in 2-3 s.
  Decider hold;
  Compile c{.rate = 900.0, .queued = 2154.0};
  State s = State::Probing;
  // 61 ticks: sixty steps of 1/60 s add up to just under the probe second.
  for (int i = 0; i < 61 && s == State::Probing; ++i) {
    s = c.Tick(hold);
  }
  Check(s == State::Released, "a warm start is decided after the probe second");
  Check(hold.released() == Release::Fast, "a warm start is released as such");
  Check(hold.eta() > 0.0 && hold.eta() <= PortShaderHold::kHoldEtaSeconds, "its estimate is short");
}

void CachedBinariesLoadInTheBackground() {
  // The Quest 3 with the toured lists, warm: about 4,000 pipelines at 540 a second, every one
  // found in the Dawn cache (shader modules and pipeline: three lookups).
  Decider hold;
  Compile c{.rate = 540.0, .queued = 4170.0, .hitsPerPipeline = 3.0};
  State s = State::Probing;
  for (int i = 0; i < 61 && s == State::Probing; ++i) {
    s = c.Tick(hold);
  }
  Check(s == State::Released, "a start loading cached binaries is decided after the probe second");
  Check(hold.released() == Release::Cached, "and goes in while they load");
  Check(hold.eta() > PortShaderHold::kHoldEtaSeconds, "although the rest takes longer than a warm compile");
  Check(hold.warm(), "the toasts say it loads");
}

void CachedButSlowStillHolds() {
  // Cached binaries on a slow device: past kWarmHoldEtaSeconds, the boot waits for them too.
  Decider hold;
  Compile c{.rate = 100.0, .queued = 4170.0, .hitsPerPipeline = 3.0};
  for (int i = 0; i < 90; ++i) {
    c.Tick(hold);
  }
  Check(hold.state() == State::Holding, "a long load holds");
  Check(hold.warm(), "as a load, not a compile");
}

void FewHitsIsACompile() {
  // After an app update most rows are new: a few hits among the misses is still a compile.
  Decider hold;
  Compile c{.rate = 17.0, .queued = 2154.0, .hitsPerPipeline = 0.2, .missesPerPipeline = 2.8};
  for (int i = 0; i < 90; ++i) {
    c.Tick(hold);
  }
  Check(hold.state() == State::Holding, "a compile with some cached rows holds");
  Check(!hold.warm(), "and says it compiles");
}

void WarmThresholds() {
  using PortShaderHold::Decider;
  Check(!Decider::IsWarm(0, 0), "no lookups counted is a compile (no Dawn cache)");
  Check(!Decider::IsWarm(15, 0), "too few lookups to tell");
  Check(Decider::IsWarm(19, 1), "one miss in twenty is warm");
  Check(!Decider::IsWarm(18, 2), "two in twenty is not");
}

void ColdStartHoldsUntilDone() {
  // A cold Quest 3: about 17 pipelines a second.
  Decider hold;
  Compile c{.rate = 17.0, .queued = 2154.0};
  State s = State::Probing;
  int ticks = 0;
  while (s != State::Released && ticks < 60 * 600) {
    s = c.Tick(hold);
    ++ticks;
    if (ticks == 30) {
      Check(s == State::Probing, "half a second in, still measuring");
    }
    if (ticks == 90) {
      Check(s == State::Holding, "a cold start holds after the probe");
      Check(hold.eta() > 60.0, "its estimate is the rest of the queue at the measured rate");
    }
  }
  Check(hold.released() == Release::Done, "a cold start is released when the queue drains");
  Check(ticks > 60 * 100, "and not before");
}

void ATheSkip() {
  Decider hold;
  Compile c{.rate = 17.0, .queued = 2154.0};
  for (int i = 0; i < 120; ++i) {
    c.Tick(hold);
  }
  Check(hold.state() == State::Holding, "holding before the press");
  Check(c.Tick(hold, true) == State::Released, "A ends the hold");
  Check(hold.released() == Release::Skipped, "as a skip");
  Check(c.Tick(hold) == State::Released, "for good");
}

void SkipDuringProbeWaitsForTheDecision() {
  // A press while measuring (the logo's own skip) is not a skip of a hold that hasn't begun.
  Decider hold;
  Compile c{.rate = 17.0, .queued = 2154.0};
  c.Tick(hold, true);
  Check(hold.state() == State::Probing, "a press during the probe changes nothing");
}

void NothingQueued() {
  Decider hold;
  Compile c{.rate = 0.0, .queued = 0.0};
  Check(c.Tick(hold) == State::Released, "an empty queue never holds");
  Check(hold.released() == Release::Done, "it is done");
}

void SettingOffAndPausedBuilds() {
  Decider off;
  Compile c{.rate = 17.0, .queued = 2154.0};
  Check(c.Tick(off, false, false) == State::Released && off.released() == Release::Disabled, "setting off");
  Decider paused;
  Compile d{.rate = 0.0, .queued = 2154.0};
  Check(d.Tick(paused, false, true, true) == State::Released && paused.released() == Release::Paused,
        "background builds held (D3D11 front end): nothing would progress");
}

void NoBuildsAtAllHoldsThenStalls() {
  // Nothing built in the probe: the estimate is unbounded, so it holds, then gives up.
  Decider hold;
  Compile c{.rate = 0.0, .queued = 500.0};
  for (int i = 0; i < 61; ++i) {
    c.Tick(hold);
  }
  Check(hold.state() == State::Holding, "a compile that hasn't started holds");
  State s = hold.state();
  int ticks = 0;
  while (s == State::Holding && ticks < 60 * 60) {
    s = c.Tick(hold);
    ++ticks;
  }
  Check(hold.released() == Release::Stalled, "a compile with no progress for 30 s lets go");
  Check(ticks >= 60 * 28 && ticks <= 60 * 31, "after about 30 s");
}

void SlowButMovingKeepsHolding() {
  // One pipeline every 10 s (a 2 s compile on an old D3D11 card is common) never counts as stuck.
  Decider hold;
  double t = 0.0;
  uint32_t created = 0;
  uint32_t queued = 40;
  for (int i = 0; i < 60 * 120; ++i) {
    t += 1.0 / 60.0;
    if (i % 600 == 599) {
      ++created;
      --queued;
    }
    hold.Update(t, created, queued, false, true, false);
  }
  Check(hold.state() == State::Holding, "slow progress keeps the hold");
}

void ReleaseNames() {
  const Release all[] = {Release::Done,     Release::Fast,   Release::Cached, Release::Skipped,
                         Release::Disabled, Release::Paused, Release::Stalled};
  for (Release r : all) {
    Check(PortShaderHold::ReleaseName(r)[0] != '\0', "every release has a log name");
  }
}

} // namespace

int main() {
  WarmStartGoesStraightIn();
  CachedBinariesLoadInTheBackground();
  CachedButSlowStillHolds();
  FewHitsIsACompile();
  WarmThresholds();
  ColdStartHoldsUntilDone();
  ATheSkip();
  SkipDuringProbeWaitsForTheDecision();
  NothingQueued();
  SettingOffAndPausedBuilds();
  NoBuildsAtAllHoldsThenStalls();
  SlowButMovingKeepsHolding();
  ReleaseNames();
  std::puts("port_shader_hold: all checks passed");
  return 0;
}
