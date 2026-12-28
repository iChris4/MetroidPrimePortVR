// RetroAchievements: see port_retroach.h. The order of the requests and what counts as "try
// again" follow PrimeRecomp's runtime/retroach.c (MIT, packaging/licenses/primerecomp-MIT.txt).
#include "port_retroach.h"

#include "port_build_info.h"
#include "port_log.h"
#include "port_utf8_path.h"
#include "port_ws.h"

#include "rc_api_runtime.h"
#include "rc_api_user.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>

namespace PortRetroAch {
namespace {

void Wipe(std::string& text) {
  volatile char* at = text.empty() ? nullptr : &text[0];
  for (size_t i = 0; i < text.size(); ++i) {
    at[i] = 0;
  }
  text.clear();
}

// A request built by rcheevos, freed with it.
struct ApiRequest {
  rc_api_request_t raw = {};
  ~ApiRequest() {
    if (raw.post_data != nullptr) { // held the password or the token
      volatile char* at = const_cast< char* >(raw.post_data);
      while (*at != 0) {
        *at++ = 0;
      }
    }
    rc_api_destroy_request(&raw);
  }
};

Reply Send(const Transport& transport, const ApiRequest& api) {
  Request request;
  request.url = api.raw.url != nullptr ? api.raw.url : "";
  request.body = api.raw.post_data != nullptr ? api.raw.post_data : "";
  request.contentType = api.raw.content_type != nullptr ? api.raw.content_type : "";
  Reply reply = transport(request);
  Wipe(request.body);
  return reply;
}

rc_api_server_response_t ServerReply(const Reply& reply) {
  rc_api_server_response_t out;
  out.body = reply.body.c_str();
  out.body_length = reply.body.size();
  out.http_status_code = reply.status > 0 ? reply.status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
  return out;
}

// As rcheevos' own client decides.
bool Retryable(const Reply& reply) {
  if (reply.status <= 0 || reply.body.empty()) {
    return true;
  }
  switch (reply.status) {
  case 408:
  case 429:
  case 500:
  case 502:
  case 503:
  case 504:
    return true;
  default:
    return reply.status >= 520 && reply.status <= 525;
  }
}

} // namespace

EOutcome Session::Failed(const Reply& reply, const char* why) {
  if (Retryable(reply)) {
    return kOutcome_Later;
  }
  mMessage = why != nullptr && *why != 0 ? why : "HTTP " + std::to_string(reply.status);
  return kOutcome_Refused;
}

void Session::Forget() {
  mUser.clear();
  Wipe(mToken);
  mMessage.clear();
  mHasUnlocks = false;
  mUnlocked.clear();
  mRefused.clear();
}

EOutcome Session::Login(const std::string& user, const std::string& password, const std::string& token) {
  mMessage.clear();
  rc_api_login_request_t params = {};
  params.username = user.c_str();
  params.password = password.empty() ? nullptr : password.c_str();
  params.api_token = password.empty() ? token.c_str() : nullptr;
  ApiRequest api;
  if (rc_api_init_login_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
    mMessage = "Enter a name and a password.";
    return kOutcome_Refused;
  }
  const Reply reply = Send(mTransport, api);
  rc_api_login_response_t response = {};
  const rc_api_server_response_t server = ServerReply(reply);
  EOutcome outcome;
  if (rc_api_process_login_server_response(&response, &server) == RC_OK && response.response.succeeded &&
      response.username != nullptr && response.api_token != nullptr) {
    mUser = response.username;
    mToken = response.api_token;
    mHasUnlocks = false;
    mUnlocked.clear();
    mRefused.clear();
    outcome = kOutcome_Ok;
  } else {
    outcome = Failed(reply, response.response.error_message);
  }
  rc_api_destroy_login_response(&response);
  return outcome;
}

EOutcome Session::FetchSet(const std::string& hash) {
  if (hash.empty()) {
    mMessage = "The disc can't be read.";
    return kOutcome_Refused;
  }
  rc_api_fetch_game_sets_request_t params = {};
  params.username = mUser.c_str();
  params.api_token = mToken.c_str();
  params.game_hash = hash.c_str();
  ApiRequest api;
  if (rc_api_init_fetch_game_sets_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
    return kOutcome_Refused;
  }
  const Reply reply = Send(mTransport, api);
  rc_api_fetch_game_sets_response_t response = {};
  const rc_api_server_response_t server = ServerReply(reply);
  EOutcome outcome;
  if (rc_api_process_fetch_game_sets_server_response(&response, &server) == RC_OK && response.response.succeeded &&
      response.id != 0) {
    mSet.clear();
    for (uint32_t s = 0; s < response.num_sets; ++s) {
      const rc_api_achievement_set_definition_t& set = response.sets[s];
      if (set.type != RC_ACHIEVEMENT_SET_TYPE_CORE) {
        continue;
      }
      for (uint32_t i = 0; i < set.num_achievements; ++i) {
        const rc_api_achievement_definition_t& a = set.achievements[i];
        if (a.category == RC_ACHIEVEMENT_CATEGORY_PROMOTED) {
          mSet[a.id] = {a.title != nullptr ? a.title : "", a.description != nullptr ? a.description : "",
                        a.points, a.badge_url != nullptr ? a.badge_url : ""};
        }
      }
    }
    mGame = response.session_game_id != 0 ? response.session_game_id : response.id;
    mSetReply = reply.body;
    mHasSet = true;
    outcome = kOutcome_Ok;
  } else if (response.response.succeeded || reply.status == 404) {
    mMessage = "RetroAchievements doesn't know this disc.";
    outcome = kOutcome_Refused;
  } else {
    outcome = Failed(reply, response.response.error_message);
  }
  rc_api_destroy_fetch_game_sets_response(&response);
  return outcome;
}

EOutcome Session::FetchUnlocks() {
  std::set< uint32_t > unlocked;
  // The server keeps the two modes apart; this only reads, and either counts as having it.
  for (const uint32_t hardcore : {0u, 1u}) {
    rc_api_fetch_user_unlocks_request_t params = {};
    params.username = mUser.c_str();
    params.api_token = mToken.c_str();
    params.game_id = mGame;
    params.hardcore = hardcore;
    ApiRequest api;
    if (rc_api_init_fetch_user_unlocks_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
      return kOutcome_Refused;
    }
    const Reply reply = Send(mTransport, api);
    rc_api_fetch_user_unlocks_response_t response = {};
    const rc_api_server_response_t server = ServerReply(reply);
    EOutcome outcome = kOutcome_Ok;
    if (rc_api_process_fetch_user_unlocks_server_response(&response, &server) == RC_OK &&
        response.response.succeeded) {
      for (uint32_t i = 0; i < response.num_achievement_ids; ++i) {
        unlocked.insert(response.achievement_ids[i]);
      }
    } else {
      outcome = Failed(reply, response.response.error_message);
    }
    rc_api_destroy_fetch_user_unlocks_response(&response);
    if (outcome != kOutcome_Ok) {
      return outcome;
    }
  }
  mUnlocked = unlocked;
  mHasUnlocks = true;
  return kOutcome_Ok;
}

EOutcome Session::Start() {
  rc_api_start_session_request_t params = {};
  params.username = mUser.c_str();
  params.api_token = mToken.c_str();
  params.game_id = mGame;
  params.hardcore = 0;
  ApiRequest api;
  if (rc_api_init_start_session_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
    return kOutcome_Refused;
  }
  const Reply reply = Send(mTransport, api);
  rc_api_start_session_response_t response = {};
  const rc_api_server_response_t server = ServerReply(reply);
  EOutcome outcome;
  if (rc_api_process_start_session_server_response(&response, &server) == RC_OK &&
      response.response.succeeded) {
    mUnlocked.clear();
    mRefused.clear();
    for (uint32_t i = 0; i < response.num_unlocks; ++i) {
      mUnlocked.insert(response.unlocks[i].achievement_id);
    }
    for (uint32_t i = 0; i < response.num_hardcore_unlocks; ++i) {
      mUnlocked.insert(response.hardcore_unlocks[i].achievement_id);
    }
    mHasUnlocks = true;
    outcome = kOutcome_Ok;
  } else {
    outcome = Failed(reply, response.response.error_message);
  }
  rc_api_destroy_start_session_response(&response);
  return outcome;
}

EOutcome Session::Award(const Earned& earned, int64_t now) {
  // One earned a while ago, offline or before logging in, goes with the time since. If the
  // server won't take it with that, once more without.
  const int64_t ago = earned.when > 0 ? now - earned.when : 0;
  uint32_t seconds = ago > 10 ? static_cast< uint32_t >(std::min< int64_t >(ago, 0x7fffffff)) : 0;
  for (;;) {
    rc_api_award_achievement_request_t params = {};
    params.username = mUser.c_str();
    params.api_token = mToken.c_str();
    params.achievement_id = earned.id;
    params.hardcore = 0; // Casual only: RetroAchievements' rule for ports
    params.seconds_since_unlock = seconds;
    ApiRequest api;
    if (rc_api_init_award_achievement_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
      return kOutcome_Refused;
    }
    const Reply reply = Send(mTransport, api);
    rc_api_award_achievement_response_t response = {};
    const rc_api_server_response_t server = ServerReply(reply);
    EOutcome outcome;
    if (rc_api_process_award_achievement_server_response(&response, &server) == RC_OK &&
        response.response.succeeded) {
      mUnlocked.insert(earned.id);
      outcome = kOutcome_Ok;
    } else {
      outcome = Failed(reply, response.response.error_message);
    }
    rc_api_destroy_award_achievement_response(&response);
    if (outcome != kOutcome_Refused || seconds == 0) {
      return outcome;
    }
    seconds = 0;
  }
}

EOutcome Session::Sync(const std::vector< Earned >& earned, int64_t now) {
  for (const Earned& one : earned) {
    if (mSet.count(one.id) == 0 || mUnlocked.count(one.id) != 0 || mRefused.count(one.id) != 0) {
      continue;
    }
    switch (Award(one, now)) {
    case kOutcome_Later:
      return kOutcome_Later;
    case kOutcome_Refused:
      mRefused.insert(one.id);
      break;
    case kOutcome_Ok:
      break;
    }
  }
  return kOutcome_Ok;
}

EOutcome Session::Ping(const std::string& presence) {
  rc_api_ping_request_t params = {};
  params.username = mUser.c_str();
  params.api_token = mToken.c_str();
  params.game_id = mGame;
  params.rich_presence = presence.c_str();
  params.hardcore = 0;
  ApiRequest api;
  if (rc_api_init_ping_request_hosted(&api.raw, &params, nullptr) != RC_OK) {
    return kOutcome_Refused;
  }
  const Reply reply = Send(mTransport, api);
  rc_api_ping_response_t response = {};
  const rc_api_server_response_t server = ServerReply(reply);
  const bool ok = rc_api_process_ping_server_response(&response, &server) == RC_OK && response.response.succeeded;
  const EOutcome outcome = ok ? kOutcome_Ok : Failed(reply, response.response.error_message);
  rc_api_destroy_ping_response(&response);
  return outcome;
}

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

std::string FormatLogin(const std::string& user, const std::string& token) {
  return "# Your RetroAchievements login: a token, not your password. Don't share this file.\n"
         "# Log out under F1 > Achievements, or delete it.\nuser " +
         user + "\ntoken " + token + "\n";
}

namespace {

using Clock = std::chrono::steady_clock;

struct Runtime {
  std::mutex mutex;
  std::condition_variable wake;
  std::thread worker;
  std::atomic< bool > cancel{false};
  bool stop = false;
  bool workerDone = false;

