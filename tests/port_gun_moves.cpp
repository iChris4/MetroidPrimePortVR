// PortGunMoves: the parts of another game's gun follow its clips.

#include "port_gun_moves.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAILED: %s\n", what);
    std::exit(1);
  }
}

int main() {
  // Two points: one of the part that rests, one of a part that each clip takes 1 up a frame, three frames long.
  std::vector<uint8_t> data;
  const auto put = [&data](uint32_t v) {
    for (int k = 0; k < 4; ++k) {
      data.push_back(uint8_t(v >> (8 * k)));
    }
  };
  for (const uint32_t v : {PortGunMoves::kMagic, 2u, 2u, 2u}) {
    put(v);
  }
  data.insert(data.end(), {0, 1, 0, 1});
  for (int clip = 0; clip < PortGunMoves::kClips; ++clip) {
    put(3);
    for (int frame = 0; frame < 3; ++frame) {
      for (int part = 0; part < 2; ++part) {
        const float rows[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, part == 1 ? float(frame) : 0.f};
        for (const float v : rows) {
          uint32_t bits;
          std::memcpy(&bits, &v, 4);
          put(bits);
        }
      }
    }
  }
  PortGunMoves moves;
  const auto height = [&moves] {
    std::vector<float> points = {0, 0, 5, 0, 0, 5}, normals = {0, 0, 1, 0, 0, 1};
    moves.Move(points, normals);
    Check(points[2] == 5.f, "the part at rest moved");
    Check(normals[5] == 1.f, "a normal took the way too");
    return points[5] - 5.f;
  };
  Check(moves.Parse(data) && moves.Loaded(), "not read");
  Check(height() == 0.f, "not at rest at first");
  moves.Play(1, false); // a shot
  moves.Update(1.f);
  Check(std::fabs(height() - 2.f) < 1e-4f, "does not end where the clip does");
  moves.Play(8, false); // a missile reloaded
  moves.Update(1.f);
  Check(std::fabs(height() - 2.f) < 1e-4f, "reloading moved it");
  moves.Play(5, false); // closing: it never opened for a missile
  moves.Update(0.f);
  Check(std::fabs(height() - 2.f) < 1e-4f, "closed without being open");
  moves.Play(7, false); // a missile, and another while it is open
  moves.Update(1.f);
  moves.Play(7, false);
  moves.Update(0.f);
  Check(std::fabs(height() - 2.f) < 1e-4f, "closed between two missiles");
  moves.PlayCombo();
  moves.Update(1.f);
  Check(std::fabs(height() - 2.f) < 1e-4f, "not open for a combo");
  moves.Update(1.1f); // closes by itself
  moves.Update(1.f);
  moves.Play(0, true);
  moves.Update(0.04f);
  Check(std::fabs(height() - 1.f) < 1e-3f, "no way between the poses");
  moves.Update(1.f);
  Check(height() == 0.f, "does not go back to rest");
  data.resize(data.size() - 4);
  Check(!moves.Parse(data) && !moves.Loaded(), "a short file was taken");
  Check(!moves.Parse({}), "no file was taken");
  std::puts("port_gun_moves_tests: ok");
  return 0;
}
