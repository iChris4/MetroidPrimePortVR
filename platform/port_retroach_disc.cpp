// The RetroAchievements hash of the disc being played, by rcheevos' own rc_hash.
#include "port_disc_verify.h"
#include "port_retroach.h"

#include "rc_consoles.h"
#include "rc_hash.h"

#include <cstdio>

namespace PortRetroAch {
namespace {

struct File {
  void* disc = nullptr;
  int64_t at = 0;
};

// `path` is any kind of image nod reads; rc_hash sees the plain disc inside.
void* Open(const char* path) {
  void* disc = PortDiscVerify::OpenDisc(path);
  return disc != nullptr ? new File{disc, 0} : nullptr;
}
void Seek(void* handle, int64_t offset, int origin) {
  File& file = *static_cast< File* >(handle);
  // rc_hash_gamecube only seeks from the start.
  file.at = origin == SEEK_SET ? offset : origin == SEEK_CUR ? file.at + offset : 0;
}
int64_t Tell(void* handle) { return static_cast< File* >(handle)->at; }
size_t Read(void* handle, void* buffer, size_t size) {
  File& file = *static_cast< File* >(handle);
  const size_t got = PortDiscVerify::ReadDisc(file.disc, file.at, buffer, size);
  file.at += static_cast< int64_t >(got);
  return got;
}
void Close(void* handle) {
  File* file = static_cast< File* >(handle);
  PortDiscVerify::CloseDisc(file->disc);
  delete file;
}

} // namespace

std::string DiscHash() {
  const std::string path = PortDiscVerify::ImagePath();
  if (path.empty()) {
    return {};
  }
  rc_hash_iterator_t iterator;
  rc_hash_initialize_iterator(&iterator, path.c_str(), nullptr, 0);
  iterator.callbacks.filereader = {Open, Seek, Tell, Read, Close};
  char hash[33] = {};
  const bool ok = rc_hash_generate(hash, RC_CONSOLE_GAMECUBE, &iterator) != 0;
  rc_hash_destroy_iterator(&iterator);
  return ok ? hash : "";
}

} // namespace PortRetroAch
