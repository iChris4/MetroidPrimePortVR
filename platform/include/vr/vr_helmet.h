// SPDX-License-Identifier: GPL-3.0-or-later
//
// PrimedGun: the full helmet view in the headset (VISOR HELMET, vr_visor_helmet_enabled): Samus's
// helmet carried on past the edges of the television's picture, all round the view, and held still
// against the head. A fixed frame round the view is a comfort help for motion sickness.
//
// The rest of the helmet is built from the game's own loaded models (vr/vr_helmet_shell.h) and drawn
// in their place, by their own widgets, with their own materials, lights and colours. A frame whose
// models are not the helmet's (a mod's) is drawn as it is, as on the flat screen.
//
// The same code in both PrimedGun forks, under each fork's own license line.

#pragma once

class CGuiFrame;
class CGuiModel;
class CModelFlags;

namespace PortVr {

// The headset shows the game with the helmet on: the helmet then takes no HUD lag, shake or bob, and
// keeps its place while a menu is open.
bool VrHelmetFull() noexcept;

// Round the helmet frame's draw (CInGameGuiManager::Draw): sets its stereo route, and puts the longer
// models in while the full view is on.
class VrHelmetDrawScope {
public:
    explicit VrHelmetDrawScope(const CGuiFrame* frame) noexcept;
    ~VrHelmetDrawScope();
    VrHelmetDrawScope(const VrHelmetDrawScope&) = delete;
    VrHelmetDrawScope& operator=(const VrHelmetDrawScope&) = delete;
};

// CGuiModel's draw of one pass: true when the widget's longer model was drawn in place of its own.
bool VrHelmetDrawModel(const CGuiModel* widget, const CModelFlags& flags) noexcept;
// From CGuiModel's destructor.
void VrHelmetForgetModel(const CGuiModel* widget) noexcept;

} // namespace PortVr