  // From the main thread.
  bool loaded = false;
  std::string loginFile;
  std::vector< Earned > earned;
  Clock::time_point lastUpdate{};
  bool playing = false;
  bool send = true;
  std::string presence;
  bool askLogin = false;
  bool askLogout = false;
  std::string askUser;
  std::string askPassword;
  std::string keptUser;
  std::string keptToken;

  // For the main thread.
  Status status;
  std::map< uint32_t, Session::Names > names;
  std::map< uint32_t, std::string > badges;
  std::set< uint32_t > account; // what it has, of the set

  std::set< uint32_t > badgesTried; // the worker's own

  Reply Post(const Request& request) {
    Reply reply;
    std::string host;
    std::string path;
    if (!SplitUrl(request.url, host, path)) {
      return reply;
    }
    const std::string headers = UserAgent() + "Content-Type: " + request.contentType + "\r\n";
    PortWs::Client client;
    client.SetCancelFlag(&cancel);
    if (!client.HttpPost(host, 443, path, 20000, true, headers, request.body, reply.status, reply.body, 4u << 20)) {
      PortLog::Write("[retroachievements] no reply: %s\n", client.Error());
      return {};
    }
    return reply;
  }

  static std::string UserAgent() {
#if defined(_WIN32)
    const char* system = "Windows";
#elif defined(__APPLE__)
    const char* system = "macOS";
#elif defined(__ANDROID__)
    const char* system = "Android";
#else
    const char* system = "Linux";
#endif
    return std::string("User-Agent: PrimedGun/") + MP_PRIMEDGUN_VERSION + " (" + system +
           ") rcheevos/12.5.0\r\n";
  }

