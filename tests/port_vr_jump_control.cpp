// SPDX-License-Identifier: GPL-3.0-or-later
// PrimedGun: what jumps on foot on the VR controllers (platform/include/vr/vr_jump_control.h).
// The same code in both PrimedGun forks, under each fork's own license line.

#include "vr/vr_jump_control.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace PortVr::JumpControl;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr jump control regression failed: %s\n", what);
    std::abort();
  }
}

} // namespace

int main() {
  Check(Jumps(Mode::Stick, true, false) && !Jumps(Mode::Stick, false, true), "the stick alone");
  Check(Jumps(Mode::Button, false, true) && !Jumps(Mode::Button, true, false), "the button alone");
  Check(Jumps(Mode::Both, true, false) && Jumps(Mode::Both, false, true) && Jumps(Mode::Both, true, true),
        "either of the two");
  for (const Mode mode : {Mode::Stick, Mode::Button, Mode::Both}) {
    Check(!Jumps(mode, false, false), "nothing held is no jump");
    Check(Next(Next(Next(mode))) == mode && Next(mode) != mode, "the menu goes round all three");
    Mode read = Next(mode);
    Check(Parse(SettingName(mode), read) && read == mode, "the settings file reads back what it wrote");
  }

  // The switch it was: 0 and 1, and PrimedGun.ini's words.
  Mode mode = Mode::Both;
  Check(Parse("0", mode) && mode == Mode::Stick, "off was the stick");
  Check(Parse("1", mode) && mode == Mode::Button, "on was the button");
  Check(Parse("False", mode) && mode == Mode::Stick && Parse(" True ", mode) && mode == Mode::Button, "words");
  Check(Parse("BOTH", mode) && mode == Mode::Both, "both");
  Check(!Parse("sideways", mode) && !Parse("", mode) && mode == Mode::Both, "anything else changes nothing");

  Check(std::string(MenuText(Mode::Stick, true, true)) == "RIGHT STICK UP" &&
            std::string(MenuText(Mode::Stick, false, true)) == "LEFT STICK UP",
        "the stick that looks");
  Check(std::string(MenuText(Mode::Button, true, true)) == "A BUTTON" &&
            std::string(MenuText(Mode::Button, true, false)) == "X BUTTON",
        "the cannon hand's button");
  ButtonGate gate;
  Check(!gate.Update(false, true) && !gate.Update(true, true), "the button that closed a message box is no jump");
  Check(gate.Update(true, false) && gate.Update(true, true), "let go and pressed again, it is");
  gate.Update(false, false);
  Check(!gate.Update(true, true), "each time play goes on");

  std::puts("vr jump control tests passed");
  return 0;
}
