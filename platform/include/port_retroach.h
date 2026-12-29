#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// RetroAchievements (retroachievements.org), through its own client library (extern/rcheevos).
//
// It follows their rules for ports (their docs, "Recomps & Decomps"): the disc's hash tells the
// server the game, the server sends the set, and rc_client evaluates its conditions over the
// console's memory addresses (port_guest_memory.h) and sends what's earned. Casual mode only:
// nothing here can turn hardcore on. No achievement and no game id is written down here.
//
// The password is sent once, over verified TLS, for the token the server returns. Only the name
// and the token are kept, in retroachievements.txt in the user folder; logging out deletes it.
// Neither is ever logged.

struct rc_client_t;

namespace PortRetroAch {

struct Request {
  std::string url;
  std::string body; // sent as a POST; never part of the URL or the log
  std::string contentType;
};
struct Reply {
  int status = 0; // HTTP status, 0 for no reply
  std::string body;
};

// The disc's hash (port_retroach_disc.cpp). Empty when it can't be read. Slow.
std::string DiscHash();

// retroachievements.txt: "user <name>" and "token <token>".
bool ParseLogin(const std::string& text, std::string& user, std::string& token);
std::string FormatLogin(const std::string& user, const std::string& token);
// "https://host/path" of RetroAchievements' own servers only.
bool SplitUrl(const std::string& url, std::string& host, std::string& path);
// The User-Agent header's value, in the form their rules give.
std::string UserAgent();

enum EStatus {
  kStatus_LoggedOut,
  kStatus_Working,
  kStatus_Online,
  kStatus_Offline, // logged in, the server can't be reached now
};
struct Status {
  EStatus status = kStatus_LoggedOut;
  std::string user;
  std::string message; // what's wrong, or empty
  bool game = false;   // the set is there
  int unlocked = 0;
  int total = 0;
  int points = 0; // of the unlocked ones
  int allPoints = 0;
};

struct Row {
  uint32_t id = 0;
  std::string title;
  std::string description;
  std::string progress; // "12/29", or empty
  uint32_t points = 0;
  std::string badge; // its picture's name, for BadgeFile
  bool missable = false; // as the set marks it
  bool story = false;    // the game can't be finished without it
  bool unlocked = false;
  bool unsupported = false;
};

// How the F1 list is divided, only for show: by the set's own marks and descriptions, so one added
// later finds its place too.
enum EGroup {
  kGroup_Bosses,
  kGroup_Challenges,
  kGroup_Upgrades,
  kGroup_Exploration,
  kGroup_Hard,
  kGroup_Other,
  kGroup_Count
};
EGroup GroupOf(const Row& row);

enum EEvent {
  kEvent_Unlocked,
  kEvent_Challenge,     // one that can still be lost can be earned now
  kEvent_ChallengeOver, // and no longer
  kEvent_Progress,      // a measured one moved
};
struct Event {
  EEvent kind = kEvent_Unlocked;
  uint32_t id = 0;
  std::string title;
  std::string description;
  uint32_t points = 0;
  std::string badge;
  bool spectator = false; // not sent
  std::string progress;   // kEvent_Progress: "12/29"
  float done = 0.f;       // and as a fraction
};

// What it needs of the rest of the port, so it can be tested without it.
struct Host {
  std::function< uint32_t(uint32_t address, uint8_t* out, uint32_t size) > read;
  std::function< Reply(const Request&) > post;                 // blocks; worker thread
  std::function< bool(const std::string& url, std::string&) > get; // blocks; worker thread
  std::function< std::string() > hash;                         // blocks; worker thread
  std::string folder;   // the user folder, with its slash
  bool threaded = true; // else the jobs run inside Frame
};

// Main thread only; nothing blocks.
class Client {
public:
  explicit Client(Host host); // reads the login kept from before
  ~Client();
  Client(const Client&) = delete;
  Client& operator=(const Client&) = delete;

  void Login(const std::string& user, const std::string& password);
  void Logout();
  // Encore: the ones already unlocked can be earned again. Spectator: nothing is sent. A change
  // loads the set again.
  void SetModes(bool encore, bool spectator);
  // Once a frame, after the memory is up to date. With `evaluate` off the conditions aren't
  // looked at, and start afresh when it's on again.
  void Frame(bool evaluate);
  // The conditions start afresh: a save state was loaded.
  void Reset();

  const Status& GetStatus() const { return mStatus; }
  const std::vector< Row >& List() const { return mRows; }
  bool TakeEvent(Event& out);
  // The ones that can be earned right now and could be lost.
  const std::vector< Row >& Challenges() const { return mChallenges; }
  // The picture (PNG) once it's downloaded, else empty.
  std::string BadgeFile(const std::string& badge);

private:
  struct Impl;
  void LoadGame();
  void Refresh();
  void Forget();

  std::unique_ptr< Impl > mImpl;
  Status mStatus;
  std::vector< Row > mRows;
  std::vector< Row > mChallenges;
};

// The Host for the running port: network, disc and user folder. `read` is the caller's.
Host MakeHost(std::function< uint32_t(uint32_t, uint8_t*, uint32_t) > read, const std::string& folder);

} // namespace PortRetroAch