  // Downloads a few of the pictures not here yet, the earned ones' first. One that fails isn't
  // tried again until the next start.
  void FetchBadges(const std::string& login, const std::map< uint32_t, Session::Names >& set,
                   const std::vector< Earned >& first) {
    std::vector< uint32_t > order;
    for (const Earned& one : first) {
      order.push_back(one.id);
    }
    for (const auto& [id, names] : set) {
      order.push_back(id);
    }
    const std::filesystem::path folder = PortUtf8::FromUtf8(login).parent_path() / "retroachievements_badges";
    std::error_code ec;
    int fetched = 0;
    for (const uint32_t id : order) {
      const auto it = set.find(id);
      if (it == set.end() || badgesTried.count(id) != 0) {
        continue;
      }
      const std::filesystem::path file = folder / (std::to_string(id) + ".png");
      if (!std::filesystem::exists(file, ec)) {
        std::string host;
        std::string path;
        if (fetched == 4 || cancel) {
          return;
        }
        ++fetched;
        badgesTried.insert(id);
        int status = 0;
        std::string body;
        PortWs::Client client;
        client.SetCancelFlag(&cancel);
        if (!SplitUrl(it->second.badge, host, path) ||
            !client.HttpGet(host, 443, path, 10000, true, UserAgent(), status, body, 1u << 20) || status != 200 ||
            body.compare(0, 4, "\x89PNG") != 0) {
          continue;
        }
        std::filesystem::create_directories(folder, ec);
        std::filesystem::path part = file;
        part += ".part";
        {
          std::ofstream out(part, std::ios::binary | std::ios::trunc);
          out << body;
          out.close();
          if (out.fail()) {
            continue;
          }
        }
        std::filesystem::rename(part, file, ec);
        if (ec) {
          continue;
        }
      }
      badgesTried.insert(id);
      const std::u8string name = file.u8string();
      std::lock_guard< std::mutex > lock(mutex);
      badges[id] = std::string(name.begin(), name.end());
    }
  }

