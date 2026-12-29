#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Metroid: Other M's characters as Prime's models: the "other-m" mod (port_other_m_mod.h). The game's
// models are NintendoWare's (BRRES with MDL0 and TEX0), in files with a number for a name, their bones
// named by body part. The output is the user's, made from their own disc; nothing of either game ships.
namespace PortOtherM {

struct Io {
  // A file of the Other M disc by its name.
  std::function<bool(const std::string& name, std::vector<uint8_t>& out)> file;
  // The unmodded Prime disc.
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> retail;
  std::function<bool(uint32_t id)> retailId;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
  std::function<void(const std::string& line)> log;
  std::function<bool()> cancelled;
  std::function<void(size_t done, size_t total)> progress;
};
// Converts and writes everything. False on any failure or cancellation, with the reason; the caller
// then discards what was written.
bool Import(const Io& io, size_t& characters, std::string& error);

} // namespace PortOtherM
