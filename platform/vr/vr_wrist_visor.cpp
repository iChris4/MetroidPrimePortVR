// SPDX-License-Identifier: GPL-3.0-or-later
#include "vr/vr_wrist_visor.h"
#include "vr/vr_view.h"
#include "vr/vr_pad.h"
#include "vr/vr_settings.h"
#include "GuiSys/CGuiModel.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Math/CQuaternion.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/Cameras/CCameraManager.hpp"
#include "MetroidPrime/Cameras/CGameCamera.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CPlayerGun.hpp"
#include "Kyoto/Graphics/CGX.hpp"
#include "Kyoto/Math/CRelAngle.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/Tweaks/CTweakGuiColors.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include "port_log.h"
#ifdef MP_ENABLE_SMOKE_DRIVER
#include "port_env.h"
#endif

namespace PortVr {
namespace {
// Retain HUD assets; registered widget pointers are cleared by CGuiModel destruction.
TCachedToken<CModel>* s_models[2][4]{};
CGuiModel* s_widgets[2][4]{};
}
void VrWristCaptureModels(CGuiModel* const* icons, CGuiModel* const* frames) noexcept {
    for (int layer = 0; layer < 2; ++layer) {
        auto* const* widgets = layer == 0 ? icons : frames;
        for (int i = 0; i < 4; ++i) {
            if (!widgets[i] || !widgets[i]->GetModel().valid()) continue;
            s_widgets[layer][i] = widgets[i];
            auto& source = const_cast<TCachedToken<CModel>&>(*widgets[i]->GetModel());
            if (!source.TryCache()) continue;
            auto*& dest = s_models[layer][i];
            if (!dest) dest = new TCachedToken<CModel>(source);
            else if (dest->GetObject() != source.GetObject()) *dest = source;
        }
    }
}
void VrWristForgetModel(const CGuiModel* widget) noexcept {
    for (auto& layer : s_widgets) for (auto*& current : layer)
        if (current == widget) current = nullptr;
}
namespace {
CTransform4f s_panel = CTransform4f::Identity();
screen_math::Pose s_follow;
bool s_panelValid = false, s_panelReported = false;
float s_units = 1.f;
std::chrono::steady_clock::time_point s_followTime;
void FlatStates() {
    CGraphics::DisableAllLights();
    CGX::SetNumTexGens(0);
    CGX::SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    CGraphics::SetTevOp(kTS_Stage0, CGraphics::kEnvPassthru);
    CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_And, kAF_Always, 0);
    CGraphics::SetBlendMode(kBM_Blend, kBF_SrcAlpha, kBF_InvSrcAlpha, kLO_Clear);
    CGraphics::SetDepthWriteMode(true, kE_LEqual, false);
}
// Use real thin quads for outlines and glyphs. Screen-expanded GX lines inherit
// HUD line state and are unsafe for this close world-space stereo overlay.
void DrawButton(const CTransform4f& xf, bool hover, bool owned, int slot) {
    CGraphics::SetModelMatrix(xf);
    FlatStates();
    CGraphics::StreamBegin(kP_Triangles);
    const auto quad = [](float x0,float z0,float x1,float z1,float y) {
        const CVector3f a(x0,y,z0), b(x1,y,z0), c(x1,y,z1), d(x0,y,z1);
        for (const auto& v : {a,b,c,a,c,d}) CGraphics::StreamVertex(v);
    };
    const auto segment = [](const CVector3f& a,const CVector3f& b,float width) {
        const auto delta = b-a;
        const float length = std::sqrt(delta.GetX()*delta.GetX()+delta.GetZ()*delta.GetZ());
        if (length < .00001f) return;
        const CVector3f side(-delta.GetZ()*width/length,0.f,delta.GetX()*width/length);
        for (const auto& v : {a-side,b-side,b+side,a-side,b+side,a+side}) CGraphics::StreamVertex(v);
    };
    // Visor CMDLs contain a dark foreground texture, whereas these two glyphs
    // are geometry. Use the HUD's dark outline colour rather than its bright
    // material multiplier (which would make the untextured glyphs white).
    const auto tint = gpTweakGuiColors->GetVisorMenuTextOutline();
    CGraphics::StreamColor(tint.WithAlphaModulatedBy(owned ? 1.f:.22f));
    if (slot==QuickPanel::MapSlot) {
        const CVector3f map[] = {CVector3f(-.020f,-.002f,-.018f),CVector3f(-.007f,-.002f,-.012f),
            CVector3f(.007f,-.002f,-.018f),CVector3f(.020f,-.002f,-.012f),
            CVector3f(.020f,-.002f,.018f),CVector3f(.007f,-.002f,.012f),
            CVector3f(-.007f,-.002f,.018f),CVector3f(-.020f,-.002f,.012f)};
        for (int i=0;i<8;++i) segment(map[i],map[(i+1)%8],.0008f);
        segment(map[1],map[6],.0008f); segment(map[2],map[5],.0008f);
    } else if (slot==QuickPanel::PauseSlot) {
        quad(-.016f,-.020f,-.009f,.020f,-.002f);
        quad(.009f,-.020f,.016f,.020f,-.002f);
    }
    CGraphics::StreamEnd();
}
}
bool VrLateScanViewmodels(const CStateManager& mgr) noexcept {
    bool enabled = VrImmersive();
#ifdef MP_ENABLE_SMOKE_DRIVER
    enabled = enabled || port::EnvFlag("MP_SMOKE_QUICK_PANEL") || port::EnvFlag("MP_SMOKE_OFFHAND");
#endif
    return enabled && mgr.GetPlayer() && mgr.GetPlayerState() && mgr.GetCameraManager() &&
        !mgr.GetCameraManager()->IsInCinematicCamera() && !mgr.GetInMapScreen() &&
        mgr.GetPlayer()->GetDeathTime()==0.f &&
        mgr.GetPlayer()->GetCameraState()==CPlayer::kCS_FirstPerson &&
        mgr.GetPlayer()->GetMorphballTransitionState()==CPlayer::kMS_Unmorphed &&
        mgr.GetPlayerState()->GetActiveVisor(mgr)==CPlayerState::kPV_Scan;
}
bool VrQuickPanelUpdate(const CStateManager& mgr, bool open) noexcept {
    const auto snapshot = OpenXRGetInputSnapshot();
    screen_math::Pose head{snapshot.head_pose.position, snapshot.head_pose.orientation};
    if (!open || !VrImmersive() || !snapshot.runtime_active || !snapshot.head_pose.valid ||
        !mgr.GetPlayer() || !mgr.GetCameraManager() || !screen_math::NormalizePose(head)) {
        s_panelValid = false;
        s_panelReported = false;
        return false;
    }
    const auto now = std::chrono::steady_clock::now();
    const float dt = s_panelValid ? std::clamp(std::chrono::duration<float>(now-s_followTime).count(),0.f,.1f) : 0.f;
    s_followTime = now;
    if (!s_panelValid) s_follow = head;
    else {
        const float t = 1.f - std::exp(-dt / .15f);
        float dot = 0.f;
        for (int i=0;i<4;++i) dot += s_follow.orientation[i]*head.orientation[i];
        for (int i=0;i<3;++i) s_follow.position[i] += t*(head.position[i]-s_follow.position[i]);
        for (int i=0;i<4;++i) s_follow.orientation[i] += t*((dot<0.f ? -1.f:1.f)*head.orientation[i]-s_follow.orientation[i]);
        screen_math::NormalizePose(s_follow);
    }
    auto tracking = CQuaternion(s_follow.orientation[3],s_follow.orientation[0],
        s_follow.orientation[1],s_follow.orientation[2]).BuildTransform4f();
    tracking.SetTranslation(CVector3f(s_follow.position[0],s_follow.position[1],s_follow.position[2]));
    const auto camera = mgr.GetCameraManager()->GetSimulationCameraTransform(mgr);
    s_panel = VrTrackingToWorldTransform(*mgr.GetPlayer(),camera) * tracking *
        CTransform4f::Translate(0.f,-.08f,-.5f) *
        CTransform4f::RotateX(CRelAngle::FromDegrees(-90.f));
    // TrackingToWorld carries the world scale. Store a rigid panel frame so its
    // inverse and hit distances agree at every world scale (including Quest).
    s_units = s_panel.GetRight().Magnitude();
    if (!(s_units > .0001f)) { s_panelValid = false; return false; }
    s_panel = s_panel * CTransform4f::Scale(1.f/s_units);
    s_panelValid = true;
    return true;
}
int VrQuickPanelHover(const CStateManager& mgr) noexcept {
    if (!s_panelValid || !mgr.GetPlayer() || !mgr.GetPlayer()->GetPlayerGun()) return -1;
    CVector3f tip = CVector3f::Zero();
    if (!mgr.GetPlayer()->GetPlayerGun()->PortOffhandIndexTip(tip)) {
        // Also usable with the visible off-hand disabled: estimate an extended
        // index tip from its grip pose. Never fall back from a lost tracked arm.
        if (GetVrSettings().offhand_arm) return -1;
        const auto snapshot = OpenXRGetInputSnapshot();
        const auto& hand = snapshot.controllers[GetVrSettings().use_right_hand ? 0 : 1];
        screen_math::Pose pose{hand.grip_pose.position,hand.grip_pose.orientation};
        if (!hand.connected || !hand.grip_pose.valid || !screen_math::NormalizePose(pose)) return -1;
        const auto offset = screen_math::Rotate(pose.orientation,{0.f,.025f,-.085f});
        const auto camera = mgr.GetCameraManager()->GetSimulationCameraTransform(mgr);
        tip = VrTrackingToWorldTransform(*mgr.GetPlayer(),camera) *
            CVector3f(pose.position[0]+offset[0],pose.position[1]+offset[1],pose.position[2]+offset[2]);
    }
    const auto local = s_panel.GetQuickInverse() * tip;
    const float units = s_units;
    if (units <= 0.f) return -1;
    return QuickPanel::Hover({local.GetX()/units,local.GetY()/units,local.GetZ()/units});
}
void VrWristVisorDraw(const CStateManager& mgr) noexcept {
    auto state = GetVrPadState();
    bool synthetic = false;
#ifdef MP_ENABLE_SMOKE_DRIVER
    synthetic = port::EnvFlag("MP_SMOKE_QUICK_PANEL");
    if (synthetic && mgr.GetPlayer() && mgr.GetCameraManager()) {
        s_units = GetVrSettings().world_scale;
        s_panel = mgr.GetCameraManager()->GetSimulationCameraTransform(mgr) *
            CTransform4f::Translate(0.f,.5f*s_units,-.08f*s_units);
        s_panelValid = state.wrist_visible = true;
        state.wrist_owned = 15;
        state.wrist_hover = 4;
    }
#endif
    if ((!VrImmersive() && !synthetic) || !s_panelValid || !state.wrist_visible ||
        !mgr.GetPlayer() || !mgr.GetCameraManager()) return;
    const float units = s_units;
    const auto oldModel = CGraphics::GetModelMatrix();
    const auto oldView = CGraphics::GetViewMatrix();
    const auto oldProjection = CGraphics::GetProjectionState();
    const float oldNear = CGraphics::GetDepthNear(), oldFar = CGraphics::GetDepthFar();
    // The hands use the gun interval [1/32,1/8]. Draw behind their depth,
    // never in the HUD interval, so neither visor icons nor glyphs cover them.
    CGraphics::SetDepthRange(1.f/8.f,1.f);
    const auto& gameCamera = mgr.GetCameraManager()->GetCurrentCamera(mgr);
#ifdef MP_ENABLE_SMOKE_DRIVER
    static bool logged = false;
    if (synthetic && !logged) {
        const auto rel = mgr.GetCameraManager()->GetSimulationCameraTransform(mgr).GetQuickInverse()*s_panel;
        std::fprintf(stderr,"[quick-panel] fov %.3f aspect %.3f near %.3f units %.3f relative %.3f %.3f %.3f\n",gameCamera.GetRenderFov(),gameCamera.GetAspectRatio(),gameCamera.GetNearClipDistance(),units,rel.Get03(),rel.Get13(),rel.Get23());
        logged=true;
    }
#endif
    CGraphics::SetPerspective(gameCamera.GetRenderFov(),gameCamera.GetAspectRatio(),
        gameCamera.GetNearClipDistance(),gameCamera.GetFarClipDistance());
    CGraphics::SetViewPointMatrix(VrRoomScaleCameraTransform(
        mgr.GetCameraManager()->GetSimulationCameraTransform(mgr)));
    if (!s_panelReported) {
        const auto relative = CGraphics::GetViewMatrix().GetQuickInverse()*s_panel;
        PortLog::Write("[quick-panel] drawing: units %.3f, camera-relative centre %.3f %.3f %.3f, hover %d\n",
            units,relative.Get03(),relative.Get13(),relative.Get23(),state.wrist_hover);
        s_panelReported = true;
    }
    CGraphics::SetFog(kRFM_None,0.f,1.f,CColor::Black());
    CGraphics::SetCullMode(kCM_None);
    for (int i=0;i<6;++i) {
        const bool owned = i>=4 || (state.wrist_owned & (1u<<WristVisor::VisorForSlot[i]));
        const auto& center = QuickPanel::Centers[i];
        const auto button = s_panel * CTransform4f::Translate(center[0]*units,0.f,center[2]*units);
        if (i>=4) DrawButton(button*CTransform4f::Scale(units),state.wrist_hover==i,owned,i);
        const int visor = i<4 ? WristVisor::VisorForSlot[i] : 0;
        // The same unflattened frame and icon models as the old wristband.
        // Map and Pause share its frame, with distinct raised glyphs inside.
        for (int layer=1;layer>=0;--layer) {
            if (i>=4 && layer==0) continue;
            auto* widget = s_widgets[layer][visor];
            auto* token = s_models[layer][visor];
            if (!widget || !token || !token->TryCache()) continue;
            auto* model = token->GetObject();
            if (!model || !model->IsLoaded(0)) continue;
            const auto& bounds = model->GetBoundingBox();
            const auto size = bounds.GetMaxPoint()-bounds.GetMinPoint();
            const float extent = std::max(size.GetX(),size.GetZ());
            if (extent<.00001f) continue;
            const auto middle = (bounds.GetMinPoint()+bounds.GetMaxPoint())*.5f;
            const float scale = (layer==0 ? .044f:.066f)*units/extent*
                (state.wrist_hover==i ? 1.12f:1.f);
            widget->DrawWrist(button*CTransform4f::Translate(0.f,layer==0 ? -.002f*units:0.f,0.f)*
                CTransform4f::Scale(scale)*CTransform4f::Translate(-middle),owned ? 1.f:.22f,true);
        }
    }
    CGraphics::SetModelMatrix(oldModel);
    CGraphics::SetViewPointMatrix(oldView);
    CGraphics::SetProjectionState(oldProjection);
    CGraphics::SetDepthRange(oldNear,oldFar);
    CGraphics::SetDepthWriteMode(true,kE_LEqual,true);
    CGraphics::SetCullMode(kCM_Front);
}
} // namespace PortVr