  // The set's conditions, to check the memory they read against what the port has. No login in it.
  static void KeepSet(const std::string& login, const std::string& hash, const Session& session) {
    std::ofstream out(PortUtf8::FromUtf8(login).parent_path() / "retroachievements_set.json",
                      std::ios::binary | std::ios::trunc);
    out << session.SetReply();
    PortLog::Write("[retroachievements] disc %s is game %u, %zu achievements\n", hash.c_str(), session.Game(),
                   session.Set().size());
  }

  void SaveLogin(const std::string& file, const std::string& user, const std::string& token) {
    const std::filesystem::path path = PortUtf8::FromUtf8(file);
    std::filesystem::path part = path;
    part += ".part";
    std::error_code ec;
    bool ok = false;
    {
      std::ofstream out(part, std::ios::binary | std::ios::trunc);
      std::filesystem::permissions(part, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ec);
      out << FormatLogin(user, token);
      out.close();
      ok = !out.fail();
    }
    if (ok) {
      std::filesystem::rename(part, path, ec);
    }
    if (!ok || ec) {
      std::filesystem::remove(part, ec);
      PortLog::Write("[retroachievements] couldn't keep the login\n");
    }
  }

  static void DeleteLogin(const std::string& file) {
    std::error_code ec;
    std::filesystem::remove(PortUtf8::FromUtf8(file), ec);
  }

