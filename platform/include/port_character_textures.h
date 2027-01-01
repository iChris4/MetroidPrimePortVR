#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// HD textures for the imported characters, from a texture pack made for the game they are from (Dolphin's or a
// port's: tex1_<w>x<h>_[m_]<hash>_<format>.dds or .png). The imports keep each texture's texels, so a pack's
// names still find them: the files that match are copied to <user>/character_textures/<name>, which
// PortTextures loads under the user's own pack.
namespace PortCharacterTextures {
// XXH64, seed 0, as those names have it.
uint64_t Hash(const uint8_t* data, size_t size);
// Of a TXTR's first level; false for one that is cut short or has a palette.
bool HashTxtr(const std::vector<uint8_t>& txtr, uint64_t& hash, uint32_t& width, uint32_t& height);
// The parts of a pack's file name that matter; false for another file.
bool ParseName(std::string_view name, uint32_t& width, uint32_t& height, uint64_t& hash);

struct State {
  bool running = false, finished = false, ok = false;
  std::string name; // whose
  std::string message;
};
State Status();
// Matches the textures of every imported character mod against the pack in `folder` (UTF-8). One at a time.
bool Start(const std::string& name, const std::string& folder);
// The textures there are of a pack, as of the last Start or Remove.
size_t Installed(const std::string& name);
void Remove(const std::string& name);
// Where they are, with a separator behind; empty without a user folder.
std::string Folder();
} // namespace PortCharacterTextures
