// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>
class CStateManager;
class CActorLights;
class CVector3f;
class CTransform4f;
namespace PortVr {
class OffhandArm {
public:
  OffhandArm();
  ~OffhandArm();
  void Update(CStateManager& mgr, float dt);
  void Render(const CStateManager& mgr, const CActorLights* lights,
              const CTransform4f* heldView = nullptr) const;
  bool Visible() const;
  bool IndexTip(CVector3f& world) const;
private:
  struct Impl;
  std::unique_ptr<Impl> state;
};
}
