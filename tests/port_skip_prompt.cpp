// The cinematic skip prompt's rules (platform/include/port_skip_prompt_math.h).
#include "port_skip_prompt_math.h"

#include <cmath>
#include <cstdio>

using namespace PortSkipPromptMath;

static int sFailures = 0;
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                 \
      ++sFailures;                                                                                 \
    }                                                                                              \
  } while (0)
static bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

static void TestQuestion() {
  constexpr uint64_t kSecond = 1000000000ull;
  Question q;
  CHECK(!q.Shown(0) && q.Alpha(0) == 0.f);
  // The first press asks, the second skips and takes the question down.
  CHECK(!q.Press(10 * kSecond));
  CHECK(q.Shown(10 * kSecond) && q.Shown(12 * kSecond));
  CHECK(q.Press(12 * kSecond));
  CHECK(!q.Shown(12 * kSecond));
  // Three seconds later it is gone: a press asks again.
  CHECK(!q.Press(20 * kSecond));
  CHECK(!q.Shown(23 * kSecond));
  CHECK(!q.Press(23 * kSecond));
  CHECK(q.Shown(24 * kSecond));
  // The cutscene ended: the next one's first press asks.
  q.Dismiss();
  CHECK(!q.Shown(24 * kSecond) && !q.Press(24 * kSecond));
  // Works from the clock's zero.
  Question first;
  CHECK(!first.Press(0) && first.Shown(1) && first.Press(1));
  // It fades in and out.
  Question f;
  f.Press(kSecond);
  CHECK(f.Alpha(kSecond) == 0.f);
  CHECK(Near(f.Alpha(kSecond + Question::kFadeInNs), 1.f));
  CHECK(Near(f.Alpha(kSecond + Question::kShownNs - Question::kFadeOutNs / 2), 0.5f));
  CHECK(f.Alpha(kSecond + Question::kShownNs) == 0.f);
}

static void TestBracket() {
  // A bracket 16 wide and 5 high: corners 1.5 wide, bands 1 high, a notch 1 either side.
  std::vector< Point > points;
  for (const float side : {-1.f, 1.f}) {
    for (const float x : {8.f, 7.5f, 7.f, 6.5f}) {
      points.push_back({side * x, -4.f});
      points.push_back({side * x, -9.f});
    }
    points.push_back({side * 0.8f, -9.f});
    for (const float z : {-4.5f, -5.f, -8.f, -8.5f, -6.5f}) {
      points.push_back({side * 8.f, z});
    }
  }
  const Zones zn = ZonesOf(points, 1.f);
  CHECK(zn.valid);
  CHECK(Near(zn.outer, 8.f) && Near(zn.cornerFrom, 6.5f));
  CHECK(Near(zn.top, -4.f) && Near(zn.topFrom, -5.f));
  CHECK(Near(zn.bottom, -9.f) && Near(zn.bottomTo, -8.f));

  const float half = HalfWidth(zn, 5.f), height = Height(zn, 3.f);
  CHECK(Near(half, 5.f) && Near(height, 3.f));
  const auto at = [&](float x, float z) { return Reshape({x, z}, zn, half, height); };
  // Corners and bands keep their shape, both sides alike; the bottom stays.
  CHECK(Near(at(8.f, -4.f).x, 5.f) && Near(at(8.f, -4.f).z, -6.f));
  CHECK(Near(at(-6.5f, -5.f).x, -3.5f) && Near(at(-6.5f, -5.f).z, -7.f));
  CHECK(Near(at(8.f, -9.f).z, -9.f) && Near(at(8.f, -8.f).z, -8.f));
  // The notch stays; between, it squeezes evenly.
  CHECK(Near(at(0.8f, -9.f).x, 0.8f) && Near(at(-1.f, -9.f).x, -1.f));
  CHECK(Near(at(3.75f, -9.f).x, 2.25f));
  CHECK(Near(at(8.f, -6.5f).z, -7.5f));

  // Never smaller than its corners and bands.
  CHECK(Near(HalfWidth(zn, 0.f), 1.5f + 1.f + kMargin));
  CHECK(Near(Height(zn, 0.f), 2.f + kMargin));
  // A flat strip has nothing to stretch.
  CHECK(!ZonesOf({{-1.f, 0.f}, {1.f, 0.f}}, 0.5f).valid);
  CHECK(!ZonesOf({}, 0.5f).valid);
}

int main() {
  TestQuestion();
  TestBracket();
  if (sFailures == 0) {
    std::printf("port_skip_prompt: ok\n");
  }
  return sFailures == 0 ? 0 : 1;
}