  void Run() {
    Session session([this](const Request& request) { return Post(request); });
    bool verified = false;
    bool started = false;
    bool unlocksRefused = false;
    int delay = 30;
    Clock::time_point nextTry{};
    Clock::time_point nextPing{};
    std::unique_lock< std::mutex > lock(mutex);
    while (!stop) {
      wake.wait_for(lock, std::chrono::seconds(1));
      if (stop) {
        break;
      }
      const std::string file = loginFile;
      if (askLogout) {
        askLogout = false;
        Wipe(keptToken);
        keptUser.clear();
        session.Forget();
        account.clear();
        verified = started = false;
        status = {};
        DeleteLogin(file);
        PortLog::Write("[retroachievements] logged out\n");
      }
      if (askLogin) {
        askLogin = false;
        const std::string user = askUser;
        std::string password = askPassword;
        Wipe(askPassword);
        lock.unlock();
        const EOutcome outcome = session.Login(user, password, std::string());
        Wipe(password);
        lock.lock();
        verified = outcome == kOutcome_Ok;
        started = false;
        account.clear();
        status = {};
        if (verified) {
          keptUser = session.User();
          keptToken = session.Token();
          status.status = kStatus_Online;
          status.user = keptUser;
          nextTry = {};
          delay = 30;
          SaveLogin(file, keptUser, keptToken);
          PortLog::Write("[retroachievements] logged in\n");
        } else {
          Wipe(keptToken);
          keptUser.clear();
          DeleteLogin(file);
          status.message = outcome == kOutcome_Later ? "RetroAchievements can't be reached. Try again."
                                                     : session.Message();
          PortLog::Write("[retroachievements] login failed\n");
        }
        continue;
      }
      const Clock::time_point now = Clock::now();
      // Achievements switched off stops the updates, and with them everything sent.
      if (keptToken.empty() || now < nextTry || now - lastUpdate > std::chrono::seconds(5)) {
        started = started && now - lastUpdate <= std::chrono::seconds(5);
        status.inSession = started;
        continue;
      }
      std::vector< Earned > have = earned;
      const bool sending = send;
      const bool inPlay = playing;
      const std::string where = presence;
      const std::string user = keptUser;
      const std::string token = keptToken;
      lock.unlock();

      EOutcome outcome = kOutcome_Ok;
      bool rejected = false;
      if (!verified) {
        outcome = session.Login(user, std::string(), token);
        verified = outcome == kOutcome_Ok;
        rejected = outcome == kOutcome_Refused;
      }
      if (outcome == kOutcome_Ok && !session.HasSet()) {
        const std::string hash = DiscHash();
        PortLog::Write("[retroachievements] disc hash %s\n", hash.empty() ? "unknown" : hash.c_str());
        outcome = session.FetchSet(hash);
        if (outcome == kOutcome_Ok) {
          KeepSet(file, hash, session);
        }
      }
      // Before a game is loaded too, for the list. Not worth stopping for: Start tells it again.
      if (outcome == kOutcome_Ok && !session.HasUnlocks() && !unlocksRefused) {
        outcome = session.FetchUnlocks();
        if (outcome == kOutcome_Refused) {
          unlocksRefused = true;
          outcome = kOutcome_Ok;
        }
      }
      started = started && inPlay && sending;
      if (outcome == kOutcome_Ok && inPlay && sending && !started) {
        outcome = session.Start();
        started = outcome == kOutcome_Ok;
        nextPing = {};
        if (started) {
          PortLog::Write("[retroachievements] session started, casual mode\n");
        }
      }
      if (outcome == kOutcome_Ok && started) {
        outcome = session.Sync(have, static_cast< int64_t >(std::time(nullptr)));
      }
      if (outcome == kOutcome_Ok && started && Clock::now() >= nextPing) {
        outcome = session.Ping(where) == kOutcome_Later ? kOutcome_Later : kOutcome_Ok;
        nextPing = Clock::now() + std::chrono::seconds(120);
      }

      lock.lock();
      if (askLogin || askLogout) {
        continue; // this answer is about the login being replaced
      }
      if (rejected) {
        Wipe(keptToken);
        keptUser.clear();
        DeleteLogin(file);
        account.clear();
        status = {};
        status.message = "RetroAchievements asks you to log in again.";
        PortLog::Write("[retroachievements] the kept login was turned down\n");
        continue;
      }
      names = session.Set();
      status.user = session.User();
      status.message.clear();
      status.inSession = started;
      status.onAccount = status.waiting = 0;
      for (const Earned& one : have) {
        status.waiting += names.count(one.id) != 0 && !session.Has(one.id) ? 1 : 0;
      }
      account.clear();
      for (const uint32_t id : session.Unlocks()) {
        if (names.count(id) != 0) {
          account.insert(id);
          have.push_back({id, 0}); // their pictures first too
        }
      }
      status.onAccount = static_cast< int >(account.size());
      if (outcome == kOutcome_Ok) {
        status.status = kStatus_Online;
        delay = 30;
        nextTry = {};
      } else {
        status.status = kStatus_Offline;
        status.message = outcome == kOutcome_Refused ? session.Message() : std::string();
        nextTry = Clock::now() + std::chrono::seconds(delay);
        delay = std::min(delay * 2, 300);
        PortLog::Write("[retroachievements] trying again later\n");
      }
      if (outcome == kOutcome_Ok && badgesTried.size() < names.size()) {
        const std::map< uint32_t, Session::Names > set = names;
        lock.unlock();
        FetchBadges(file, set, have);
        lock.lock();
      }
    }
    workerDone = true;
    wake.notify_all();
  }

