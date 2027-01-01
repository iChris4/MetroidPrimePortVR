// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun's Calibration tab (DolphinQt/MainWindow.cpp ConnectStack):
// in-headset display, culling, HUD, targeting and the arm cannon's offsets,
// with PrimedGun's two arm presets.

#include "tabs.h"

#include "settings_model.h"
#include "tab_context.h"
#include "widgets.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace PrimedGunLauncher {
namespace {

void ResetKeys(TabContext& ctx, std::initializer_list<const char*> keys) {
  for (const char* key : keys) {
    ctx.model.ResetToDefault(key);
  }
  ctx.RefreshAll();
  ctx.Edited();
}

// The HUD offsets are four non-negative keys; PrimedGun shows each axis as one
// signed slider.
void AddHudAxis(TabContext& ctx, QVBoxLayout* layout, const QString& label, const char* positive,
                const char* negative) {
  ctx.FloatWith(
      layout, label, -2.0, 2.0, 0.05,
      [&ctx, positive, negative] { return ctx.model.Float(positive) - ctx.model.Float(negative); },
      [&ctx, positive, negative](float v) {
        ctx.model.SetFloat(positive, std::max(v, 0.0f));
        ctx.model.SetFloat(negative, std::max(-v, 0.0f));
      },
      positive);
}

} // namespace

