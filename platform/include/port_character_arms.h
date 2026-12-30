#pragma once

#include "port_dread_reskin.h"
#include "port_echoes_suits.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// The first-person arms of the bodies the Prime 3, Echoes and Prime pirate imports write: cut from
// the body itself, on Prime's cutscene skeleton (CINF 19C53902).
namespace PortCharacterArms {

// The body as written: CMDL with float normals, its CSKR and Prime's skeleton with the joints where
// the body has them.
struct Body {
  PortEchoesSuits::PrimeCmdl cmdl;
  std::vector<uint8_t> cskr;
  PortDread::PrimeSkeleton own;
};
struct Io {
  std::function<bool(uint32_t type, uint32_t id, std::vector<uint8_t>& out)> retail;
  std::function<bool(const std::string& name, const std::vector<uint8_t>& data)> write;
  // A texture of the body by the id its materials have.
  std::function<bool(uint32_t id, std::vector<uint8_t>& out)> picture;
  // Optional: a pistol for kGun_Pistol and AttachPistol in place of the port's own, unskinned, from the
  // middle of the hand that holds it with the barrel along +Y and its top up; false for none.
  std::function<bool(PortEchoesSuits::PrimeCmdl& out)> pistol;
  std::function<void(PortEchoesSuits::PrimeCmdl& arm)> left; // for lights coloured as drawn: a last change to both arms
  bool ownLights = false; // the gun's are left as the body's for the Power Beam
};
enum Gun {
  kGun_Own,    // its right forearm, with the weapon that is part of it
  kGun_Level,  // the same, its barrel along the arm already
  kGun_Pistol, // the same arm holding the port's own sidearm
  kGun_None,   // the left arm alone
};
// Writes the left arm (PortArms::LeftId and the like) and the gun of `body`, whose CMDL id is `bodyId`.
bool WriteArms(const Io& io, uint32_t bodyId, const Body& body, Gun gun, std::string* error);

// `part`, unskinned and in place, as part of `body` on its right forearm; `muzzle` is where the body's
// GUN_LCTR goes. Its CINF is to be written from `own` afterwards.
bool Attach(Body& body, PortEchoesSuits::PrimeCmdl part, const float (&muzzle)[3], std::string* error);
// The sidearm in the closed right hand of `body`, likewise.
bool AttachPistol(const Io& io, Body& body, std::string* error);
// Leaves out what `body` has past `from` metres of its right elbow, inside what it wears there.
bool Trim(Body& body, float from, std::string* error);
// What `other` has on its right forearm and `body`, the same in shape, does not: its weapon.
bool Graft(Body& body, const Body& other, std::string* error);

// `model`, with float normals, and its skin the other way round: left for right, each joint in `others`
// for the one given.
bool Mirror(PortEchoesSuits::PrimeCmdl& model, std::vector<uint8_t>& cskr, const std::map<uint32_t, uint32_t>& others,
            std::string* error);

// `gun` with a material set for each beam: the textures that glow, and with `blue` the blue of the
// others, in the beam's colour (Power, Ice, Wave, Plasma, Phazon).
bool BeamSets(const Io& io, PortEchoesSuits::PrimeCmdl& gun, bool blue, std::string* error);

// Prime's gun ANCS `ancs` with its solid gun on the CMDL and CSKR given.
bool PatchGun(std::vector<uint8_t>& ancs, uint32_t cmdl, uint32_t cskr, std::string* error);

// Each block's end colours of a CMPR texture through `change`. False for another format.
bool Recolour(std::vector<uint8_t>& texture, const std::function<void(float (&rgb)[3])>& change);

} // namespace PortCharacterArms
