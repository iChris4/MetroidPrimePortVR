#include "port_achievements.h"
#include "port_test.h"

#include <set>
#include <string>

using namespace PortAchievements;

namespace {

size_t Row(const std::string& id) {
  for (size_t i = 0; i < kList.size(); ++i) {
    if (id == kList[i].id) {
      return i;
    }
  }
  REQUIRE(false);
  return 0;
}

std::set< std::string > Ids(const std::vector< size_t >& rows) {
  std::set< std::string > ids;
  for (const size_t row : rows) {
    ids.insert(kList[row].id);
  }
  return ids;
}

using Set = std::set< std::string >;

} // namespace

int main() {
  const auto none = [](int) { return false; };
  const auto thermal = [](int item) { return item == kItem_ThermalVisor; };
  const Counts fresh;
  Counts held;
  held.held = true;

  Set ids;
  std::set< uint32_t > setIds;
  for (const Achievement& a : kList) {
    REQUIRE(ids.insert(a.id).second);
    REQUIRE(a.set != 0 && setIds.insert(a.set).second);
    REQUIRE(std::string(a.id).find_first_of(" #\r\n") == std::string::npos);
  }

  Tracker t;
  REQUIRE(t.Pickup(4, fresh, fresh, false, 100, none).empty()); // missiles: nothing
  REQUIRE((Ids(t.Pickup(kItem_MorphBall, fresh, fresh, false, 100, none)) == Set{"morph_ball"}));
  REQUIRE(t.Earned(Row("morph_ball")) && t.When(Row("morph_ball")) == 100);
  REQUIRE(!t.Earned(Row("charge_beam")) && !t.Earned(999) && t.When(999) == 0);
  REQUIRE(t.Pickup(kItem_MorphBall, fresh, fresh, false, 200, none).empty()); // once only
  REQUIRE(t.When(Row("morph_ball")) == 100);

  // More of an item already held isn't finding it: a Power Bomb expansion.
  REQUIRE(t.Pickup(kItem_PowerBombs, held, held, false, 100, none).empty());

  // Order: the Charge Beam without the Thermal Visor earns one, with it both.
  REQUIRE((Ids(t.Pickup(kItem_ChargeBeam, fresh, fresh, false, 100, none)) == Set{"charge_beam"}));
  Tracker late;
  REQUIRE((Ids(late.Pickup(kItem_ChargeBeam, fresh, fresh, false, 100, thermal)) ==
           Set{"charge_beam", "charge_after_thermal"}));
  REQUIRE((Ids(late.Pickup(kItem_SpaceJumpBoots, fresh, fresh, false, 100, none)) ==
           Set{"space_jump", "space_jump_before_boost"}));
  Tracker inOrder;
  REQUIRE((Ids(inOrder.Pickup(kItem_SpaceJumpBoots, fresh, fresh, false, 100,
                              [](int item) { return item == kItem_BoostBall; })) == Set{"space_jump"}));

  // Hard mode earns the normal one too.
  Tracker hard;
  REQUIRE((Ids(hard.Pickup(kItem_VariaSuit, fresh, fresh, true, 100, none)) == Set{"varia_suit", "hard_varia"}));

  // The 12th artifact and the percentages: crossed by this pickup, not already past.
  Counts eleven;
  eleven.artifacts = 11;
  eleven.percent = 49;
  Counts twelve;
  twelve.artifacts = 12;
  twelve.percent = 50;
  Tracker counts;
  REQUIRE((Ids(counts.Pickup(39, eleven, twelve, false, 100, none)) == Set{"artifacts", "items_50"}));
  Tracker past;
  REQUIRE(past.Pickup(39, twelve, twelve, false, 100, none).empty());

  // Saved and read back.
  Tracker back;
  back.Load(t.Save());
  for (size_t i = 0; i < kList.size(); ++i) {
    REQUIRE(back.Earned(i) == t.Earned(i) && back.When(i) == t.When(i));
  }
  // The first version's file had no times. Windows line ends, comments and lines of a newer
  // version survive.
  back.Load("# note\r\nvaria_suit\r\nice_beam 1798480000\r\nfrom_the_future 12\r\n\r\n");
  REQUIRE(back.Earned(Row("varia_suit")) && back.When(Row("varia_suit")) == 0);
  REQUIRE(back.When(Row("ice_beam")) == 1798480000);
  REQUIRE(!back.Earned(Row("morph_ball")));
  REQUIRE(back.Save().find("\nvaria_suit\n") != std::string::npos);
  REQUIRE(back.Save().find("\nfrom_the_future 12\n") != std::string::npos);
  back.Load("");
  REQUIRE(!back.Earned(Row("varia_suit")));
  return 0;
}
