// RetroAchievements: see port_retroach.h.
#include "port_retroach.h"

#include "port_build_info.h"
#include "port_log.h"
#include "port_utf8_path.h"
#include "port_ws.h"

#include "rc_api_request.h"
#include "rc_api_user.h"
#include "rc_client.h"
#include "rc_error.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <system_error>
#include <thread>
#include <utility>

namespace PortRetroAch {
namespace {

using Clock = std::chrono::steady_clock;

void Wipe(std::string& text) {
  volatile char* at = text.empty() ? nullptr : &text[0];
  for (size_t i = 0; i < text.size(); ++i) {
    at[i] = 0;
  }
  text.clear();
}

// Written beside and renamed over, so a crash can't leave half a file.
bool WriteFile(const std::filesystem::path& path, const std::string& data, bool secret) {
  std::filesystem::path part = path;
  part += ".part";
  std::error_code ec;
  bool ok = false;
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (secret) {
      std::filesystem::permissions(part, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ec);
    }
    out << data;
    out.close();
    ok = !out.fail();
  }
  if (ok) {
    ec.clear();
    std::filesystem::rename(part, path, ec);
  }
  if (!ok || ec) {
    std::filesystem::remove(part, ec);
    return false;
  }
  return true;
}

} // namespace

bool ParseLogin(const std::string& text, std::string& user, std::string& token) {
  user.clear();
  token.clear();
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.compare(0, 5, "user ") == 0) {
      user = line.substr(5);
    } else if (line.compare(0, 6, "token ") == 0) {
      token = line.substr(6);
    }
  }
  return !user.empty() && !token.empty();
}

std::string FormatLogin(const std::string& user, const std::string& token) {
  return "# Your RetroAchievements login: a token, not your password. Don't share this file.\n"
         "# Log out under F1 > Achievements, or delete it.\nuser " +
         user + "\ntoken " + token + "\n";
}

bool SplitUrl(const std::string& url, std::string& host, std::string& path) {
  const std::string scheme = "https://";
  if (url.compare(0, scheme.size(), scheme) != 0) {
    return false; // never a password or a token in the clear
  }
  const size_t slash = url.find('/', scheme.size());
  if (slash == std::string::npos) {
    return false;
  }
  host = url.substr(scheme.size(), slash - scheme.size());
  path = url.substr(slash);
  const std::string own = "retroachievements.org";
  return host == own || (host.size() > own.size() + 1 &&
                         host.compare(host.size() - own.size() - 1, std::string::npos, "." + own) == 0);
}

std::string UserAgent() {
#if defined(_WIN32)
  const char* system = "Windows";
#elif defined(__APPLE__)
  const char* system = "macOS";
#elif defined(__ANDROID__)
  const char* system = "Android";
#else
  const char* system = "Linux";
#endif
  char library[64] = {};
  rc_client_get_user_agent_clause(nullptr, library, sizeof(library));
  return std::string("PrimedGun/") + MP_PRIMEDGUN_VERSION + " (" + system + ") " + library;
}

EGroup GroupOf(const Row& row) {
  const std::string& text = row.description;
  const auto has = [&text](const char* words) { return text.find(words) != std::string::npos; };
  const auto starts = [&text](const char* word) { return text.compare(0, std::char_traits< char >::length(word), word) == 0; };
  if (has("Hard Mode")) {
    return kGroup_Hard;
  }
  if (starts("Visit") || starts("Download") || has("scan rate") || has("item co") || has("Log Book")) {
    return kGroup_Exploration;
  }
  if (row.missable) {
    return kGroup_Challenges;
  }
  if (starts("Obtain") || starts("Recover") || starts("Collect")) {
    return kGroup_Upgrades;
  }
  return row.story || starts("Defeat") ? kGroup_Bosses : kGroup_Other;
}

