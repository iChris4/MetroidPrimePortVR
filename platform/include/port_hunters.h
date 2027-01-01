#pragma once

#include "port_prime3_suits.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Metroid Prime Hunters' bounty hunters as Prime's models: the "hunters" mod (port_hunters_mod.h). The
// game's models are Nintendo DS display lists on a tree of nodes named as Prime's joints are. The output
// is the user's, made from their own copy; nothing of either game ships.
namespace PortHunters {

// The files of a .nds image by their path in lower case.
struct RomFile {
  std::string path;
  uint32_t offset = 0, size = 0;
};
// `read` gives bytes of the image. False when it is not one, or not Metroid Prime Hunters (`error`).
bool ListRom(const std::function<bool(uint64_t offset, uint8_t* out, size_t size)>& read, std::vector<RomFile>& out,
             std::string* error);

struct Io {
  // A file of the game's, by its path ("archives/Kanden.arc").
  std::function<bool(const std::string& path, std::vector<uint8_t>& out)> file;
  // The unmodded Prime disc.
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> retail;
  std::function<bool(uint32_t id)> retailId;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
  std::function<void(const std::string& line)> log;
  std::function<bool()> cancelled;
  std::function<void(size_t done, size_t total)> progress;
};
// `ball`, as large as Prime's and centred as it is, in place of each of Prime's balls: BallId and the like
// with `key` for the hunter.
bool WriteBalls(const Io& io, PortPrime3Suits::Model ball, int key, std::string* error);
// Converts and writes everything. False on any failure or cancellation, with the reason; the caller
// then discards what was written.
bool Import(const Io& io, size_t& hunters, std::string& error);

} // namespace PortHunters
