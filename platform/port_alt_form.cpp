// The hunters' alternate forms as they move. See port_alt_form.h.

#include "port_alt_form.h"

#include "port_hunters_mod.h"

#include "Kyoto/CResFactory.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/SObjectTag.hpp"
#include "MetroidPrime/CModelData.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"

#include <algorithm>
#include <cmath>

PortAltForm::PortAltForm() = default;
PortAltForm::~PortAltForm() = default;

void PortAltForm::Load(int hunter, float scale) {
  if (hunter == 0 || PortHunters::Rolls(hunter)) {
    hunter = 0;
  }
  if (hunter == m_hunter && scale == m_scale) {
    return;
  }
  m_hunter = hunter;
  m_scale = scale;
  for (int set = 0; set < 2; ++set) {
    m_at[set] = 0.f;
    m_sets[set].clear();
    for (int frame = 0; hunter != 0 && frame < 4096; ++frame) {
      const CAssetId id = PortHunters::FrameId(hunter, set, frame);
      if (gpResourceFactory->GetResourceTypeById(id) != 'CMDL') {
        break;
      }
      m_sets[set].emplace_back(new CModelData(CStaticRes(id, CVector3f(scale, scale, scale))));
    }
  }
}

const CModelData* PortAltForm::Get(float speed) {
  if (m_sets[0].empty()) {
    return nullptr;
  }
  const float now = CGraphics::GetSecondsMod900();
  const float passed = std::clamp(now - m_last, 0.f, 0.1f);
  m_last = now;
  if (PortHunters::Spins(m_hunter)) { // opens its blades the faster it goes
    const float to = std::min(speed / 9.f, 1.f) * float(m_sets[0].size() - 1), most = passed * PortHunters::kFrameRate * 2.f;
    m_at[0] += std::clamp(to - m_at[0], -most, most);
    return m_sets[0][std::min(size_t(std::lround(m_at[0])), m_sets[0].size() - 1)].get();
  }
  const int set = speed > 0.8f && !m_sets[1].empty() ? 1 : 0;
  // What walks steps as far as it goes; Kanden's body waves by its speed too.
  const float rate = set == 1 ? std::clamp(speed / 9.f, 0.35f, 1.5f) : m_hunter == 1 ? std::clamp(speed / 9.f, 0.2f, 1.5f) : 1.f;
  const float count = float(m_sets[set].size());
  m_at[set] = std::fmod(m_at[set] + passed * PortHunters::kFrameRate * rate, count);
  return m_sets[set][std::min(size_t(m_at[set]), m_sets[set].size() - 1)].get();
}
