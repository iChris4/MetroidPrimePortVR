#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// RetroAchievements (retroachievements.org): sends the achievements earned here
// (port_achievements.h) to the player's account, to the existing set of the GameCube game.
//
// RetroAchievements lets ports use a game's set in Casual mode without approval: the set as it
// is, never a hardcore unlock, and a User-Agent of their own. So nothing here can ask for a
// hardcore unlock.
//
// The password is sent once, over verified TLS, for the token the server returns. Only the name
// and the token are kept, in retroachievements.txt in the user folder; logging out deletes it.
// Neither is ever logged.
//
// The protocol and the achievement ids follow PrimeRecomp's runtime/retroach.c (MIT, see
// packaging/licenses/primerecomp-MIT.txt). Requests and replies are rcheevos' (extern/rcheevos).

namespace PortRetroAch {

// Off: nothing is sent, only read. RetroAchievements' rules for ports (their docs, "Recomps &
// Decomps", December 9, 2026) want the server's own conditions evaluated by rcheevos over the
// console's memory addresses. Watcher and Tracker decide here instead, so what they decide must
// not reach an account.
inline constexpr bool kSendAwards = false;

// The disc's hash, which tells the server the game (port_retroach_disc.cpp). Empty when it can't
// be read. Slow: not on the main thread.
std::string DiscHash();

struct Request {
  std::string url;
  std::string body; // sent as a POST; never part of the URL or the log
  std::string contentType;
};
struct Reply {
  int status = 0; // HTTP status, 0 for no reply
  std::string body;
};
using Transport = std::function< Reply(const Request&) >;

struct Earned {
  uint32_t id = 0;
  int64_t when = 0; // Unix time, 0 if not known
};

enum EOutcome {
  kOutcome_Ok,
  kOutcome_Later,   // the server can't be reached or is busy: try again
  kOutcome_Refused, // the server said no: Message()
};

// The conversation with the server, without a thread or a file so it can be tested.
class Session {
public:
  explicit Session(Transport transport) : mTransport(std::move(transport)) {}

  // With a password, or with the token of an earlier login.
  EOutcome Login(const std::string& user, const std::string& password, const std::string& token);
  // The set of the disc with that hash, with its own names and conditions. Refused when
  // RetroAchievements doesn't know the disc.
  EOutcome FetchSet(const std::string& hash);
  // What the account has, without starting a session.
  EOutcome FetchUnlocks();
  // Tells the server the game is being played; it answers with what the account has.
  EOutcome Start();
  // Sends each one the set has and the account doesn't. One refused isn't sent again until the
  // next Start.
  EOutcome Sync(const std::vector< Earned >& earned, int64_t now);
  EOutcome Ping(const std::string& presence);
  void Forget();

  bool HasSet() const { return mHasSet; }
  // The server's reply with the set, as it came: no login in it.
  const std::string& SetReply() const { return mSetReply; }
  uint32_t Game() const { return mGame; }
  bool HasUnlocks() const { return mHasUnlocks; }
  const std::set< uint32_t >& Unlocks() const { return mUnlocked; }
  bool Has(uint32_t id) const { return mUnlocked.count(id) != 0; }
  const std::string& User() const { return mUser; }
  const std::string& Token() const { return mToken; }
  const std::string& Message() const { return mMessage; }
  struct Names {
    std::string title;
    std::string description;
    uint32_t points = 0;
    std::string badge; // its picture's address
  };
  const std::map< uint32_t, Names >& Set() const { return mSet; }

private:
  EOutcome Award(const Earned& earned, int64_t now);
  EOutcome Failed(const Reply& reply, const char* why);

  Transport mTransport;
  std::string mUser;
  std::string mToken;
  std::string mMessage;
  std::map< uint32_t, Names > mSet;
  bool mHasSet = false;
  std::string mSetReply;
  uint32_t mGame = 0;
  bool mHasUnlocks = false;
  std::set< uint32_t > mUnlocked;
  std::set< uint32_t > mRefused;
};

// retroachievements.txt: "user <name>" and "token <token>".
bool ParseLogin(const std::string& text, std::string& user, std::string& token);
std::string FormatLogin(const std::string& user, const std::string& token);

// "https://host/path" of RetroAchievements' own servers only.
bool SplitUrl(const std::string& url, std::string& host, std::string& path);

// Port glue: one background thread. Main thread calls only, none of them blocks.

enum EStatus {
  kStatus_LoggedOut,
  kStatus_Working,
  kStatus_Online,
  kStatus_Offline, // logged in, the server can't be reached now
};
struct Status {
  EStatus status = kStatus_LoggedOut;
  std::string user;
  std::string message; // why the last login failed, or empty
  bool inSession = false;
  int onAccount = 0; // of the set, wherever they were earned
  int waiting = 0;   // earned here, not on the account yet
};

// Once a frame while achievements are on: what's earned, and whether a game is being played.
// With `send` off (spectator mode) what's earned waits here.
// The first call reads the login kept from before. Not called, nothing is sent.
void Update(const std::string& loginFile, const std::vector< Earned >& earned, bool playing,
            const std::string& presence, bool send);
void Login(const std::string& user, const std::string& password);
void Logout();
Status GetStatus();
// Whether the account has it, once known.
bool OnAccount(uint32_t id);
// The set's own name and description, once known.
bool SetNames(uint32_t id, Session::Names& out);
// The achievement's picture (PNG) once downloaded, else empty. Kept in retroachievements_badges
// beside the login file.
std::string BadgeFile(uint32_t id);

} // namespace PortRetroAch
