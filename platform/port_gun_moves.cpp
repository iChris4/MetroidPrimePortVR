// The moving parts of another game's first-person gun. See port_gun_moves.h.

#include "port_gun_moves.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr float kRest[12] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f};
// Prime's own are quicker than these at the missiles.
constexpr float kRates[PortGunMoves::kClips] = {1.f, 1.f, 1.f, 1.f, 2.2f, 2.2f, 2.2f};
constexpr float kBlend = 0.08f; // seconds from one clip to the next
constexpr float kCombo = 2.f;   // that a combo keeps it open
constexpr int kFromMissile = 5, kToMissile = 6, kMissile = 7; // NWeaponTypes::EGunAnimType
} // namespace

bool PortGunMoves::Parse(const std::vector<uint8_t>& data) {
  size_t at = 0;
  const auto word = [&]() -> uint32_t {
    uint32_t v = 0;
    if (at + 4 <= data.size()) {
      v = uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 | uint32_t(data[at + 2]) << 16 | uint32_t(data[at + 3]) << 24;
    }
    at += 4;
    return v;
  };
  *this = PortGunMoves();
  const uint32_t magic = word(), points = word(), normals = word(), parts = word();
  if (magic != kMagic || parts == 0 || parts > 256 || points > 65536 || normals > 65536 || at + points + normals > data.size()) {
    return false;
  }
  m_ofPoint.assign(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + points));
  at += points;
  m_ofNormal.assign(data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + normals));
  at += normals;
  for (auto& clip : m_clips) {
    const uint32_t frames = word();
    const size_t count = size_t(frames) * parts * 12;
    if (frames == 0 || frames > 1000 || at > data.size() || count * 4 > data.size() - at) {
      *this = PortGunMoves();
      return false;
    }
    clip.resize(count);
    for (float& v : clip) {
      const uint32_t bits = word();
      std::memcpy(&v, &bits, 4);
    }
  }
  const auto within = [parts](uint8_t part) { return part < parts; };
  if (!std::all_of(m_ofPoint.begin(), m_ofPoint.end(), within) || !std::all_of(m_ofNormal.begin(), m_ofNormal.end(), within)) {
    *this = PortGunMoves();
    return false;
  }
  m_parts = parts;
  Sample(m_now);
  return true;
}

void PortGunMoves::Play(int type, bool loop) {
  if (m_parts == 0) {
    return;
  }
  if (type == kMissile + 1) { // reloading a missile: open as it is
    return;
  }
  const bool open = m_clip >= kToMissile - 1;
  if (type == kFromMissile && !open) { // it never opened
    return;
  }
  m_close = 0.f;
  if (type == kMissile && open) { // one more: it stays open
    return;
  }
  const int clip = type >= 1 && type <= kClips ? type - 1 : -1;
  if (clip == -1 && m_clip == -1) {
    return;
  }
  if (clip == m_clip && loop && m_loop) {
    return;
  }
  m_from = m_now;
  m_blend = 0.f;
  m_clip = clip;
  m_loop = loop;
  m_frame = 0.f;
}

void PortGunMoves::PlayCombo() {
  Play(kMissile, false);
  m_close = kCombo;
}

void PortGunMoves::Sample(std::vector<float>& out) const {
  out.resize(m_parts * 12);
  const size_t frames = m_clip >= 0 ? m_clips[m_clip].size() / out.size() : 0;
  const size_t a = frames != 0 ? std::min(size_t(m_frame), frames - 1) : 0;
  const size_t b = frames != 0 ? (m_loop ? (a + 1) % frames : std::min(a + 1, frames - 1)) : 0;
  const float share = m_frame - float(a);
  for (size_t i = 0; i < out.size(); ++i) {
    float v = kRest[i % 12];
    if (frames != 0) {
      const float from = m_clips[m_clip][a * out.size() + i];
      v = from + (m_clips[m_clip][b * out.size() + i] - from) * std::clamp(share, 0.f, 1.f);
    }
    out[i] = m_blend < 1.f && m_from.size() == out.size() ? m_from[i] + (v - m_from[i]) * m_blend : v;
  }
}

void PortGunMoves::Update(float dt) {
  if (m_parts == 0) {
    return;
  }
  if (m_close > 0.f && (m_close -= dt) <= 0.f) {
    Play(kFromMissile, false);
  }
  m_blend = std::min(m_blend + dt / kBlend, 1.f);
  if (m_clip >= 0) {
    const float frames = float(m_clips[m_clip].size() / (m_parts * 12));
    m_frame += dt * kFrameRate * kRates[m_clip];
    m_frame = m_loop ? std::fmod(m_frame, frames) : std::min(m_frame, frames - 1.f);
  }
  std::vector<float> now;
  Sample(now);
  if (now != m_now) {
    m_now = std::move(now);
    m_changed = true;
  }
}

void PortGunMoves::Move(std::vector<float>& points, std::vector<float>& normals) const {
  const auto move = [this](std::vector<float>& values, const std::vector<uint8_t>& of, float place) {
    for (size_t i = 0; i < of.size() && i * 3 + 2 < values.size(); ++i) {
      const float* const m = &m_now[size_t(of[i]) * 12];
      const float v[3] = {values[i * 3], values[i * 3 + 1], values[i * 3 + 2]};
      for (size_t r = 0; r < 3; ++r) {
        values[i * 3 + r] = m[r * 4] * v[0] + m[r * 4 + 1] * v[1] + m[r * 4 + 2] * v[2] + m[r * 4 + 3] * place;
      }
    }
  };
  move(points, m_ofPoint, 1.f);
  move(normals, m_ofNormal, 0.f);
}
