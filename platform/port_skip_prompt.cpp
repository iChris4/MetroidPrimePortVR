// The cinematic skip's "Skip cutscene?" question (include/port_skip_prompt.h).
//
// The box is the scan visor's message frame, in a copy of its own: its text, visibility, camera and
// resized bracket never reach the one the scan visor draws. The Echoes port does the same with a
// general kit (its port_game_ui.cpp); this is that kit's scan box alone, for Prime 1's frame.
#include "port_skip_prompt.h"

#include "port_skip_prompt_math.h"
#include "vr/vr_view.h"

#include "GuiSys/CGuiCamera.hpp"
#include "GuiSys/CGuiFrame.hpp"
#include "GuiSys/CGuiModel.hpp"
#include "GuiSys/CGuiTextPane.hpp"
#include "GuiSys/CGuiWidgetDrawParms.hpp"
#include "Kyoto/Basics/CBasics.hpp"
#include "Kyoto/CResFactory.hpp"
#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Graphics/CCubeModel.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"
#include "MetroidPrime/Tweaks/CTweakGuiColors.hpp"

#include <SDL3/SDL_timer.h>
#include <aurora/gfx.h>
#include <dolphin/gx/GXAurora.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace PortSkipPrompt {
namespace {

using PortSkipPromptMath::Point;
using PortSkipPromptMath::Zones;

constexpr const char* kFrame = "FRME_ScanHudFlat";
constexpr const char* kText = "Skip cutscene?";
// Of the frame's own size.
constexpr float kScale = 0.75f;
// Space from the text to the bracket's outer edge, in frame units: across, above and below (the
// button's top half stands inside the bottom edge).
constexpr float kPadX = 1.35f;
constexpr float kPadTop = 1.05f;
constexpr float kPadBottom = 1.15f;
// From the picture's bottom edge to the button, in picture heights: over the letterbox, just above
// the edge. In the headset's immersive view there is no letterbox, and the edge is low: higher.
constexpr float kBottomMargin = 0.012f;
constexpr float kBottomMarginVr = 0.12f;

PortSkipPromptMath::Question sQuestion;

// Builds what the box's own pool asks for at once, never through the factory's load list: that list
// is keyed by id alone, and a resource the game was loading at the same moment would end up owned by
// both pools.
class OwnFactory : public IFactory {
public:
  rstl::auto_ptr< IObj > Build(const SObjectTag& tag, const CVParamTransfer& params) override {
    return gpResourceFactory->PortBuildNow(tag, params);
  }
  void BuildAsync(const SObjectTag& tag, const CVParamTransfer& params, IObj** target) override {
    *target = Build(tag, params).release();
  }
  void CancelBuild(const SObjectTag&) override {}
  bool CanBuild(const SObjectTag& tag) override { return gpResourceFactory->CanBuild(tag); }
  const SObjectTag* GetResourceIdByName(const char* name) const override {
    return gpResourceFactory->GetResourceIdByName(name);
  }
};

float ReadFloat(const void* words, uint i) {
  uint u;
  std::memcpy(&u, static_cast< const uint* >(words) + i, sizeof(u));
  u = CBasics::SwapBytes(u);
  float f;
  std::memcpy(&f, &u, sizeof(f));
  return f;
}

void WriteFloat(void* words, uint i, float f) {
  uint u;
  std::memcpy(&u, &f, sizeof(u));
  u = CBasics::SwapBytes(u);
  std::memcpy(static_cast< uint* >(words) + i, &u, sizeof(u));
}

CModel* ModelOf(CGuiModel* widget) {
  return widget != nullptr && widget->GetModel() ? widget->GetModel()->GetObject() : nullptr;
}

struct Box {
  OwnFactory factory;
  CSimplePool pool{factory};
  TToken< CGuiFrame > token;
  CGuiFrame* frame = nullptr;
  CGuiTextPane* text = nullptr;
  CGuiModel* bracket = nullptr;
  CGuiModel* ring = nullptr;
  CGuiModel* button = nullptr;
  float bottom = 0.f; // the button's lowest point, world z
  bool shaped = false;

