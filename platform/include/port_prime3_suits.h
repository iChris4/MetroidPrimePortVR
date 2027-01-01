#pragma once

// Samus's suits from Metroid Prime 3: Corruption, from the user's own Wii disc (or the MP3 folder of
// Metroid Prime Trilogy), in place of Prime's, written as the "prime3-suits" mod.
//
// Corruption's Samus has Prime's joints by name and nearly their places, so a body converts as
// Echoes' does (port_echoes_suits.h): each weight moves to the Prime joint of its name, or its
// nearest ancestor's, and each vertex by what lies between the two joints' places. What differs is
// the files: 64-bit ids, version 5 CMDLs whose materials are lists of passes, and skins that name
// each vertex's weights in the display list. Passes are written as the TEV stages of Prime's own suits.
//
// Everything comes and goes through Io, so the same code runs in the game
// (port_prime3_suits_import.cpp) and in the tests. Nothing of either game ships.

#include "port_echoes_suits.h"
#include "port_prime3_suits_mod.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace PortPrime3Suits {

// A Corruption PAK: a header, then named sections (STRG the names, RSHD the table, DATA).
struct Resource {
  uint32_t type = 0;
  uint64_t id = 0;
  bool compressed = false;
  uint64_t offset = 0; // in the file
  uint32_t size = 0;
};
// False when more of the file's start is needed (`needed`: how much; 0 when it isn't such a PAK).
bool ParsePak(const uint8_t* data, size_t size, std::vector<Resource>& out, size_t& needed);
// A compressed resource ("CMPD": blocks of Echoes' LZO segments, or stored).
bool Decompress(const uint8_t* data, size_t size, std::vector<uint8_t>& out, std::string* error);

// The passes of a material this uses, each a texture id (0: none).
struct Material {
  uint64_t color = 0;      // CLR
  uint64_t glow = 0;       // INCA
  uint64_t mask = 0;       // RFLV, how much it reflects
  uint64_t reflection = 0; // RFLD
  uint64_t cutout = 0;     // TRAN: how see-through it is, black for not at all
  int opacity = 255;       // OPAC
};

// A model in plain arrays: each display list vertex by position, normal and UV.
struct Vertex {
  uint32_t position = 0, normal = 0, uv = 0;
  int group = -1; // of the skin; -1 in an unskinned model
};
struct Surface {
  uint32_t material = 0;
  float centre[3] = {};
  std::vector<std::pair<uint8_t, std::vector<Vertex>>> primitives; // GX primitive, its vertices
};
struct Weight {
  uint32_t joint = 0;
  float weight = 0.f;
};
struct Model {
  std::vector<std::vector<Material>> sets;
  std::vector<float> positions, normals, uvs; // 3, 3, 2 each
  std::vector<Surface> surfaces;
  std::vector<std::vector<Weight>> groups;
};
// `skin` empty: the model is unskinned.
bool ParseModel(const std::vector<uint8_t>& cmdl, const std::vector<uint8_t>& skin, Model& out, std::string* error);

// `model` on Prime's skeleton: vertices moved, weights renamed. With `own`, the body keeps its
// proportions, its arms and legs only turned to Prime's, and `own` is Prime's skeleton with the joints
// where the body has them: the one to pose it on (PortDreadSamus::Skeleton). Without `legs` those keep
// the way they stand: legs that bend otherwise than hers.
bool Reskin(Model& model, const std::vector<PortEchoesSuits::EchoesJoint>& from,
            const std::vector<std::vector<float>>& fromHeads, const PortDread::PrimeSkeleton& to,
            PortDread::PrimeSkeleton* own, std::string* error, bool legs = true);
// The places of a CINF's joints, in PortEchoesSuits::ParseCinf's order.
bool ParseHeads(const std::vector<uint8_t>& cinf, std::vector<std::vector<float>>& out);

// `model` as a Prime CMDL and, when it is skinned, its CSKR. `texture` gives each texture its Prime id.
bool Write(const Model& model, const std::function<uint32_t(uint64_t id)>& texture, PortEchoesSuits::PrimeCmdl& cmdl,
           std::vector<uint8_t>& cskr, std::string* error);

// A texture `color` (CMPR, as all of Samus's are) with the black of `cutout` solid and its white
// clear, as RGB5A3. False when either is another format.
bool Cutout(const std::vector<uint8_t>& color, const std::vector<uint8_t>& cutout, std::vector<uint8_t>& out);

// Echoes' Space Pirates, as bodies of the echoes-suits mod (PortEchoesSuits::kForms, from 3 on), and
// the Prime disc's, as the prime-pirates mod (PortPrimePirates), each on a skeleton of its own.
bool ImportPirates(const PortEchoesSuits::Io& io, size_t& converted, std::string& error);
bool ImportPrimePirates(const PortEchoesSuits::Io& io, size_t& converted, std::string& error);

struct Io {
  std::function<bool(uint32_t type, uint64_t id, std::vector<uint8_t>& out)> prime3;
  // The unmodded Prime disc.
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> retail;
  std::function<bool(uint32_t id)> retailId;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
  std::function<void(const std::string& line)> log;
  std::function<bool()> cancelled;
  std::function<void(size_t done, size_t total)> progress;
};
struct Result {
  size_t characters = 0, bodies = 0, arms = 0, balls = 0, guns = 0, textures = 0;
};
// Converts and writes everything. False on any failure or cancellation, with the reason; the caller
// then discards what was written.
bool Import(const Io& io, Result& result, std::string& error);

// Zero Suit Samus with Other M's pistol, under PistolId of her ids, for the loader to serve while both mods
// are there (port_mods.cpp). Made after either import, with files of the prime3-suits and other-m mods as
// they are then; does nothing without one of them. False on failure.
struct PistolIo {
  std::function<bool(const std::string& name, std::vector<uint8_t>& out)> prime3, otherM;
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> retail;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
};
bool WithOtherMPistol(const PistolIo& io, std::string& error);

} // namespace PortPrime3Suits