// The jobs, one after another on one thread; what each leaves to do runs in Frame.
struct Client::Impl {
  using Work = std::function< void() >;
  struct Job {
    std::function< Work() > run;
    bool later = false; // a picture: after everything else
  };

  Host host;
  rc_client_t* rc = nullptr;
  Client* owner = nullptr;

  std::mutex mutex;
  std::condition_variable wake;
  std::deque< Job > jobs;
  std::deque< Work > done;
  bool stop = false;
  bool workerDone = false;
  std::thread worker;

  // Main thread's.
  std::string user;
  std::string token;
  std::string discHash;
  uint32_t login = 0; // counts them, so an old answer is told apart
  bool busy = false;  // logging in or loading
  bool loggedIn = false;
  bool encore = false;
  bool spectator = false;
  bool evaluating = false;
  bool refresh = false;
  Clock::time_point nextTry{};
  Clock::time_point nextRefresh{};
  int delay = 15;
  std::deque< Event > events;
  std::vector< Row > hidden;       // the challenges that ended this frame
  std::set< uint32_t > unlocked;   // and what was earned in it
  std::map< uint32_t, Clock::time_point > challengeTold;
  std::map< std::string, std::string > badgeUrls;
  std::map< std::string, std::string > badgeFiles;
  std::set< std::string > badgesAsked;
  std::set< uint32_t > owned; // what the account has, as it says itself

  std::filesystem::path LoginFile() const { return PortUtf8::FromUtf8(host.folder + "retroachievements.txt"); }

  void Add(std::function< Work() > run, bool later = false) {
    std::lock_guard< std::mutex > lock(mutex);
    const auto at = later ? jobs.end() : std::find_if(jobs.begin(), jobs.end(), [](const Job& job) { return job.later; });
    jobs.insert(at, {std::move(run), later});
    if (host.threaded && !worker.joinable() && !stop) {
      worker = std::thread([this] { Run(); });
    }
    wake.notify_all();
  }

  void Run() {
    std::unique_lock< std::mutex > lock(mutex);
    while (!stop) {
      if (jobs.empty()) {
        wake.wait(lock);
        continue;
      }
      const Job job = std::move(jobs.front());
      jobs.pop_front();
      lock.unlock();
      Work after = job.run();
      lock.lock();
      done.push_back(std::move(after));
    }
    workerDone = true;
    wake.notify_all();
  }

  void Pump() {
    if (!host.threaded) {
      while (!jobs.empty()) {
        const Job job = std::move(jobs.front());
        jobs.pop_front();
        done.push_back(job.run());
      }
    }
    std::deque< Work > now;
    {
      std::lock_guard< std::mutex > lock(mutex);
      now.swap(done);
    }
    for (const Work& work : now) {
      work();
    }
  }

  static Impl& Of(const rc_client_t* client) { return *static_cast< Impl* >(rc_client_get_userdata(client)); }

  static uint32_t RC_CCONV Read(uint32_t address, uint8_t* out, uint32_t size, rc_client_t* client) {
    return Of(client).host.read(address, out, size);
  }

  static void RC_CCONV Call(const rc_api_request_t* api, rc_client_server_callback_t callback, void* data,
                            rc_client_t* client) {
    Impl& self = Of(client);
    auto request = std::make_shared< Request >();
    request->url = api->url != nullptr ? api->url : "";
    request->body = api->post_data != nullptr ? api->post_data : "";
    request->contentType = api->content_type != nullptr ? api->content_type : "application/x-www-form-urlencoded";
    self.Add([&self, request, callback, data]() -> Work {
      auto reply = std::make_shared< Reply >(self.host.post(*request));
      Wipe(request->body); // held the password or the token
      return [reply, callback, data] {
        rc_api_server_response_t response = {};
        response.body = reply->body.c_str();
        response.body_length = reply->body.size();
        response.http_status_code =
            reply->status > 0 ? reply->status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
        callback(&response, data);
        Wipe(reply->body); // a login's reply has the token
      };
    });
  }