  // With the lock held.
  void StartWorker() {
    if (!worker.joinable() && !stop) {
      worker = std::thread([this] { Run(); });
    }
  }

  void Shutdown() {
    {
      std::lock_guard< std::mutex > lock(mutex);
      stop = true;
    }
    cancel = true;
    wake.notify_all();
    if (!worker.joinable()) {
      return;
    }
    bool done;
    {
      std::unique_lock< std::mutex > lock(mutex);
      done = wake.wait_for(lock, std::chrono::seconds(2), [this] { return workerDone; });
    }
    if (done) {
      worker.join();
    } else {
      worker.detach();
    }
  }
};

Runtime& GetRuntime() {
  // Leaked, so a worker still in a request at exit never sees it destroyed.
  static Runtime* runtime = new Runtime;
  static struct Stopper {
    Runtime* runtime;
    ~Stopper() { runtime->Shutdown(); }
  } stopper{runtime};
  return *runtime;
}

} // namespace

void Update(const std::string& loginFile, const std::vector< Earned >& earned, bool playing,
            const std::string& presence, bool send) {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  if (!rt.loaded) {
    rt.loaded = true;
    rt.loginFile = loginFile;
    std::ifstream in(PortUtf8::FromUtf8(loginFile), std::ios::binary);
    const std::string text((std::istreambuf_iterator< char >(in)), std::istreambuf_iterator< char >());
    if (ParseLogin(text, rt.keptUser, rt.keptToken)) {
      rt.status.status = kStatus_Working;
      rt.status.user = rt.keptUser;
      rt.StartWorker();
    } else {
      rt.keptUser.clear();
      rt.keptToken.clear();
    }
  }
  const bool more = earned.size() > rt.earned.size();
  rt.lastUpdate = Clock::now();
  rt.earned = earned;
  rt.playing = playing;
  rt.presence = presence;
  rt.send = send;
  if (more) {
    rt.wake.notify_all();
  }
}

void Login(const std::string& user, const std::string& password) {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  if (rt.loginFile.empty() || user.empty() || password.empty()) {
    return;
  }
  rt.askLogin = true;
  rt.askUser = user;
  rt.askPassword = password;
  rt.status = {};
  rt.status.status = kStatus_Working;
  rt.StartWorker();
  rt.wake.notify_all();
}

void Logout() {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  rt.askLogout = true;
  rt.askLogin = false;
  Wipe(rt.askPassword);
  rt.wake.notify_all();
}

Status GetStatus() {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  return rt.status;
}

bool OnAccount(uint32_t id) {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  return rt.account.count(id) != 0;
}

bool SetNames(uint32_t id, Session::Names& out) {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  const auto it = rt.names.find(id);
  if (it == rt.names.end()) {
    return false;
  }
  out = it->second;
  return true;
}

std::string BadgeFile(uint32_t id) {
  Runtime& rt = GetRuntime();
  std::lock_guard< std::mutex > lock(rt.mutex);
  const auto it = rt.badges.find(id);
  return it != rt.badges.end() ? it->second : std::string();
}

} // namespace PortRetroAch
