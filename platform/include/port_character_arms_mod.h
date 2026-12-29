#pragma once

#include "port_model_variant.h"

#include <cstdint>

// The first-person arms of the character played (port_character_arms.h), for the game and the loader.
namespace PortArms {

// By the CMDL id of the character's body on Prime's cutscene skeleton.
constexpr uint32_t LeftId(uint32_t body) { return PortModelVariant::Id(body, 0x41524C); }     // "ARL"
constexpr uint32_t LeftSkinId(uint32_t body) { return PortModelVariant::Id(body, 0x41524B); } // "ARK"
// One of Prime's gun resources (a beam's ANCS, PortEchoesSuits::kGuns' model and skin).
constexpr uint32_t GunId(uint32_t id, uint32_t body) { return PortModelVariant::Id(id, int(body)); }
inline constexpr uint32_t kPistol = PortModelVariant::Id(0x19AE626C, 0x50534C); // "PSL", in the hand

// Prime's left arms by suit in PortPrime3Suits::kSuitNames' order.
inline constexpr struct {
  uint32_t cmdl, cskr;
} kLeftArms[] = {{0xBF05B77E, 0xD42A18A8}, {0x00A6EC53, 0x6B894385}, {0xCBFA3FF6, 0xA0D59020}, {0xD6FF0F4E, 0xBDD0A098}};

// The setting character_arms, from the next time the mods load.
void SetOn(bool on);
bool On();
// Whether the gun of a beam's ANCS is a character's whole forearm: the suit's arm is not drawn.
bool GunHasArm(uint32_t ancs);

} // namespace PortArms