  static void RC_CCONV Log(const char* message, const rc_client_t*) {
    PortLog::Write("[retroachievements] %s\n", message);
  }

  static void RC_CCONV Handle(const rc_client_event_t* event, rc_client_t* client);

  // What the account has. rc_client doesn't ask in spectator mode, which has no session.
  void AskUnlocks(uint32_t game) {
    owned.clear();
    for (const uint32_t mode : {0u, 1u}) { // the server keeps the two apart; this only reads
      rc_api_fetch_user_unlocks_request_t params = {};
      params.username = user.c_str();
      params.api_token = token.c_str();
      params.game_id = game;
      params.hardcore = mode;
      rc_api_request_t api = {};
      if (rc_api_init_fetch_user_unlocks_request_hosted(&api, &params, nullptr) == RC_OK) {
        auto request = std::make_shared< Request >();
        request->url = api.url != nullptr ? api.url : "";
        request->body = api.post_data != nullptr ? api.post_data : "";
        request->contentType = api.content_type != nullptr ? api.content_type : "";
        const uint32_t asked = login;
        Add([this, request, asked]() -> Work {
          auto reply = std::make_shared< Reply >(host.post(*request));
          Wipe(request->body);
          return [this, reply, asked] {
            rc_api_server_response_t server = {};
            server.body = reply->body.c_str();
            server.body_length = reply->body.size();
            server.http_status_code = reply->status;
            rc_api_fetch_user_unlocks_response_t response = {};
            if (reply->status == 200 &&
                rc_api_process_fetch_user_unlocks_server_response(&response, &server) == RC_OK && asked == login) {
              for (uint32_t i = 0; i < response.num_achievement_ids; ++i) {
                owned.insert(response.achievement_ids[i]);
              }
              refresh = true;
            }
            rc_api_destroy_fetch_user_unlocks_response(&response);
          };
        });
      }
      rc_api_destroy_request(&api);
    }
  }

  Event Make(EEvent kind, const Row& row) const {
    Event event;
    event.kind = kind;
    event.id = row.id;
    event.title = row.title;
    event.description = row.description;
    event.points = row.points;
    event.badge = row.badge;
    event.spectator = rc_client_get_spectator_mode_enabled(rc) != 0;
    return event;
  }

  void WantBadge(const std::string& badge) {
    const auto url = badgeUrls.find(badge);
    if (url == badgeUrls.end() || !badgesAsked.insert(badge).second) {
      return;
    }
    const std::filesystem::path file =
        PortUtf8::FromUtf8(host.folder + "retroachievements_badges") / (badge + ".png");
    const std::string address = url->second;
    Add(
        [this, badge, file, address]() -> Work {
          std::error_code ec;
          bool ok = std::filesystem::exists(file, ec);
          if (!ok) {
            std::string data;
            std::filesystem::create_directories(file.parent_path(), ec);
            ok = host.get(address, data) && data.compare(0, 4, "\x89PNG") == 0 && WriteFile(file, data, false);
          }
          return [this, badge, file, ok] {
            if (ok) {
              const std::u8string name = file.u8string();
              badgeFiles[badge] = std::string(name.begin(), name.end());
            }
          };
        },
        true);
  }
};

