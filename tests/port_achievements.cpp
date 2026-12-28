#include "port_achievements.h"
#include "port_test.h"

#include <set>
#include <string>

using namespace PortAchievements;
using Rows = std::vector< size_t >;

int main() {
  const auto none = [](int) { return false; };
  const auto thermal = [](int item) { return item == kItemThermalVisor; };

  std::set< std::string > ids;
  for (const Achievement& a : kList) {
    REQUIRE(ids.insert(a.id).second);
    REQUIRE(std::string(a.id).find_first_of(" #\r\n") == std::string::npos);
  }

  Tracker t;
  REQUIRE(t.Pickup(4, none).empty()); // missiles: nothing
  REQUIRE((t.Pickup(kItemMorphBall, none) == Rows{0}));
  REQUIRE(t.Earned(0) && !t.Earned(1) && !t.Earned(99));
  REQUIRE(t.Pickup(kItemMorphBall, none).empty()); // once only

  // The Charge Beam without the Thermal Visor earns one, with it both.
  REQUIRE((t.Pickup(kItemChargeBeam, none) == Rows{1}));
  REQUIRE((t.Pickup(kItemChargeBeam, thermal) == Rows{4}));
  Tracker late;
  REQUIRE((late.Pickup(kItemChargeBeam, thermal) == Rows{1, 4}));

  // Saved and read back; Windows line ends, comments and ids of a newer version survive.
  Tracker back;
  back.Load(t.Save());
  for (size_t i = 0; i < kList.size(); ++i) {
    REQUIRE(back.Earned(i) == t.Earned(i));
  }
  back.Load("# note\r\nvaria_suit\r\nfrom_the_future\r\n\r\n");
  REQUIRE(back.Earned(3) && !back.Earned(0));
  REQUIRE(back.Save().find("from_the_future\n") != std::string::npos);
  REQUIRE(back.Pickup(kItemVariaSuit, none).empty());
  back.Load("");
  REQUIRE(!back.Earned(3));
  return 0;
}
