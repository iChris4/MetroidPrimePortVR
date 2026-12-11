// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "MetroidPrime/TGameTypes.hpp"
class CStateManager;
namespace PortVr {
// Independent hover targets. Neither reticle borrows the other hand's choice.
bool VrCombatHoverTarget(const CStateManager& mgr, TUniqueId& id) noexcept;
bool VrGrappleHoverTarget(const CStateManager& mgr, TUniqueId& id) noexcept;
}
