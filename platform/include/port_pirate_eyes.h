#pragma once

#include <memory>
#include <string>

class CElementGen;
class CModelData;
class CTransform4f;

// The fire in the eyes of Prime's pirates (PortPrimePirates::EyesFile) on a body of Samus' that is one of them.
class PortPirateEyes {
public:
  PortPirateEyes();
  ~PortPirateEyes();
  // `cmdl` is the body's (PortDreadSamus::CutsceneBody and the like), 0 for none; `body` stands at `xf`.
  void Update(uint32_t cmdl, const CModelData* body, const CTransform4f& xf, float dt);
  void Clear();
  void Render(float alpha) const; // at once
  // With what the renderer sorts, while the body is drawn.
  void AddToRenderer() const;

private:
  uint32_t m_cmdl = 0, m_generation = 0;
  std::unique_ptr<CElementGen> m_fire;
  std::string m_joint;
  float m_at[3] = {};
  float m_size = 1.f;
  bool m_whole = false;
};
