// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "port_custom_res.h"
namespace PortOffhandRepair {
struct Result {
  PortCustomRes::Resource model;
  size_t triangles = 0, loops = 0, wristBridges = 0, removedTriangles = 0, plugTriangles = 0;
};
// Topology-only patch: reuse existing rim corners, so skin weights/UVs remain valid.
// Optional wrist bridges connect existing hand/forearm rim vertices, retaining their skin weights,
// and a plug closes the inside of the forearm before the wrist (port_offhand_plug.h).
bool PatchElbowBoundaries(const std::vector< uint8_t >& model, Result& out,
                          bool bridgeWrist = false);
// Runtime entry additionally verifies original retail resource fingerprints.
bool Build(uint32_t id, const std::vector< uint8_t >& model, Result& out);
bool IsResource(uint32_t id);
const PortCustomRes::Resource* Find(uint32_t id, const PortCustomRes::DiscReader& read);
void Reset();
} // namespace PortOffhandRepair