void BuildCalibrationTab(TabContext& ctx, QTabWidget* tabs) {
  QVBoxLayout* layout = ctx.MakeScrollTab(tabs, QObject::tr("Calibration"));
  layout->addWidget(ctx.Section(QObject::tr("In-headset Display")));
  ctx.Check(layout, QObject::tr("In-headset overlays"), "vr_vr_overlays_enabled");
  ctx.Check(layout, QObject::tr("Show height prompt"), "vr_height_prompt_enabled");
  ctx.Check(layout, QObject::tr("Show cutscenes on cinema screen"), "vr_cinematic_screen_enabled");
  ctx.Check(layout, QObject::tr("Show Morph Ball on cinema screen"), "vr_morph_ball_screen_enabled");
  ctx.Check(layout, QObject::tr("X-ray visor blur"), "vr_xray_blur_enabled", {},
            QObject::tr("Turn off for a sharp X-ray image in VR. Keeps stereo depth and X-ray colours."));
  ctx.Check(layout, QObject::tr("Detach VR menu from hand"), "vr_vr_menu_floating");
  ctx.Check(layout, QObject::tr("Detach game menu and map from view"),
            "vr_game_menu_screen_enabled");
  ctx.Check(layout, QObject::tr("Keep message boxes in view"), "vr_message_box_immersive", {},
            QObject::tr("Item pickup and save messages stay over the blurred world in the "
                        "headset; off, they show on the cinema screen"));
  ctx.Check(layout, QObject::tr("Floating HUD"), "vr_floating_hud", {},
            QObject::tr("The morph ball HUD and message boxes ease toward the headset; off, they "
                        "stay fixed"));
  ctx.Check(layout, QObject::tr("Enable visor helmet"), "vr_visor_helmet_enabled", {},
            QObject::tr("Draws Samus's helmet all round the headset's view, which can help against "
                        "motion sickness, at the pause menu's Helmet Opacity; off, the headset "
                        "shows no helmet"));
  ctx.Float(layout, QObject::tr("Helmet distance"), "vr_visor_helmet_distance")
      ->setToolTip(QObject::tr("As the HUD distance: at equal values the helmet and the HUD are "
                               "equally far. A nearer helmet stands in front of the arm cannon"));
  ctx.Float(layout, QObject::tr("Helmet size"), "vr_visor_helmet_size")
      ->setToolTip(QObject::tr("As the HUD size; a larger helmet leaves more of the view open"));
  ctx.Check(layout, QObject::tr("Show floor position marker"), "vr_position_marker_enabled");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Culling")));
  ctx.Check(layout, QObject::tr("Enable frustum culling"), "vr_frustum_culling_enabled");
  ctx.Float(layout, QObject::tr("Culling cone"), "vr_frustum_culling_degrees");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("HUD")));
  auto* resetHud = new QPushButton(QObject::tr("Reset HUD"));
  ctx.Float(layout, QObject::tr("HUD distance"), "vr_metroid_hud_distance");
  ctx.Float(layout, QObject::tr("HUD size"), "vr_metroid_hud_size");
  AddHudAxis(ctx, layout, QObject::tr("HUD vertical"), "vr_metroid_hud_offset_up",
             "vr_metroid_hud_offset_down");
  AddHudAxis(ctx, layout, QObject::tr("HUD horizontal"), "vr_metroid_hud_offset_right",
             "vr_metroid_hud_offset_left");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Targeting")));
  auto* resetTargeting = new QPushButton(QObject::tr("Reset Targeting"));
  ctx.Float(layout, QObject::tr("Target distance"), "vr_gun_targeting_distance");
  ctx.Float(layout, QObject::tr("Target radius"), "vr_gun_targeting_radius");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Cannon Calibration")));
  ctx.Combo(layout, QObject::tr("Suit appearance"), "vr_suit_appearance",
            {{QObject::tr("Automatic"), QStringLiteral("8")},
             {QObject::tr("Power"), QStringLiteral("0")},
             {QObject::tr("Varia"), QStringLiteral("1")},
             {QObject::tr("Gravity"), QStringLiteral("2")},
             {QObject::tr("Phazon"), QStringLiteral("3")},
             {QObject::tr("Fusion Power"), QStringLiteral("4")},
             {QObject::tr("Fusion Varia"), QStringLiteral("5")},
             {QObject::tr("Fusion Gravity"), QStringLiteral("6")},
             {QObject::tr("Fusion Phazon"), QStringLiteral("7")}});
  ctx.Float(layout, QObject::tr("Arm / cannon size (1.00 = 100%)"), "vr_arm_cannon_scale");
  auto* resetCalibration = new QPushButton(QObject::tr("Reset Cannon Calibration"));
  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Cannon Position")));
  ctx.Float(layout, QObject::tr("Left / right"), "vr_model_offset_x");
  ctx.Float(layout, QObject::tr("Forward / back"), "vr_model_offset_y");
  ctx.Float(layout, QObject::tr("Up / down"), "vr_model_offset_z");
  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Cannon Rotation")));
  ctx.Float(layout, QObject::tr("Pitch offset"), "vr_rot_offset_x");
  ctx.Float(layout, QObject::tr("Yaw offset"), "vr_rot_offset_y");
  ctx.Float(layout, QObject::tr("Roll offset"), "vr_rot_offset_z");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Cannon Presets")));
  auto* presetRow = new QHBoxLayout;
  auto* defaultPreset = new QPushButton;
  auto* samusPreset = new QPushButton;
  defaultPreset->setIcon(QIcon(QStringLiteral(":/default_arm.png")));
  defaultPreset->setIconSize(QSize(120, 90));
  defaultPreset->setToolTip(QObject::tr("Traditional preset"));
  samusPreset->setIcon(QIcon(QStringLiteral(":/samus_arm.png")));
  samusPreset->setIconSize(QSize(120, 90));
  samusPreset->setToolTip(QObject::tr("Samus cannon preset"));
  presetRow->addWidget(defaultPreset);
  presetRow->addWidget(samusPreset);
  presetRow->addStretch();
  layout->addLayout(presetRow);
  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Off-hand Calibration")));
  ctx.Float(layout, QObject::tr("Left / right"), "vr_offhand_offset_x");
  ctx.Float(layout, QObject::tr("Forward / back"), "vr_offhand_offset_y");
  ctx.Float(layout, QObject::tr("Up / down"), "vr_offhand_offset_z");
  ctx.Float(layout, QObject::tr("Pitch"), "vr_offhand_pitch");
  ctx.Float(layout, QObject::tr("Yaw"), "vr_offhand_yaw");
  ctx.Float(layout, QObject::tr("Roll"), "vr_offhand_roll");
  ctx.Float(layout, QObject::tr("Shoulder up / down"), "vr_offhand_shoulder_up");

  ctx.Separator(layout);
  layout->addWidget(ctx.Section(QObject::tr("Reset to Defaults")));
  layout->addWidget(resetHud);
  layout->addWidget(resetTargeting);
  layout->addWidget(resetCalibration);
  auto* resetOffhand = new QPushButton(QObject::tr("Reset Off-hand Calibration"));
  layout->addWidget(resetOffhand);
  QObject::connect(resetOffhand, &QPushButton::clicked, resetOffhand, [&ctx] {
    ResetKeys(ctx, {"vr_offhand_offset_x", "vr_offhand_offset_y", "vr_offhand_offset_z",
                    "vr_offhand_pitch", "vr_offhand_yaw", "vr_offhand_roll",
                    "vr_offhand_shoulder_up"});
  });
  layout->addStretch();

  QObject::connect(resetHud, &QPushButton::clicked, resetHud, [&ctx] {
    ResetKeys(ctx, {"vr_metroid_hud_distance", "vr_metroid_hud_size", "vr_metroid_hud_offset_up",
                    "vr_metroid_hud_offset_down", "vr_metroid_hud_offset_left",
                    "vr_metroid_hud_offset_right"});
  });
  QObject::connect(resetTargeting, &QPushButton::clicked, resetTargeting, [&ctx] {
    ResetKeys(ctx, {"vr_gun_targeting_enabled", "vr_gun_targeting_distance",
                    "vr_gun_targeting_radius", "vr_visor_helmet_enabled",
                    "vr_visor_helmet_distance", "vr_visor_helmet_size"});
  });
  const auto resetOffsets = [&ctx] {
    ResetKeys(ctx, {"vr_arm_cannon_scale", "vr_model_offset_x", "vr_model_offset_y", "vr_model_offset_z",
                    "vr_rot_offset_x", "vr_rot_offset_y", "vr_rot_offset_z"});
  };
  QObject::connect(resetCalibration, &QPushButton::clicked, resetCalibration, resetOffsets);
  QObject::connect(defaultPreset, &QPushButton::clicked, defaultPreset, resetOffsets);
  QObject::connect(samusPreset, &QPushButton::clicked, samusPreset, [&ctx] {
    // PrimedGun's Samus arm (platform/vr/vr_settings.cpp ApplyVrSamusArmPreset).
    ctx.model.SetFloat("vr_model_offset_x", 0.0f);
    ctx.model.SetFloat("vr_model_offset_y", -0.30f);
    ctx.model.SetFloat("vr_model_offset_z", 0.0f);
    ctx.model.SetFloat("vr_rot_offset_x", 0.0f);
    ctx.model.SetFloat("vr_rot_offset_y", 20.0f);
    ctx.model.SetFloat("vr_rot_offset_z", -90.0f);
    ctx.RefreshAll();
    ctx.Edited();
  });
}

} // namespace PrimedGunLauncher
