// The RetroAchievements conversation against a stand-in server.
#include "port_retroach.h"
#include "port_test.h"

#include <string>
#include <vector>

extern const char kMpPrimedGunVersion[] = "test";

using namespace PortRetroAch;

namespace {

struct Server {
  std::vector< Request > seen;
  bool down = false;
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
    if (Has(body, "r=patch")) {
      return {200, R"({"Success":true,"PatchData":{"ID":3154,"Title":"Metroid Prime","ConsoleID":16,"ImageIcon":"/i.png","ImageIconURL":"https://x/i.png","RichPresencePatch":"","Achievements":[)"
                   R"({"ID":437019,"MemAddr":"0=1","Title":"First","Description":"One","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0},)"
                   R"({"ID":410522,"MemAddr":"0=1","Title":"Second","Description":"Two","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":3,"Type":null,"Rarity":1.0,"RarityHardcore":1.0},)"
                   R"({"ID":999,"MemAddr":"0=1","Title":"Draft","Description":"No","Points":5,"Author":"A","Modified":1,"Created":1,"BadgeName":"1","BadgeURL":"u","BadgeLockedURL":"u","Flags":5,"Type":null,"Rarity":1.0,"RarityHardcore":1.0}],"Leaderboards":[]}})"};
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
  REQUIRE(session.FetchSet() == kOutcome_Ok && session.HasSet());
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
