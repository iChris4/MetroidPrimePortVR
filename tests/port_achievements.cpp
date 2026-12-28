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

using Events = std::vector< EEvent >;

Watcher::Frame In(EWorld world, float escape = 0.f) {
  Watcher::Frame f;
  f.world = kWorldIds[world];
  f.escape = escape;
  return f;
}

void TestWorlds() {
  Watcher w;
  // The first frame after a load is where counting starts.
  w.OnFrame(In(kWorld_Frigate, 300.f));
  REQUIRE(w.Take().empty());

  w.Rebase();
  int queen = 0;
  w.OnFrame(In(kWorld_Frigate));
  w.Seen(kBoss_Queen, &queen);
  w.OnFrame(In(kWorld_Frigate, 420.f));
  REQUIRE((w.Take() == Events{kEvent_Queen, kEvent_QueenQuick}));
  w.OnFrame(In(kWorld_Frigate, 240.5f));
  w.OnFrame(In(kWorld_Tallon));
  REQUIRE((w.Take() == Events{kEvent_Escape, kEvent_EscapeFast}));

  // She attacked, and the escape was slow.
  w.Rebase();
  w.OnFrame(In(kWorld_Frigate));
  w.Seen(kBoss_Queen, &queen);
  w.Fail(kBoss_Queen);
  w.OnFrame(In(kWorld_Frigate, 420.f));
  w.OnFrame(In(kWorld_Frigate, 239.f));
  w.OnFrame(In(kWorld_Tallon));
  REQUIRE((w.Take() == Events{kEvent_Queen, kEvent_Escape}));

  // Loading a Tallon save after a frigate one is no escape.
  w.OnFrame(In(kWorld_Frigate, 300.f));
  w.Rebase();
  w.OnFrame(In(kWorld_Tallon));
  REQUIRE(w.Take().empty());

  w.OnFrame(In(kWorld_Crater));
  REQUIRE((w.Take() == Events{kEvent_Ridley}));
  Watcher::Frame ending;
  ending.world = 0x12345678;
  ending.playTime = 3.5 * 3600.0;
  w.OnFrame(ending);
  REQUIRE((w.Take() == Events{kEvent_Prime, kEvent_FastFinish}));
  w.OnFrame(In(kWorld_Crater));
  w.Take();
  ending.playTime += 1.0;
  w.OnFrame(ending);
  REQUIRE((w.Take() == Events{kEvent_Prime}));
  w.OnFrame(In(kWorld_Crater));
  w.Take();
  w.OnFrame(In(kWorld_Tallon));
  REQUIRE(w.Take().empty()); // walked out
}

void TestTotals() {
  Watcher w;
  Watcher::Totals t;
  t.scansTotal = 200;
  t.scans = 49;
  t.researchTotal = 10;
  t.research = 9;
  t.worlds[kWorld_Chozo] = {false, 63, 64};
  w.OnTotals(t);
  REQUIRE(w.Take().empty());
  t.scans = 50;
  t.research = 10;
  t.worlds[kWorld_Chozo] = {true, 64, 64};
  w.OnTotals(t);
  REQUIRE((w.Take() == Events{kEvent_MapChozo, kEvent_RoomsChozo, kEvent_Scans25, kEvent_Research}));
  w.OnTotals(t);
  REQUIRE(w.Take().empty());
  t.scans = 200;
  w.OnTotals(t);
  REQUIRE((w.Take() == Events{kEvent_Scans50, kEvent_Scans100}));
  // A finished save, loaded.
  w.Rebase();
  w.OnTotals(t);
  REQUIRE(w.Take().empty());
}

