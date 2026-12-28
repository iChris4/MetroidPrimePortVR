// The RetroAchievements conversation against a stand-in server.
#include "port_disc_verify.h"
#include "port_retroach.h"
#include "port_test.h"

#include <algorithm>
#include <cstdint>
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

struct Server {
  std::vector< Request > seen;
  bool down = false;
  std::string discHash;
  uint32_t refuse = 0;
  bool refuseOffset = false;

  static bool Has(const std::string& body, const std::string& arg) {
    return ("&" + body + "&").find("&" + arg + "&") != std::string::npos;
  }

  Reply Answer(const Request& request) {
    seen.push_back(request);
    if (down) {
      return {};
    }
    const std::string& body = request.body;
    if (body.find("r=login") != std::string::npos) {
      if (Has(body, "p=right") || Has(body, "t=TOKEN")) {
        return {200, R"({"Success":true,"User":"Samus","AccountType":"1","Token":"TOKEN","Score":5,"SoftcoreScore":7,"Messages":0})"};
      }
      return {401, R"({"Success":false,"Error":"Invalid user/password combination. Please try again.","Status":401,"Code":"invalid_credentials"})"};
    }
    if (Has(body, "r=achievementsets")) {
      if (!Has(body, "m=" + discHash)) {
        return {404, R"({"Success":false,"Error":"Unknown game.","Code":"not_found","Status":404})"};
      }
      return {200, R"({"Success":true,"GameId":3154,"Title":"Metroid Prime","ConsoleId":16,"ImageIconUrl":"https://x/i.png","RichPresenceGameId":3154,"RichPresencePatch":"","Sets":[{"AchievementSetId":1,"GameId":3154,"Title":null,"Type":"core","ImageIconUrl":"https://x/i.png","Achievements":[)"
      R"({"ID":437019,"MemAddr":"0=1","Title":"First","Description":"One","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0},)"
      R"({"ID":410522,"MemAddr":"0=1","Title":"Second","Description":"Two","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0},)"
      R"({"ID":999,"MemAddr":"0=1","Title":"Draft","Description":"No","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":5,"Type":null,"Rarity":1.0,"RarityHardcore":1.0}],"Leaderboards":[]}]})"};
    }
    if (Has(body, "r=unlocks")) {
      return {200, Has(body, "h=1") ? R"({"Success":true,"UserUnlocks":[437019],"GameID":3154,"HardcoreMode":true})"
                                    : R"({"Success":true,"UserUnlocks":[410522],"GameID":3154,"HardcoreMode":false})"};
    }
    if (Has(body, "r=startsession")) {
      return {200, R"({"Success":true,"HardcoreUnlocks":[],"Unlocks":[{"ID":410522,"When":1700000000}],"ServerNow":1700000001})"};
    }
    if (Has(body, "r=awardachievement")) {
      if ((refuse != 0 && Has(body, "a=" + std::to_string(refuse))) ||
          (refuseOffset && body.find("&o=") != std::string::npos)) {
        return {422, R"({"Success":false,"Error":"No.","AchievementID":1})"};
      }
      return {200, R"({"Success":true,"Score":5,"SoftcoreScore":12,"AchievementID":437019,"AchievementsRemaining":0})"};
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
  Server server;
  Session session([&server](const Request& request) { return server.Answer(request); });

  REQUIRE(session.Login("Samus", "wrong", "") == kOutcome_Refused);
  REQUIRE(session.Message().find("Invalid") != std::string::npos);
  REQUIRE(session.Token().empty());
  server.down = true;
  REQUIRE(session.Login("Samus", "right", "") == kOutcome_Later);
  server.down = false;
  REQUIRE(session.Login("Samus", "right", "") == kOutcome_Ok);
  REQUIRE(session.User() == "Samus" && session.Token() == "TOKEN");
  REQUIRE(session.Login("Samus", "", "TOKEN") == kOutcome_Ok);
  REQUIRE(session.Login("Samus", "", "OLD") == kOutcome_Refused);
  REQUIRE(session.Login("Samus", "", "TOKEN") == kOutcome_Ok);

  // Before the set is known nothing has a place in it, so nothing is sent.
  REQUIRE(session.Sync({{437019, 0}}, 1000) == kOutcome_Ok && server.Awards() == 0);
  // The game is told by the disc: a stand-in one. rc_hash takes the DOL's section offsets from the
  // start of the disc.
  const std::string hash = DiscHash();
  REQUIRE(hash == "8802a8148b8c5d1f28930e6e604998e6");
  server.discHash = hash;
  REQUIRE(session.FetchSet("") == kOutcome_Refused && !session.HasSet());
  REQUIRE(session.FetchSet("0123456789abcdef0123456789abcdef") == kOutcome_Refused && !session.HasSet());
  REQUIRE(session.FetchSet(hash) == kOutcome_Ok && session.HasSet() && session.Game() == 3154);
  REQUIRE(session.SetReply().find("MemAddr") != std::string::npos);
  REQUIRE(session.Set().size() == 2 && session.Set().at(437019).title == "First");
  REQUIRE(session.Set().at(437019).points == 5 && session.Set().at(437019).badge == "u");
  // What the account has, in either mode, before a game is played.
  server.down = true;
  REQUIRE(session.FetchUnlocks() == kOutcome_Later && !session.HasUnlocks());
  server.down = false;
  REQUIRE(session.FetchUnlocks() == kOutcome_Ok && session.HasUnlocks());
  REQUIRE(session.Has(410522) && session.Has(437019) && session.Unlocks().size() == 2);
  REQUIRE(session.Start() == kOutcome_Ok);
  REQUIRE(session.Has(410522) && !session.Has(437019));

  // Only what the set has and the account doesn't.
  const std::vector< Earned > earned = {{437019, 400}, {410522, 400}, {999, 400}, {5, 400}};
  server.down = true;
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Later && !session.Has(437019));
  server.down = false;
  server.seen.clear();
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Ok && session.Has(437019));
  REQUIRE(server.Awards() == 1);
  REQUIRE(Server::Has(server.seen.back().body, "a=437019"));
  REQUIRE(Server::Has(server.seen.back().body, "h=0")); // Casual
  REQUIRE(Server::Has(server.seen.back().body, "o=600"));
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Ok && server.Awards() == 1); // once

  // Refused with the time since: once more without. Refused again: not until the next session.
  REQUIRE(session.Start() == kOutcome_Ok);
  server.refuseOffset = true;
  server.seen.clear();
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Ok && session.Has(437019) && server.Awards() == 2);
  REQUIRE(session.Start() == kOutcome_Ok);
  server.refuse = 437019;
  server.seen.clear();
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Ok && !session.Has(437019));
  const int tries = server.Awards();
  REQUIRE(session.Sync(earned, 1000) == kOutcome_Ok && server.Awards() == tries);
  REQUIRE(session.Ping("Playing") == kOutcome_Ok);

  // Never a hardcore unlock, never a secret in a URL, always the real server over https.
  for (const Request& r : server.seen) {
    REQUIRE(r.body.find("h=1") == std::string::npos);
    REQUIRE(r.url.compare(0, 31, "https://retroachievements.org/d") == 0);
    REQUIRE(r.url.find("TOKEN") == std::string::npos);
  }

  session.Forget();
  REQUIRE(session.Token().empty() && session.User().empty() && !session.Has(410522) && !session.HasUnlocks());

  std::string host;
  std::string path;
  REQUIRE(SplitUrl("https://media.retroachievements.org/Badge/1.png", host, path));
  REQUIRE(host == "media.retroachievements.org" && path == "/Badge/1.png");
  REQUIRE(SplitUrl("https://retroachievements.org/dorequest.php", host, path));
  REQUIRE(!SplitUrl("http://retroachievements.org/x", host, path));
  REQUIRE(!SplitUrl("https://evilretroachievements.org/x", host, path));
  REQUIRE(!SplitUrl("https://retroachievements.org.example/x", host, path));
  REQUIRE(!SplitUrl("https://retroachievements.org", host, path));

  std::string user;
  std::string token;
  REQUIRE(ParseLogin(FormatLogin("Samus", "TOKEN"), user, token) && user == "Samus" && token == "TOKEN");
  REQUIRE(ParseLogin("user A\r\ntoken B\r\n", user, token) && user == "A" && token == "B");
  REQUIRE(!ParseLogin("user A\n", user, token));
  REQUIRE(!ParseLogin("", user, token));
  return 0;
}
