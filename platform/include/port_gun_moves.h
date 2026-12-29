#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

class CSkinnedModel;

// A first-person gun from another game whose own parts move: a hunter's opens for the missiles, kicks and
// works as it charges. Prime's animations have no joints for them, so an importer writes, beside the gun's
// CMDL, where each part is in every frame, and the gun is drawn with its vertices moved there.
class PortGunMoves {
public:
  static constexpr uint32_t kMagic = 0x31564D47; // "GMV1"
  static constexpr int kClips = 7;               // NWeaponTypes::EGunAnimType from kGAT_Shoot to kGAT_MissileShoot
  static constexpr float kFrameRate = 30.f;
  static std::string FileName(uint32_t cmdl) {
    char name[24];
    std::snprintf(name, sizeof(name), ".%08X.moves", cmdl);
    return name;
  }

  // The gun drawn from now on, by its CMDL; one without such a file does not move.
  void Load(uint32_t cmdl);
  // As its bytes: the magic, the counts of points, normals and parts, each point's and each normal's part,
  // then for each clip its frames and in them three rows of four for each part. Little endian.
  bool Parse(const std::vector<uint8_t>& data);
  bool Loaded() const { return m_parts != 0; }
  // One of NWeaponTypes::EGunAnimType.
  void Play(int type, bool loop);
  // A charge combo: opens as for a missile, and closes once the gun has nothing more to do for a while.
  void PlayCombo();
  void Update(float dt);
  // `points` and `normals` as they rest, moved.
  void Move(std::vector<float>& points, std::vector<float>& normals) const;
  // Has `model` drawn so; left as it is when nothing moves.
  void Apply(CSkinnedModel& model);

private:
  void Sample(std::vector<float>& out) const;

  uint32_t m_cmdl = 0;
  size_t m_parts = 0;
  std::vector<uint8_t> m_ofPoint, m_ofNormal;
  std::vector<float> m_clips[kClips]; // twelve numbers for each part of each frame
  int m_clip = -1;                    // -1 at rest
  bool m_loop = false;
  float m_close = 0.f; // seconds until it closes by itself, after a combo
  float m_frame = 0.f, m_blend = 1.f;
  std::vector<float> m_from, m_now; // the pose the clip took over from, and the one shown
  // What the GPU may still be reading is not written over.
  static constexpr int kBuffers = 4;
  std::vector<float> m_points[kBuffers], m_normals[kBuffers], m_restPoints, m_restNormals;
  int m_buffer = 0;
  bool m_told = false; // in the log, that it opened
  bool m_changed = true;
};
