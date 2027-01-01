// RetroAchievements' client against a stand-in server, disc and memory.
#include "port_disc_verify.h"
#include "port_retroach.h"
#include "port_test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

extern const char kMpPrimedGunVersion[] = "test";

using namespace PortRetroAch;

// A stand-in disc: a header, an apploader and a DOL of two sections.
namespace PortDiscVerify {
namespace {
const std::vector< uint8_t >& Disc() {
  static const std::vector< uint8_t > disc = [] {
    std::vector< uint8_t > d(0x6000);
    for (size_t i = 0; i < d.size(); ++i) {
      d[i] = static_cast< uint8_t >(i * 7);
    }
    const auto put = [&d](size_t at, uint32_t value) {
      for (int i = 0; i < 4; ++i) {
        d[at + i] = static_cast< uint8_t >(value >> (24 - 8 * i));
      }
    };
    put(0x1c, 0xC2339F3D);
    put(0x420, 0x3000); // the DOL
    put(0x2454, 0x100); // the apploader's sizes
    put(0x2458, 0x40);
    for (int i = 0; i < 18; ++i) {
      put(0x3000 + i * 4, i == 0 ? 0x100 : i == 7 ? 0x1000 : 0);
      put(0x3090 + i * 4, i == 0 ? 0xF00 : i == 7 ? 0x800 : 0);
    }
    return d;
  }();
  return disc;
}
int sHandle;
} // namespace
std::string ImagePath() { return "disc.rvz"; }
void* OpenDisc(const std::string&) { return &sHandle; }
size_t ReadDisc(void*, int64_t offset, void* out, size_t size) {
  const std::vector< uint8_t >& disc = Disc();
  const size_t at = std::min(static_cast< size_t >(offset), disc.size());
  const size_t got = std::min(size, disc.size() - at);
  std::copy_n(disc.begin() + static_cast< ptrdiff_t >(at), got, static_cast< uint8_t* >(out));
  return got;
}
void CloseDisc(void*) {}
} // namespace PortDiscVerify

namespace {

// Two achievements: one when the byte at 0x10 becomes 1, one when the byte at 0x11 does while the one
// at 0x12 is 1: a challenge meanwhile.
struct Server {
  std::vector< Request > seen;
  bool down = false;
  std::string hash;
  std::string unlocked;
  std::string owned;

  static bool Has(const std::string& body, const std::string& arg) {
    return ("&" + body + "&").find("&" + arg + "&") != std::string::npos;
  }

  Reply Answer(const Request& request) {
    seen.push_back(request);
    if (down) {
      return {};
    }
    const std::string& body = request.body;
    if (Has(body, "r=login2")) {
      if (Has(body, "p=right") || Has(body, "t=TOKEN")) {
        return {200, R"({"Success":true,"User":"Samus","Token":"TOKEN","Score":5,"SoftcoreScore":7,"Messages":0})"};
      }
      return {401, R"({"Success":false,"Error":"Invalid user/password combination. Please try again.","Status":401,"Code":"invalid_credentials"})"};
    }
    if (Has(body, "r=achievementsets")) {
      if (!Has(body, "m=" + hash)) {
        return {404, R"({"Success":false,"Error":"Unknown game.","Code":"not_found","Status":404})"};
      }
      return {200, R"({"Success":true,"GameId":3154,"Title":"Metroid Prime","ConsoleId":16,"ImageIconUrl":"https://x/i.png","RichPresenceGameId":3154,"RichPresencePatch":"","Sets":[{"AchievementSetId":1,"GameId":3154,"Title":null,"Type":"core","ImageIconUrl":"https://x/i.png","Achievements":[)"
      R"({"ID":1,"MemAddr":"0xH000010=1_d0xH000010=0","Title":"First","Description":"D","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"https://media.retroachievements.org/Badge/1.png","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0},)"
      R"({"ID":2,"MemAddr":"0xH000012=1_T:0xH000011=1_T:d0xH000011=0","Title":"Second","Description":"D","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"2","BadgeURL":"https://media.retroachievements.org/Badge/2.png","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0})"
                   R"(],"Leaderboards":[]}]})"};
    }
    if (Has(body, "r=unlocks")) {
      return {200, Has(body, "h=0") ? R"({"Success":true,"UserUnlocks":[)" + owned + R"(],"GameID":3154,"HardcoreMode":false})"
                                    : R"({"Success":true,"UserUnlocks":[],"GameID":3154,"HardcoreMode":true})"};
    }
    if (Has(body, "r=startsession")) {
      return {200, R"({"Success":true,"HardcoreUnlocks":[],"Unlocks":[)" + unlocked + R"(],"ServerNow":1700000001})"};
    }
    if (Has(body, "r=awardachievement")) {
      return {200, R"({"Success":true,"Score":5,"SoftcoreScore":12,"AchievementID":1,"AchievementsRemaining":1})"};
    }
    return {200, R"({"Success":true})"};
  }