  explicit Box(const SObjectTag& tag) : token(pool.GetObj(tag)) {
    token.Lock();
    frame = token.GetT();
    text = static_cast< CGuiTextPane* >(frame->FindWidget("textpane_message"));
    bracket = static_cast< CGuiModel* >(frame->FindWidget("model_textoutline"));
    ring = static_cast< CGuiModel* >(frame->FindWidget("model_ring"));
    button = static_cast< CGuiModel* >(frame->FindWidget("model_abutton"));
  }

  bool Complete() const {
    return text != nullptr && bracket != nullptr && ring != nullptr && button != nullptr &&
           frame->GetFrameCamera() != nullptr;
  }

  // Only the question's parts show, with its text in the scan message's colours.
  void Dress() {
    frame->FindWidget("kGSYS_HeadWidgetID")->SetVisibility(false, kTM_Children);
    for (CGuiWidget* part : {static_cast< CGuiWidget* >(text), static_cast< CGuiWidget* >(bracket),
                             static_cast< CGuiWidget* >(ring), static_cast< CGuiWidget* >(button)}) {
      part->SetIsVisible(true);
    }
    CGuiTextSupport& support = text->TextSupport();
    support.SetTypeWriteEffectOptions(false, 0.f, 1.f);
    support.SetFontColor(gpTweakGuiColors->GetHudMessageFill());
    support.SetOutlineColor(gpTweakGuiColors->GetHudMessageOutline());
    support.SetText(rstl::string_l(kText));
    CGuiCamera* camera = frame->GetFrameCamera();
    camera->SetAspectMatch(true, false);
    CGuiCamera::UCameraParms parms = camera->GetParms();
    parms.perspective.fov = 2.f * std::atan(HalfTan(parms) / kScale) * 180.f / 3.14159265f;
    camera->SetParms(parms);
  }

  static float HalfTan(const CGuiCamera::UCameraParms& parms) {
    return std::tan(0.5f * parms.perspective.fov * 3.14159265f / 180.f);
  }

  // Fits the bracket round the text; false until the text is laid out and the models' textures are
  // in (the frame itself reports loaded without its models: CGuiFrame::GetIsFinishedLoading).
  bool Shape() {
    if (!bracket->GetIsFinishedLoading() || !ring->GetIsFinishedLoading() ||
        !button->GetIsFinishedLoading() || !text->TextSupport().GetIsTextSupportFinishedLoading()) {
      return false;
    }
    const rstl::pair< CVector2i, CVector2i >& ink = text->TextSupport().GetBounds();
    CModel* model = ModelOf(bracket);
    CModel* ringModel = ModelOf(ring);
    if (model == nullptr || ringModel == nullptr || ink.second.GetX() <= ink.first.GetX()) {
      return false;
    }
    const CTransform4f toWorld = text->PortTextModel();
    const CVector3f low = toWorld * CVector3f(static_cast< float >(ink.first.GetX()), 0.f,
                                              -static_cast< float >(ink.second.GetY()));
    const CVector3f high = toWorld * CVector3f(static_cast< float >(ink.second.GetX()), 0.f,
                                               -static_cast< float >(ink.first.GetY()));
    const CAABox ringBox = ringModel->GetBoundingBox().GetTransformedAABox(ring->GetWorldTransform());
    const float notch = 0.55f * (ringBox.GetMaxPoint().GetX() - ringBox.GetMinPoint().GetX());

    // The vertices the bracket draws: a model pads its array with zeros, outside its bounds.
    const CCubeModel& cube = *model->GetCubeModel();
    void* positions = const_cast< void* >(cube.GetPositions());
    const uint count = cube.GetModelInstance().GetVertexSize() / (3 * sizeof(float));
    const CAABox& bounds = model->GetBoundingBox();
    std::vector< uint > drawn;
    std::vector< Point > points;
    for (uint i = 0; i < count; ++i) {
      const Point p{ReadFloat(positions, i * 3), ReadFloat(positions, i * 3 + 2)};
      if (p.z >= bounds.GetMinPoint().GetZ() - 0.01f && p.z <= bounds.GetMaxPoint().GetZ() + 0.01f) {
        drawn.push_back(i);
        points.push_back(p);
      }
    }
    const Zones zones = PortSkipPromptMath::ZonesOf(points, notch);
    if (!zones.valid) {
      std::fprintf(stderr, "[skipprompt] the bracket has no shape to resize\n");
      return true; // drawn at the frame's own size
    }
    const float textHeight = high.GetZ() - low.GetZ();
    const float halfWidth = PortSkipPromptMath::HalfWidth(
        zones, 0.5f * (high.GetX() - low.GetX()) + kPadX);
    const float height =
        PortSkipPromptMath::Height(zones, textHeight + kPadTop + kPadBottom);
    for (size_t i = 0; i < drawn.size(); ++i) {
      const Point p = PortSkipPromptMath::Reshape(points[i], zones, halfWidth, height);
      WriteFloat(positions, drawn[i] * 3, p.x);
      WriteFloat(positions, drawn[i] * 3 + 2, p.z);
    }
    // The text inside it, the spare height shared out above and below.
    const CVector3f origin = bracket->GetWorldTransform().GetTranslation();
    const float spare = height - (textHeight + kPadTop + kPadBottom);
    text->MoveInWorld(CVector3f(origin.GetX() - 0.5f * (low.GetX() + high.GetX()), 0.f,
                                origin.GetZ() + zones.bottom + kPadBottom + 0.5f * spare - low.GetZ()));
    bottom = ringBox.GetMinPoint().GetZ();
    return true;
  }