namespace {

// The server's own notices ("Unknown Emulator") come as achievements from here on.
constexpr uint32_t kNotice = 101000000;

Row MakeRow(const rc_client_achievement_t& a) {
  Row row;
  row.id = a.id;
  row.title = a.title != nullptr ? a.title : "";
  row.description = a.description != nullptr ? a.description : "";
  row.progress = a.measured_progress;
  row.points = a.points;
  for (const char* c = a.badge_name; *c != 0; ++c) { // it names a file
    if ((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z')) {
      row.badge += *c;
    }
  }
  row.missable = a.type == RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE;
  row.story = a.type == RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION || a.type == RC_CLIENT_ACHIEVEMENT_TYPE_WIN;
  row.unlocked = a.unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
  row.unsupported = a.bucket == RC_CLIENT_ACHIEVEMENT_BUCKET_UNSUPPORTED;
  return row;
}

} // namespace

void RC_CCONV Client::Impl::Handle(const rc_client_event_t* event, rc_client_t* client) {
  Impl& self = Of(client);
  Client& owner = *self.owner;
  switch (event->type) {
  case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
    const Row row = MakeRow(*event->achievement);
    PortLog::Write("[retroachievements] unlocked %u\n", row.id);
    self.unlocked.insert(row.id);
    // In spectator mode rc_client doesn't know which ones the account has.
    if (self.encore || self.owned.count(row.id) == 0 || rc_client_get_spectator_mode_enabled(client) == 0) {
      self.events.push_back(self.Make(kEvent_Unlocked, row));
    }
    self.refresh = true;
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
  case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE: {
    const Row row = MakeRow(*event->achievement);
    if (!self.encore && self.owned.count(row.id) != 0) {
      break;
    }
    Event now = self.Make(kEvent_Progress, row);
    now.progress = row.progress;
    now.done = event->achievement->measured_percent / 100.f;
    if (!self.events.empty() && self.events.back().kind == kEvent_Progress && self.events.back().id == row.id) {
      self.events.back() = now;
    } else {
      self.events.push_back(now);
    }
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW: {
    const Row row = MakeRow(*event->achievement);
    if (!self.encore && self.owned.count(row.id) != 0) {
      break;
    }
    owner.mChallenges.push_back(row);
    // One that comes and goes is told once a minute.
    const Clock::time_point now = Clock::now();
    const auto told = self.challengeTold.find(row.id);
    if (told == self.challengeTold.end() || now - told->second > std::chrono::seconds(60)) {
      self.challengeTold[row.id] = now;
      self.events.push_back(self.Make(kEvent_Challenge, row));
    }
    break;
  }
  case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE: {
    const uint32_t id = event->achievement->id;
    if (std::erase_if(owner.mChallenges, [id](const Row& row) { return row.id == id; }) != 0) {
      self.hidden.push_back(MakeRow(*event->achievement)); // earned or lost: known after the frame
    }
    break;
  }
  case RC_CLIENT_EVENT_SERVER_ERROR:
    owner.mStatus.message = event->server_error != nullptr && event->server_error->error_message != nullptr
                                ? event->server_error->error_message
                                : "RetroAchievements turned something down.";
    break;
  case RC_CLIENT_EVENT_DISCONNECTED: // rc_client keeps what's to be sent and tries again
    owner.mStatus.status = kStatus_Offline;
    break;
  case RC_CLIENT_EVENT_RECONNECTED:
    owner.mStatus.status = kStatus_Online;
    break;
  default: // leaderboards are for hardcore
    break;
  }
}

Client::Client(Host host) : mImpl(std::make_unique< Impl >()) {
  Impl& self = *mImpl;
  self.host = std::move(host);
  self.owner = this;
  self.rc = rc_client_create(Impl::Read, Impl::Call);
  // Before anything else, as their rules say; nothing turns it on again.
  rc_client_set_hardcore_enabled(self.rc, 0);
  rc_client_set_userdata(self.rc, &self);
  rc_client_set_event_handler(self.rc, Impl::Handle);
  rc_client_enable_logging(self.rc, RC_CLIENT_LOG_LEVEL_WARN, Impl::Log);
  std::ifstream in(self.LoginFile(), std::ios::binary);
  const std::string text((std::istreambuf_iterator< char >(in)), std::istreambuf_iterator< char >());
  if (ParseLogin(text, self.user, self.token)) {
    mStatus.status = kStatus_Working;
    mStatus.user = self.user;
  }
}

Client::~Client() {
  Impl& self = *mImpl;
  if (self.worker.joinable()) {
    std::unique_lock< std::mutex > lock(self.mutex);
    self.stop = true;
    self.wake.notify_all();
    const bool done = self.wake.wait_for(lock, std::chrono::seconds(2), [&self] { return self.workerDone; });
    lock.unlock();
    if (!done) { // still in a request: it goes with the process
      self.worker.detach();
      (void)mImpl.release();
      return;
    }
    self.worker.join();
  }
  rc_client_destroy(self.rc);
}

void Client::Forget() {
  Impl& self = *mImpl;
  ++self.login;
  self.busy = self.loggedIn = false;
  self.nextTry = {};
  self.delay = 15;
  self.events.clear();
  self.owned.clear();
  mRows.clear();
  mChallenges.clear();
  mStatus = Status();
}

void Client::Login(const std::string& user, const std::string& password) {
  if (user.empty() || password.empty()) {
    return;
  }
  Logout();
  Impl& self = *mImpl;
  mStatus.status = kStatus_Working;
  self.busy = true;
  struct Data {
    Client* client;
    uint32_t login;
  };
  rc_client_begin_login_with_password(
      self.rc, user.c_str(), password.c_str(),
      [](int result, const char* error, rc_client_t* rc, void* userdata) {
        const std::unique_ptr< Data > data(static_cast< Data* >(userdata));
        Client& client = *data->client;
        Impl& self = *client.mImpl;
        if (data->login != self.login) {
          return;
        }
        self.busy = false;
        const rc_client_user_t* info = rc_client_get_user_info(rc);
        if (result != RC_OK || info == nullptr) {
          client.mStatus = Status();
          client.mStatus.message = result == RC_NO_RESPONSE ? "RetroAchievements can't be reached. Try again."
                                   : error != nullptr       ? error
                                                            : "The login failed.";
          PortLog::Write("[retroachievements] login failed\n");
          return;
        }
        self.user = info->username;
        self.token = info->token;
        if (!WriteFile(self.LoginFile(), FormatLogin(self.user, self.token), true)) {
          PortLog::Write("[retroachievements] couldn't keep the login\n");
        }
        PortLog::Write("[retroachievements] logged in\n");
        self.loggedIn = true;
        client.mStatus.status = kStatus_Online;
        client.mStatus.user = info->display_name;
        client.LoadGame();
      },
      new Data{this, self.login});
}

void Client::Logout() {
  Impl& self = *mImpl;
  Forget();
  rc_client_logout(self.rc);
  self.user.clear();
  Wipe(self.token);
  std::error_code ec;
  std::filesystem::remove(self.LoginFile(), ec);
}

void Client::SetModes(bool encore, bool spectator) {
  Impl& self = *mImpl;
  if (encore == self.encore && spectator == self.spectator) {
    return;
  }
  self.encore = encore;
  self.spectator = spectator;
  // rc_client takes both when it loads the set.
  if (mStatus.game && !self.busy) {
    LoadGame();
  }
}

void Client::LoadGame() {
  Impl& self = *mImpl;
  self.busy = true;
  mStatus.game = false;
  mChallenges.clear();
  const uint32_t login = self.login;
  self.Add([this, login]() -> Impl::Work {
    // Only this job writes it, and one at a time.
    const std::string hash = mImpl->discHash.empty() ? mImpl->host.hash() : mImpl->discHash;
    return [this, login, hash] {
      Impl& self = *mImpl;
      self.discHash = hash;
      if (login != self.login) {
        return;
      }
      if (hash.empty()) {
        self.busy = false;
        self.nextTry = Clock::time_point::max();
        mStatus.message = "The disc can't be read.";
        return;
      }
      rc_client_unload_game(self.rc);
      rc_client_set_encore_mode_enabled(self.rc, self.encore ? 1 : 0);
      rc_client_set_spectator_mode_enabled(self.rc, self.spectator ? 1 : 0);
      struct Data {
        Client* client;
        uint32_t login;
        bool encore;
        bool spectator;
      };
      rc_client_begin_load_game(
          self.rc, hash.c_str(),
          [](int result, const char* error, rc_client_t* rc, void* userdata) {
            const std::unique_ptr< Data > data(static_cast< Data* >(userdata));
            Client& client = *data->client;
            Impl& self = *client.mImpl;
            if (data->login != self.login) {
              return;
            }
            self.busy = false;
            if (result == RC_OK) {
              const rc_client_game_t* game = rc_client_get_game_info(rc);
              client.mStatus.game = true;
              client.mStatus.status = kStatus_Online;
              client.mStatus.message.clear();
              self.delay = 15;
              self.evaluating = false;
              if (game != nullptr) {
                self.AskUnlocks(game->id);
              }
              client.Refresh();
              PortLog::Write("[retroachievements] disc %s is game %u, casual mode, %d achievements%s%s\n",
                             self.discHash.c_str(), game != nullptr ? game->id : 0, client.mStatus.total,
                             data->encore ? ", encore" : "", data->spectator ? ", spectator" : "");
              if (data->encore != self.encore || data->spectator != self.spectator) {
                client.LoadGame();
              }
              return;
            }
            if (result == RC_NO_GAME_LOADED) {
              self.nextTry = Clock::time_point::max();
              client.mStatus.message = "RetroAchievements doesn't know this disc.";
              PortLog::Write("[retroachievements] disc %s isn't known\n", self.discHash.c_str());
              return;
            }
            client.mStatus.status = kStatus_Offline;
            client.mStatus.message = error != nullptr && result != RC_NO_RESPONSE ? error : "";
            self.nextTry = Clock::now() + std::chrono::seconds(self.delay);
            self.delay = std::min(self.delay * 2, 300);
          },
          new Data{this, login, self.encore, self.spectator});
    };
  });
}

void Client::Refresh() {
  Impl& self = *mImpl;
  mRows.clear();
  mStatus.unlocked = mStatus.total = mStatus.points = mStatus.allPoints = 0;
  rc_client_achievement_list_t* list = rc_client_create_achievement_list(
      self.rc, RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
  for (uint32_t b = 0; list != nullptr && b < list->num_buckets; ++b) {
    const rc_client_achievement_bucket_t& bucket = list->buckets[b];
    // The bonus sets need parts of the disc the port doesn't run.
    const rc_client_game_t* game = rc_client_get_game_info(self.rc);
    const rc_client_subset_t* subset =
        bucket.subset_id != 0 ? rc_client_get_subset_info(self.rc, bucket.subset_id) : nullptr;
    if (subset != nullptr && game != nullptr && std::string(subset->title) != game->title) {
      continue;
    }
    for (uint32_t i = 0; i < bucket.num_achievements; ++i) {
      const rc_client_achievement_t& a = *bucket.achievements[i];
      if (a.id >= kNotice) {
        continue;
      }
      Row row = MakeRow(a);
      row.unlocked = row.unlocked || self.owned.count(row.id) != 0;
      ++mStatus.total;
      mStatus.unlocked += row.unlocked ? 1 : 0;
      mStatus.points += row.unlocked ? static_cast< int >(row.points) : 0;
      mStatus.allPoints += static_cast< int >(row.points);
      if (!row.badge.empty() && a.badge_url != nullptr) {
        self.badgeUrls[row.badge] = a.badge_url;
      }
      mRows.push_back(row);
    }
  }
  if (list != nullptr) {
    rc_client_destroy_achievement_list(list);
  }
  for (const bool unlocked : {true, false}) {
    for (const Row& row : mRows) {
      if (row.unlocked == unlocked) {
        self.WantBadge(row.badge);
      }
    }
  }
}

void Client::Frame(bool evaluate) {
  Impl& self = *mImpl;
  self.Pump();
  const Clock::time_point now = Clock::now();
  if (!self.busy && !self.token.empty() && now >= self.nextTry) {
    if (!self.loggedIn) {
      self.busy = true;
      struct Data {
        Client* client;
        uint32_t login;
      };
      rc_client_begin_login_with_token(
          self.rc, self.user.c_str(), self.token.c_str(),
          [](int result, const char* error, rc_client_t* rc, void* userdata) {
            const std::unique_ptr< Data > data(static_cast< Data* >(userdata));
            Client& client = *data->client;
            Impl& self = *client.mImpl;
            if (data->login != self.login) {
              return;
            }
            self.busy = false;
            const rc_client_user_t* info = rc_client_get_user_info(rc);
            if (result == RC_OK && info != nullptr) {
              self.loggedIn = true;
              client.mStatus.status = kStatus_Online;
              client.mStatus.user = info->display_name;
              client.LoadGame();
            } else if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN || result == RC_ACCESS_DENIED) {
              client.Logout();
              client.mStatus.message = "RetroAchievements asks you to log in again.";
              PortLog::Write("[retroachievements] the kept login was turned down\n");
            } else {
              client.mStatus.status = kStatus_Offline;
              client.mStatus.message = error != nullptr && result != RC_NO_RESPONSE ? error : "";
              self.nextTry = Clock::now() + std::chrono::seconds(self.delay);
              self.delay = std::min(self.delay * 2, 300);
            }
          },
          new Data{this, self.login});
    } else if (!mStatus.game) {
      LoadGame();
    }
  }
  if (!mStatus.game) {
    return;
  }
  if (evaluate) {
    if (!self.evaluating) {
      rc_client_reset(self.rc);
      mChallenges.clear();
        }
    self.hidden.clear();
    self.unlocked.clear();
    rc_client_do_frame(self.rc);
    for (const Row& row : self.hidden) {
      if (self.unlocked.count(row.id) == 0) {
        self.events.push_back(self.Make(kEvent_ChallengeOver, row));
      }
    }
  } else {
    rc_client_idle(self.rc);
  }
  self.evaluating = evaluate;
  if (self.refresh || now >= self.nextRefresh) {
    self.refresh = false;
    self.nextRefresh = now + std::chrono::seconds(5);
    Refresh();
  }
}

void Client::Reset() { mImpl->evaluating = false; }

bool Client::TakeEvent(Event& out) {
  if (mImpl->events.empty()) {
    return false;
  }
  out = mImpl->events.front();
  mImpl->events.pop_front();
  return true;
}

std::string Client::BadgeFile(const std::string& badge) {
  const auto it = mImpl->badgeFiles.find(badge);
  return it != mImpl->badgeFiles.end() ? it->second : std::string();
}

Host MakeHost(std::function< uint32_t(uint32_t, uint8_t*, uint32_t) > read, const std::string& folder) {
  Host host;
  host.read = std::move(read);
  host.folder = folder;
  host.hash = DiscHash;
  host.post = [](const Request& request) {
    Reply reply;
    std::string server;
    std::string path;
    if (!SplitUrl(request.url, server, path)) {
      return reply;
    }
    const std::string headers =
        "User-Agent: " + UserAgent() + "\r\nContent-Type: " + request.contentType + "\r\n";
    PortWs::Client client;
    if (!client.HttpPost(server, 443, path, 20000, true, headers, request.body, reply.status, reply.body, 4u << 20)) {
      PortLog::Write("[retroachievements] no reply: %s\n", client.Error());
      return Reply();
    }
    return reply;
  };
  host.get = [](const std::string& url, std::string& body) {
    std::string server;
    std::string path;
    int status = 0;
    PortWs::Client client;
    return SplitUrl(url, server, path) &&
           client.HttpGet(server, 443, path, 10000, true, "User-Agent: " + UserAgent() + "\r\n", status, body,
                          1u << 20) &&
           status == 200;
  };
  return host;
}

} // namespace PortRetroAch