void TestPickupsAndBosses() {
  Watcher w;
  w.OnPickup(kItem_Missiles, 0x1234, true);
  REQUIRE(w.Take().empty());
  w.OnPickup(kItem_Missiles, kRoomHiveTotem, false); // an expansion found earlier doesn't matter
  REQUIRE((w.Take() == Events{kEvent_HiveTotem}));

  Watcher::Frame cave = In(kWorld_Phendrana);
  cave.room = kRoomQuarantineCave;
  w.OnFrame(cave);
  w.OnPickup(kItem_SpiderBall, kRoomQuarantineCave, true);
  REQUIRE((w.Take() == Events{kEvent_ThardusCold}));
  w.Rebase();
  cave.thermalVisor = true;
  w.OnFrame(cave);
  cave.thermalVisor = false;
  w.OnFrame(cave);
  w.OnPickup(kItem_SpiderBall, kRoomQuarantineCave, true);
  REQUIRE(w.Take().empty());

  int a = 0;
  int b = 0;
  w.Rebase();
  w.Seen(kBoss_Flaahgra, &a);
  w.Fail(kBoss_Flaahgra);
  w.Dead(kBoss_Flaahgra);
  REQUIRE(w.Take().empty());
  w.Seen(kBoss_Flaahgra, &b); // a new fight
  w.Dead(kBoss_Flaahgra);
  w.Dead(kBoss_Flaahgra);
  REQUIRE((w.Take() == Events{kEvent_FlaahgraMirrors}));

  // Hits before he lands don't count, one after does.
  w.Seen(kBoss_Ridley, &a);
  w.SamusHurt();
  w.RidleyOnFoot();
  w.Dead(kBoss_Ridley);
  REQUIRE((w.Take() == Events{kEvent_RidleyClean}));
  w.Seen(kBoss_Ridley, &b);
  w.RidleyOnFoot();
  w.SamusHurt();
  w.Dead(kBoss_Ridley);
  REQUIRE(w.Take().empty());

  w.Seen(kBoss_Omega, &a);
  w.OnPickup(kItem_PhazonSuit, 0, true);
  REQUIRE((w.Take() == Events{kEvent_OmegaArmor}));

  w.Seen(kBoss_Essence, &a);
  w.EssenceChange();
  w.EssenceChange();
  w.EssenceChange();
  w.Dead(kBoss_Essence);
  REQUIRE((w.Take() == Events{kEvent_EssenceQuick}));
  w.Seen(kBoss_Essence, &b);
  for (int i = 0; i < 4; ++i) {
    w.EssenceChange();
  }
  w.Dead(kBoss_Essence);
  REQUIRE(w.Take().empty());
  // Never seen (a save loaded past the fight): nothing.
  w.Rebase();
  w.Dead(kBoss_Essence);
  w.OnPickup(kItem_PhazonSuit, 0, true);
  REQUIRE(w.Take().empty());
}

int main() {
  TestWorlds();
  TestTotals();
  TestPickupsAndBosses();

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

  // Events, in Hard mode both.
  Tracker events;
  REQUIRE((Ids(events.Event(kEvent_Queen, false, 100)) == Set{"queen"}));
  REQUIRE((Ids(events.Event(kEvent_Queen, true, 100)) == Set{"hard_queen"}));
  REQUIRE(events.Event(kEvent_Queen, true, 100).empty());
  for (int e = 0; e < kEvent_Count; ++e) {
    REQUIRE(!Tracker().Event(static_cast< EEvent >(e), false, 100).empty());
  }

  // Encore: again, once per game loaded, the first date kept.
  Tracker encore;
  REQUIRE(encore.Event(kEvent_Queen, false, 100).size() == 1);
  encore.SetEncore(true);
  REQUIRE(encore.Event(kEvent_Queen, false, 200).empty());
  encore.Rearm();
  REQUIRE((Ids(encore.Event(kEvent_Queen, false, 300)) == Set{"queen"}));
  REQUIRE(encore.Event(kEvent_Queen, false, 300).empty());
  REQUIRE(encore.When(Row("queen")) == 100);
  encore.SetEncore(false);
  encore.Rearm();
  REQUIRE(encore.Event(kEvent_Queen, false, 400).empty());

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