  // The camera moves so the button stands `margin` picture heights above the picture's bottom edge.
  void Place(float margin) {
    CGuiCamera* camera = frame->GetFrameCamera();
    const CVector3f at = camera->GetLocalPosition();
    const float depth = ring->GetWorldTransform().GetTranslation().GetY() - at.GetY();
    const float halfHeight = depth * HalfTan(camera->GetParms());
    camera->SetLocalPosition(CVector3f(at.GetX(), at.GetY(), bottom + halfHeight * (1.f - 2.f * margin)));
  }
};

// Never freed: at exit its models would go after the renderer that holds their textures.
Box* sBox = nullptr;
bool sTried = false;

bool Usable() { return sBox != nullptr && sBox->Complete(); }

} // namespace

void Load() {
  if (sTried || gpResourceFactory == nullptr) {
    return;
  }
  sTried = true;
  const SObjectTag* tag = gpResourceFactory->GetResourceIdByName(kFrame);
  if (tag != nullptr) {
    sBox = new Box(*tag);
  }
  if (Usable()) {
    sBox->Dress();
  } else {
    std::fprintf(stderr, "[skipprompt] no box from %s: one press skips a cutscene\n", kFrame);
  }
}

bool Press() { return !Usable() || sQuestion.Press(SDL_GetTicksNS()); }

void Dismiss() { sQuestion.Dismiss(); }

bool Shown() { return sQuestion.Shown(SDL_GetTicksNS()); }

void Draw() {
  const float alpha = sQuestion.Alpha(SDL_GetTicksNS());
  if (alpha <= 0.f || !Usable()) {
    return;
  }
  if (!sBox->shaped && !(sBox->shaped = sBox->Shape())) {
    return;
  }
  // PortVr: in the headset's immersive view it stands on the message boxes' screen: held where the
  // head faced when it came up (CInGameGuiManager::PortVrRefreshPausedScreens), or floating. Its
  // depth window is the nearest there is: the world was drawn this frame.
  const bool immersive = PortVr::VrImmersive();
  sBox->Place(immersive ? kBottomMarginVr : kBottomMargin);
  const float depthNear = CGraphics::GetDepthNear();
  const float depthFar = CGraphics::GetDepthFar();
  if (immersive) {
    AuroraSetStereoDrawRoute(PortVr::VrFloatingHud() ? AURORA_STEREO_ROUTE_FLOATING_HUD
                                                     : AURORA_STEREO_ROUTE_ANCHORED_SCREEN);
  }
  CGraphics::SetDepthRange(0.f, 0.f);
  sBox->frame->Draw(CGuiWidgetDrawParms(alpha, CVector3f::Zero()));
  CGraphics::SetDepthRange(depthNear, depthFar);
  if (immersive) {
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
  }
}

} // namespace PortSkipPrompt
