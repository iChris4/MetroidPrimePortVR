#pragma once

#include <memory>
#include <vector>

class CModelData;

// A hunter's alternate form that does not roll, in the place of the Morph Ball: a model for each moment of
// its animations (PortHunters::FrameId).
class PortAltForm {
public:
  PortAltForm();
  ~PortAltForm();
  PortAltForm(const PortAltForm&) = delete;
  PortAltForm& operator=(const PortAltForm&) = delete;

  // `hunter` as PortHunters::BallOf gives it; one that rolls, or 0, for none.
  void Load(int hunter, float scale);
  // The model for now, going that fast in metres a second; null for none.
  const CModelData* Get(float speed);

private:
  int m_hunter = 0;
  float m_scale = 0.f, m_at[2] = {}, m_last = 0.f;
  std::vector<std::unique_ptr<CModelData>> m_sets[2];
};
