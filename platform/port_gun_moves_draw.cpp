// PortGunMoves with the game: its file and the model it moves.

#include "port_gun_moves.h"

#include "port_log.h"
#include "port_mods.h"
#include "port_utf8_path.h"

#include "Kyoto/Animation/CSkinnedModel.hpp"
#include "Kyoto/Basics/CBasics.hpp"
#include "Kyoto/Graphics/CModel.hpp"

#include <fstream>
#include <iterator>

void PortGunMoves::Load(uint32_t cmdl) {
  std::vector<uint8_t> data;
  const std::string folder = cmdl != 0 ? PortMods::ResourceProvider(0x434D444C, cmdl) : std::string(); // 'CMDL'
  if (!folder.empty()) {
    std::ifstream in(PortUtf8::FromUtf8(folder) / FileName(cmdl), std::ios::binary);
    data.assign(std::istreambuf_iterator<char>(in), {});
  }
  if (!Parse(data) && !data.empty()) {
    PortLog::Write("mods: the moves of the gun %08X are not understood\n", cmdl);
  }
  m_cmdl = cmdl;
  if (m_parts != 0) {
    PortLog::Write("mods: the gun %08X moves, %zu parts\n", cmdl, m_parts);
  }
}

void PortGunMoves::Apply(CSkinnedModel& model) {
  if (m_parts == 0) {
    return;
  }
  if (m_restPoints.empty()) {
    // The model's own are big endian, and may be fewer than the skin says.
    const CCubeModel& cube = *model.GetModel()->GetCubeModel();
    const auto native = [](const void* from, size_t bytes, size_t count, std::vector<float>& to) {
      to.assign(count * 3, 0.f);
      for (size_t i = 0; i < std::min(to.size(), bytes / 4); ++i) {
        to[i] = CBasics::SwapBytes(static_cast<const float*>(from)[i]);
      }
    };
    if (cube.NormalVecs() != 1) {
      m_parts = 0;
      return;
    }
    const size_t count = std::max(size_t(model.GetNumPoints()), m_ofPoint.size());
    native(cube.GetPositions(), cube.GetModelInstance().GetVertexSize(), count, m_restPoints);
    native(cube.GetNormals(), cube.GetModelInstance().GetNormalSize(), std::max(count, m_ofNormal.size()), m_restNormals);
  }
  if (m_changed) {
    m_buffer = (m_buffer + 1) % kBuffers;
    m_points[m_buffer] = m_restPoints;
    m_normals[m_buffer] = m_restNormals;
    Move(m_points[m_buffer], m_normals[m_buffer]);
    m_changed = false;
    if (m_clip >= 5 && !m_told) {
      m_told = true;
      PortLog::Write("mods: the gun %08X opens for a missile\n", m_cmdl);
    }
  }
  model.PortSetShape(m_points[m_buffer].data(), m_normals[m_buffer].data());
}
