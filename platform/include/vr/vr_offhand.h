// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>
class CStateManager;
class CActorLights;
namespace PortVr {
class OffhandArm {
public:
  OffhandArm();
  ~OffhandArm();
  void Update(CStateManager& mgr, float dt);
  void Render(const CStateManager& mgr, const CActorLights* lights) const;
  bool Visible() const;
private:
  struct Impl;
  std::unique_ptr<Impl> state;
};
}
