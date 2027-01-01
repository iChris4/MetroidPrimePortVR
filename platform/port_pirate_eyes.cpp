// The fire in the pirates' eyes. See port_pirate_eyes.h.

#include "port_pirate_eyes.h"

#include "port_characters_mod.h"
#include "port_log.h"
#include "port_mods.h"
#include "port_prime_pirates_mod.h"
#include "port_utf8_path.h"

#include "Kyoto/CResFactory.hpp"
#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Particles/CElementGen.hpp"
#include "Kyoto/SObjectTag.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"
#include "MetroidPrime/CModelData.hpp"

#include <fstream>

PortPirateEyes::PortPirateEyes() = default;
PortPirateEyes::~PortPirateEyes() = default;

void PortPirateEyes::Update(uint32_t cmdl, const CModelData* body, const CTransform4f& xf, float dt) {
  const uint32_t generation = uint32_t(PortMods::ResourceGeneration());
  if (cmdl != m_cmdl || generation != m_generation) {
    m_cmdl = cmdl;
    m_generation = generation;
    m_fire.reset();
    const uint32_t own = PortCharacters::ServedBody(cmdl);
    const std::string folder = own != 0 ? PortMods::ResourceProvider(0x434D444C, own) : std::string(); // 'CMDL'
    std::ifstream in;
    if (!folder.empty()) {
      in.open(PortUtf8::FromUtf8(folder) / PortPrimePirates::EyesFile(own));
    }
    uint32_t part = 0;
    int mode = 0;
    if (in >> std::hex >> part >> std::dec >> m_joint >> m_at[0] >> m_at[1] >> m_at[2] >> m_size >> mode &&
        gpResourceFactory->GetResourceTypeById(part) == 'PART') {
      m_whole = mode == 2;
      m_fire.reset(new CElementGen(gpSimplePool->GetObj(SObjectTag('PART', part)), CElementGen::kMOT_Normal,
                                   CElementGen::kOSF_One));
      PortLog::Write("port: fire in the eyes of body %08X at %s\n", own, m_joint.c_str());
    }
  }
  if (!m_fire || body == nullptr || !body->HasAnimation()) {
    return;
  }
  const CTransform4f joint = xf * body->GetScaledLocatorTransform(rstl::string_l(m_joint.c_str()));
  const CVector3f& scale = body->GetScale();
  const CVector3f at = joint * CVector3f(m_at[0] * scale.GetX(), m_at[1] * scale.GetY(), m_at[2] * scale.GetZ());
  const CTransform4f turn = joint.GetRotation();
  if (m_whole) {
    m_fire->SetGlobalOrientation(turn);
    m_fire->SetGlobalTranslation(at);
  } else {
    m_fire->SetOrientation(turn);
    m_fire->SetTranslation(at);
  }
  m_fire->SetGlobalScale(m_size * scale);
  m_fire->Update(dt);
}

void PortPirateEyes::Clear() {
  m_fire.reset();
  m_cmdl = 0;
}

void PortPirateEyes::Render(float alpha) const {
  if (m_fire && alpha > 0.f) {
    m_fire->SetModulationColor(CColor::White().WithAlphaOf(alpha));
    m_fire->Render();
  }
}

void PortPirateEyes::AddToRenderer() const {
  if (m_fire) {
    gpRender->AddParticleGen(*m_fire);
  }
}
