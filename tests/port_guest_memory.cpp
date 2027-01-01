// The console memory made for RetroAchievements' conditions.
#include "port_guest_memory.h"
#include "port_test.h"

using namespace PortGuestMemory;

namespace {
uint32_t U32(Ram& ram, uint32_t address) {
  uint8_t b[4] = {};
  REQUIRE(ram.Read(address & 0x7fffffff, b, 4) == 4);
  return static_cast< uint32_t >(b[0]) << 24 | b[1] << 16 | b[2] << 8 | b[3];
}
} // namespace

int main() {
  REQUIRE(FindLayout({'G', 'M', '8', 'E', '0', '1', 0, 1}) == nullptr);
  REQUIRE(FindLayout({'G', 'M', '8', 'P', '0', '1', 0, 0}) == nullptr);
  const Layout& layout = *FindLayout({'G', 'M', '8', 'E', '0', '1', 0, 2});
  Ram ram;
  REQUIRE(!ram.Supported());
  ram.SetDisc({'G', 'M', '8', 'E', '0', '1', 0, 2});
  REQUIRE(ram.Supported() && U32(ram, 0) == 0x474d3845);
  uint8_t byte = 0;
  REQUIRE(ram.Read(7, &byte, 1) == 1 && byte == 2);
  REQUIRE(ram.Read(Ram::kSize, &byte, 1) == 0 && ram.Read(0x80000268u, &byte, 1) == 0);

  // Nothing yet: null pointers.
  Snapshot now;
  ram.Write(now);
  const uint32_t mgr = layout.stateManager;
  REQUIRE(U32(ram, layout.gameState) == 0 && U32(ram, mgr + 0x850) == 0 && U32(ram, mgr + 0x8b8) == 0);

  int objects[4] = {};
  now.hasGame = now.running = true;
  now.gameWorld = 0x83f6ff6f;
  now.hardMode = true;
  now.worlds.resize(3);
  now.worlds[2].map.visited.assign(40, false);
  now.worlds[2].map.visited[33] = true;
  now.state.alive = true;
  now.state.health = 1.f;
  now.state.items.resize(41);
  now.state.items[16] = {1, 1};
  now.state.scans = {{7, 0.f}, {8, 1.f}};
  now.player = &objects[0];
  now.world = &objects[1];
  now.worldId = 0x83f6ff6f;
  now.area = 9;
  now.mailbox = {427};
  now.layers = {{4, 0x100000002ull}};
  now.boss = 0x0805;
  Entity boss;
  boss.index = 5;
  boss.active = true;
  boss.fields = {{0x34c, 11}, {0x676, 0xabcd, 2}};
  now.entities = {boss};
  ram.Write(now);

  const uint32_t game = U32(ram, layout.gameState);
  REQUIRE(U32(ram, game + 0x84) == 0x83f6ff6f && U32(ram, game + 0x228) == 0x80000000);
  const uint32_t map = U32(ram, U32(ram, U32(ram, game + 0x94) + 2 * 0x18 + 0xc));
  REQUIRE(U32(ram, map) == 40 && U32(ram, U32(ram, map + 0x10) + 4) == 2);
  const uint32_t state = U32(ram, U32(ram, mgr + 0x8b8));
  REQUIRE(U32(ram, state) == 0x80000000 && U32(ram, state + 0xac) == 1);
  const uint32_t scans = U32(ram, state + 0x17c);
  REQUIRE(U32(ram, scans + 8) == 8 && U32(ram, scans + 12) == 0x3f800000);
  REQUIRE(U32(ram, mgr + 0x8cc) == 9 && U32(ram, U32(ram, mgr + 0x850) + 8) == 0x83f6ff6f);
  REQUIRE(U32(ram, U32(ram, U32(ram, mgr + 0x8bc)) + 4) == 427);
  const uint32_t areas = U32(ram, U32(ram, U32(ram, mgr + 0x8c8)) + 0xc);
  REQUIRE(U32(ram, areas) == 4 && U32(ram, areas + 8) == 1 && U32(ram, areas + 12) == 2);
  // The boss through the object list, its fields where this disc has them.
  const uint32_t entity = U32(ram, U32(ram, mgr + 0x810) + 5 * 8 + 4);
  REQUIRE(U32(ram, entity + 0x35c) == 11 && U32(ram, entity + 0x30) == 0x80000000);
  uint8_t half[2] = {};
  REQUIRE(ram.Read((entity & 0x7fffffff) + 0x686, half, 2) == 2 && half[0] == 0xab && half[1] == 0xcd);

  // The same objects keep their address, new ones get another; the boss gone leaves the list.
  const uint32_t player = U32(ram, mgr + 0x84c);
  now.entities.clear();
  ram.Write(now);
  REQUIRE(U32(ram, mgr + 0x84c) == player && U32(ram, U32(ram, mgr + 0x810) + 5 * 8 + 4) == 0);
  now.player = &objects[2];
  ram.Write(now);
  REQUIRE(U32(ram, mgr + 0x84c) != player && U32(ram, mgr + 0x84c) != 0);

  // A field nothing is known of is told.
  REQUIRE(ram.Unknown() == 0);
  U32(ram, game + 0x40);
  REQUIRE(ram.Unknown() == ((game + 0x40) & 0x7fffffff));

  // Out of the game again.
  now.running = false;
  ram.Write(now);
  REQUIRE(U32(ram, mgr + 0x84c) == 0 && U32(ram, mgr + 0x8b8) != 0 && U32(ram, mgr + 0x8cc) == 0);
  return 0;
}
