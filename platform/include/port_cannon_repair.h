// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "port_custom_res.h"
namespace PortCannonRepair {
constexpr uint32_t kModel = 0x19ae626c, kSkin = 0x7281cdba, kSkeleton = 0x46ed31e0;
constexpr uint32_t kHologramModel = 0xe6f4defc, kHologramSkin = 0x8ddb712a;
constexpr uint32_t kHandModel = 0x0ef58656, kHandSkin = 0x65da2980, kHandSkeleton = 0xaab7487e;
struct Result {
  PortCustomRes::Resource model, skin;
  size_t triangles = 0, seamVertices = 0;
  // Suit arms only: the slits closed on the underside, and the open fronts closed.
  size_t closedSlits = 0, closedFronts = 0;
};
// Built from the user's disc: clip the good -X side, reflect it, weld the seam and remap bones.
// Fingerprints exclude replacement models/skins/skeletons. No game geometry is bundled.
bool Build(const std::vector< uint8_t >& model, const std::vector< uint8_t >& skin,
           const std::vector< uint8_t >& skeleton, Result& result);
// Rigid suit arms retain their original animated elbow-locator attachment.
bool BuildArm(uint32_t id, const std::vector< uint8_t >& model, Result& result);
// Shorten the internal right-hand/forearm drawn in X-ray and beam changes.
// Keeps the hand and forward forearm, with original animation bone assignments.
bool BuildHand(const std::vector<uint8_t>& model, const std::vector<uint8_t>& skin,
               const std::vector<uint8_t>& skeleton, Result& result);
// The beam change's hologram of the cannon (one for every beam) without the forearm behind it, which
// the suit arm above is. Its skin stays as it is.
bool BuildHologram(const std::vector< uint8_t >& model, const std::vector< uint8_t >& skin, Result& result);
bool IsResource(uint32_t id);
const PortCustomRes::Resource* Find(uint32_t id, const PortCustomRes::DiscReader& read);
void Reset();
} // namespace PortCannonRepair