  int Awards() const {
    int n = 0;
    for (const Request& r : seen) {
      n += Has(r.body, "r=awardachievement") ? 1 : 0;
    }
    return n;
  }
};

} // namespace

int main() {
  // The game is told by the disc: a stand-in one. rc_hash takes the DOL's section offsets from the
  // start of the disc.
  Server server;
  server.hash = DiscHash();
  REQUIRE(server.hash == "8802a8148b8c5d1f28930e6e604998e6");

  uint8_t memory[0x20] = {};
  const std::filesystem::path folder = std::filesystem::temp_directory_path() / "port_retroach_tests";
  std::filesystem::remove_all(folder);
  std::filesystem::create_directories(folder);
  const auto file = folder / "retroachievements.txt";
  Host host;
  host.read = [&memory](uint32_t address, uint8_t* out, uint32_t size) -> uint32_t {
    if (address + size > sizeof(memory)) {
      return 0;
    }
    std::memcpy(out, memory + address, size);
    return size;
  };
  host.post = [&server](const Request& request) { return server.Answer(request); };
  host.get = [](const std::string&, std::string& body) {
    body = "\x89PNG...";
    return true;
  };
  host.hash = DiscHash;
  host.folder = folder.string() + "/";
  host.threaded = false;
  const auto frames = [](Client& client, int n, bool evaluate = true) {
    for (int i = 0; i < n; ++i) {
      client.Frame(evaluate);
    }
  };

  Event event;
  {
    Client client(host);
    frames(client, 5);
    REQUIRE(client.GetStatus().status == kStatus_LoggedOut && server.seen.empty()); // nothing sent before a login
    client.Login("Samus", "wrong");
    frames(client, 5);
    REQUIRE(client.GetStatus().status == kStatus_LoggedOut && !client.GetStatus().message.empty());
    REQUIRE(!std::filesystem::exists(file));
    client.Login("Samus", "right");
    frames(client, 5);
    REQUIRE(client.GetStatus().status == kStatus_Online && client.GetStatus().game && client.GetStatus().user == "Samus");
    REQUIRE(std::filesystem::exists(file) && client.List().size() == 2 && client.GetStatus().allPoints == 10);
    REQUIRE(!client.BadgeFile("1").empty());

    memory[0x10] = 1;
    frames(client, 3);
    REQUIRE(client.TakeEvent(event) && event.title == "First" && event.points == 5 && !client.TakeEvent(event));
    REQUIRE(server.Awards() == 1 && Server::Has(server.seen.back().body, "h=0")); // Casual
    REQUIRE(client.GetStatus().unlocked == 1);

    // Not evaluated: a change meanwhile isn't one when it's on again.
    frames(client, 3, false);
    memory[0x11] = 1;
    frames(client, 3, false);
    frames(client, 5);
    REQUIRE(!client.TakeEvent(event) && server.Awards() == 1);
    memory[0x11] = 0;
    frames(client, 3);
  }
  {
    // The kept login; what the account has isn't earned again, unless in encore mode.
    server.unlocked = R"({"ID":1,"When":1700000000})";
    server.owned = "1";
    memory[0x10] = 0;
    Client client(host);
    frames(client, 5);
    REQUIRE(client.GetStatus().game && client.GetStatus().unlocked == 1);
    memory[0x10] = 1;
    frames(client, 3);
    REQUIRE(!client.TakeEvent(event));
    memory[0x10] = 0;
    client.SetModes(true, false);
    frames(client, 5);
    REQUIRE(client.GetStatus().game);
    memory[0x10] = 1;
    frames(client, 3);
    REQUIRE(client.TakeEvent(event) && event.title == "First");

    // Spectator mode sends nothing, and still knows what the account has.
    memory[0x10] = 0;
    client.SetModes(false, true);
    frames(client, 5);
    REQUIRE(client.GetStatus().game && client.GetStatus().unlocked == 1);
    memory[0x10] = 1;
    frames(client, 3);
    REQUIRE(!client.TakeEvent(event));
    const int awards = server.Awards();
    memory[0x12] = 1;
    frames(client, 3);
    REQUIRE(client.TakeEvent(event) && event.kind == kEvent_Challenge && event.id == 2 && client.Challenges().size() == 1);
    memory[0x12] = 0;
    frames(client, 3);
    REQUIRE(client.TakeEvent(event) && event.kind == kEvent_ChallengeOver && client.Challenges().empty());
    memory[0x12] = 1; // told once a minute
    frames(client, 3);
    REQUIRE(!client.TakeEvent(event) && client.Challenges().size() == 1);
    memory[0x11] = 1;
    frames(client, 3);
    REQUIRE(client.TakeEvent(event) && event.kind == kEvent_Unlocked && !client.TakeEvent(event));
    REQUIRE(client.Challenges().empty() && event.title == "Second" && event.spectator && server.Awards() == awards);

    client.Logout();
    frames(client, 3);
    REQUIRE(client.GetStatus().status == kStatus_LoggedOut && client.List().empty() && !std::filesystem::exists(file));
  }
  {
    // A disc it doesn't know.
    server.hash = "0123456789abcdef0123456789abcdef";
    Client client(host);
    client.Login("Samus", "right");
    frames(client, 5);
    REQUIRE(client.GetStatus().status == kStatus_Online && !client.GetStatus().game);
    REQUIRE(!client.GetStatus().message.empty());
  }
  {
    // The server away: the login stays for later.
    server.down = true;
    Client client(host);
    frames(client, 5);
    REQUIRE(client.GetStatus().status == kStatus_Offline && std::filesystem::exists(file));
  }
  std::filesystem::remove_all(folder);

  // The list's groups.
  const auto group = [](const char* description, bool missable, bool story) {
    Row row;
    row.description = description;
    row.missable = missable;
    row.story = story;
    return GroupOf(row);
  };
  REQUIRE(group("Defeat the boss on Hard Mode.", false, false) == kGroup_Hard);
  REQUIRE(group("Defeat the boss.", false, true) == kGroup_Bosses);
  REQUIRE(group("Defeat the boss unhurt.", true, false) == kGroup_Challenges);
  REQUIRE(group("Obtain a beam.", false, true) == kGroup_Upgrades);
  REQUIRE(group("Download a map.", true, false) == kGroup_Exploration);
  REQUIRE(group("Something new.", false, false) == kGroup_Other);

  // Never hardcore, never a secret in a URL, always the real server over https.
  for (const Request& r : server.seen) {
    REQUIRE(r.body.find("h=1") == std::string::npos || Server::Has(r.body, "r=unlocks")); // that only reads
    REQUIRE(r.url.compare(0, 31, "https://retroachievements.org/d") == 0);
    REQUIRE(r.url.find("TOKEN") == std::string::npos && r.url.find("right") == std::string::npos);
  }

  // The form their rules ask for: Name/version (system) and extensions.
  REQUIRE(UserAgent().compare(0, 15, "PrimedGun/test ") == 0 && UserAgent().find(") rcheevos/") != std::string::npos);

  std::string site;
  std::string path;
  REQUIRE(SplitUrl("https://media.retroachievements.org/Badge/1.png", site, path));
  REQUIRE(site == "media.retroachievements.org" && path == "/Badge/1.png");
  REQUIRE(SplitUrl("https://retroachievements.org/dorequest.php", site, path));
  REQUIRE(!SplitUrl("http://retroachievements.org/x", site, path));
  REQUIRE(!SplitUrl("https://evilretroachievements.org/x", site, path));
  REQUIRE(!SplitUrl("https://retroachievements.org.example/x", site, path));
  REQUIRE(!SplitUrl("https://retroachievements.org", site, path));

  std::string user;
  std::string token;
  REQUIRE(ParseLogin(FormatLogin("Samus", "TOKEN"), user, token) && user == "Samus" && token == "TOKEN");
  REQUIRE(ParseLogin("user A\r\ntoken B\r\n", user, token) && user == "A" && token == "B");
  REQUIRE(!ParseLogin("user A\n", user, token));
  REQUIRE(!ParseLogin("", user, token));
  return 0;
}
