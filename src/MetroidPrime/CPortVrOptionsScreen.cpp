#include "MetroidPrime/CPortVrOptionsScreen.hpp"

#ifdef TARGET_PC
#include "MetroidPrime/CPortHelmetDoll.hpp"

#include "GuiSys/CGuiFrame.hpp"
#include "GuiSys/CGuiSliderGroup.hpp"
#include "GuiSys/CGuiTableGroup.hpp"
#include "GuiSys/CGuiTextPane.hpp"
#include "Kyoto/Audio/CSfxManager.hpp"
#include "Kyoto/Basics/CBasics.hpp"
#include "Kyoto/Input/CFinalInput.hpp"
#include "Kyoto/Text/CStringTable.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/Tweaks/CTweakGuiColors.hpp"
#include "MetroidPrime/Tweaks/CTweakPlayerRes.hpp"

#include "port_debug.h"
#include "port_pointer_menu.h"
#include "rstl/math.hpp"
#include "vr/openxr_integration.h"
#include "vr/vr_options.h"

namespace {
using namespace PortVr;

const float kSettleTime = 0.6f;

VrMenu::View MenuView() {
  VrMenu::View view;
#if defined(__ANDROID__)
  view.standalone = true;
#endif
  return view;
}

VrOptions::List PageOptions(int page) {
  return VrOptions::Options(page, MenuView().standalone);
}

rstl::wstring Wide(const std::string& text) {
  std::wstring wide(text.begin(), text.end());
  return rstl::wstring(wide.c_str()); // a copy: wstring_l only points at a literal
}

// A sentence with the A button in it, as the pause menu shows the button.
std::string WithButton(std::string help) {
  const size_t at = help.find("{A}");
  if (at != std::string::npos) {
    help.replace(at, 3, CBasics::Stringize("&image=%8.8X;", gpTweakPlayerRes->x94_aButton[0]));
  }
  return help;
}

void Sound(ushort id) {
  CSfxManager::SfxStart(id, 0x7f, 0x40, false, CSfxManager::kMedPriority, false,
                        CSfxManager::kAllAreas);
}

int InventorySuit(const CPlayerState& state) {
  return state.GetCurrentSuitRaw() + (state.GetIsFusionEnabled() ? 4 : 0);
}
} // namespace

CPortVrOptionsScreen::CPortVrOptionsScreen(const CStateManager& mgr, CGuiFrame& frame,
                                           const CStringTable& pauseStrg)
: CPauseScreenBase(mgr, frame, pauseStrg)
, mHelmet(new CPortHelmetDoll(InventorySuit(*mgr.GetPlayerState())))
, mSettings(new PortVrSettings(GetVrSettings())) {}

CPortVrOptionsScreen::~CPortVrOptionsScreen() {
  ApplyPending();
  CSfxManager::SfxStop(mSliderSfx);
  // The next screen in this frame has the game's slider and rows again.
  x18c_slidergroup_slider->PortSetStepped(false);
  PortResetTitles();
  PortDebug::SaveSettingsNow();
}

bool CPortVrOptionsScreen::Offered() { return OpenXRIsRunning(); }

const wchar_t* CPortVrOptionsScreen::Name() { return L"VR OPTIONS"; }

int CPortVrOptionsScreen::Page() const { return x70_tablegroup_leftlog->GetUserSelection(); }

const VrOptions::Option* CPortVrOptionsScreen::Selected() const {
  const VrOptions::List list = PageOptions(Page());
  return x1c_rightSel < int(list.count) ? list.options[x1c_rightSel] : nullptr;
}

uint CPortVrOptionsScreen::GetRightTableCount() const {
  return uint(PageOptions(Page()).count) + 1; // and Restore Defaults
}

void CPortVrOptionsScreen::VActivate() {
  for (int i = 0; i < xa8_textpane_categories.size(); ++i) {
    xa8_textpane_categories[i]->TextSupport().SetText(Wide(VrOptions::kPages[i].title));
  }
  x178_textpane_title->TextSupport().SetText(rstl::wstring_l(L"[ VR Options ]"));
  x174_textpane_body->TextSupport().SetJustification(kJustification_Center);
  x18c_slidergroup_slider->PortSetStepped(true);
  x18c_slidergroup_slider->SetSelectionChangedCallback(
      TFunctor2FromMethod< CPortVrOptionsScreen, CGuiSliderGroup* const, const float >::Make(
          *this, &CPortVrOptionsScreen::OnSliderChanged));
  x190_tablegroup_double->SetMenuSelectionChangeCallback(
      TFunctor2FromMethod< CPortVrOptionsScreen, CGuiTableGroup* const, const int >::Make(
          *this, &CPortVrOptionsScreen::OnChoiceChanged));
  x194_tablegroup_triple->SetMenuSelectionChangeCallback(
      TFunctor2FromMethod< CPortVrOptionsScreen, CGuiTableGroup* const, const int >::Make(
          *this, &CPortVrOptionsScreen::OnChoiceChanged));
}

void CPortVrOptionsScreen::Update(float dt, CRandom16& rand, CArchitectureQueue& queue) {
  CPauseScreenBase::Update(dt, rand, queue);
  const bool sliding = x18c_slidergroup_slider->GetState() != CGuiSliderGroup::kS_None;
  if (bool(mSliderSfx) != sliding) {
    if (sliding) {
      mSliderSfx = CSfxManager::SfxStart(0x5ab, 0x7f, 0x40, false, CSfxManager::kMedPriority, false,
                                         CSfxManager::kAllAreas);
    } else {
      CSfxManager::SfxStop(mSliderSfx);
      mSliderSfx.Clear();
    }
  }
  if (mPending) {
    mPendingTime += dt;
    if (mPendingTime >= kSettleTime) {
      ApplyPending();
    }
  } else if (mInOption && !(GetVrSettings() == *mSettings)) {
    ShowOption();
  }
  mOptionAlpha = mInOption ? rstl::min_val(1.f, mOptionAlpha + 4.f * dt)
                           : rstl::max_val(0.f, mOptionAlpha - 4.f * dt);
  if (mOptionAlpha == 0.f) {
    HideWidgets();
    x174_textpane_body->SetIsVisible(false);
  }
  const CColor color =
      gpTweakGuiColors->GetPauseItemAmberColor().WithAlphaModulatedBy(mOptionAlpha);
  x18c_slidergroup_slider->SetColor(color);
  x190_tablegroup_double->SetColor(color);
  x194_tablegroup_triple->SetColor(color);
  x174_textpane_body->SetColor(CColor::White().WithAlphaOf(mOptionAlpha));
  mHelmet->Update(dt);
}

void CPortVrOptionsScreen::Touch() {
  CPauseScreenBase::Touch();
  mHelmet->Touch();
}

void CPortVrOptionsScreen::Draw(float transInterp, float totalAlpha, float yOff) const {
  CPauseScreenBase::Draw(transInterp, totalAlpha, yOff);
  mHelmet->Draw(transInterp * (1.f - mOptionAlpha));
}

void CPortVrOptionsScreen::ProcessInput(const CFinalInput& input) {
  CPauseScreenBase::ProcessInput(input);
  // The press that opened the page is no press on its first row.
  if (x10_mode == kM_RightTable && input.PA() && !x198_25_handledInput) {
    Press();
  }
}

void CPortVrOptionsScreen::PortPointerInput(CFinalInput& input) {
  // The slider and value rows set the option; the rest is the shared tables.
  if (!PortPointerMenu::Slider(x18c_slidergroup_slider)) {
    PortPointerMenu::Table(x190_tablegroup_double, false, false);
    PortPointerMenu::Table(x194_tablegroup_triple, false, false);
  }
  CPauseScreenBase::PortPointerInput(input);
}

void CPortVrOptionsScreen::UpdateRightTable() {
  CPauseScreenBase::UpdateRightTable();
  UpdateTitles();
}

void CPortVrOptionsScreen::RightTableSelectionChanged(int oldSel, int newSel) {
  ApplyPending();
  UpdateTitles();
  ShowOption();
}

void CPortVrOptionsScreen::ChangedMode(EMode oldMode) {
  if (x10_mode == kM_LeftTable) {
    // Going back to the left table resets the scroll position.
    ApplyPending();
    UpdateTitles();
  }
  mInOption = x10_mode == kM_RightTable;
  if (mInOption) {
    x174_textpane_body->SetIsVisible(true);
    ShowOption();
  }
}

void CPortVrOptionsScreen::UpdateTitles() {
  const VrOptions::List list = PageOptions(Page());
  for (int i = 0; i < xd8_textpane_titles.size(); ++i) {
    const int row = x18_firstViewRightSel + i;
    CGuiTextSupport& title = xd8_textpane_titles[i]->TextSupport();
    if (row < int(list.count)) {
      title.SetText(Wide(list.options[row]->title));
    } else {
      title.SetText(row == int(list.count) ? rstl::wstring(xc_pauseStrg.GetString(35))
                                           : rstl::wstring_l(L""));
    }
  }
  PortRingTitles();
}

void CPortVrOptionsScreen::HideWidgets() {
  x18c_slidergroup_slider->SetIsActive(false);
  x18c_slidergroup_slider->SetVisibility(false, kTM_Children);
  x190_tablegroup_double->SetIsVisible(false);
  x190_tablegroup_double->SetIsActive(false);
  x194_tablegroup_triple->SetIsActive(false);
  x194_tablegroup_triple->SetIsVisible(false);
}

void CPortVrOptionsScreen::ShowOption() {
  HideWidgets();
  *mSettings = GetVrSettings();
  mShown = Selected();
  const int row = x1c_rightSel - x18_firstViewRightSel;
  if (mShown != nullptr && mShown->kind != VrOptions::Kind::Action) {
    const VrOptions::Level level = VrOptions::LevelOf(*mShown, *mSettings, MenuView());
    const CVector3f offset(0.f, 0.f, x38_highlightPitch * row);
    if (level.last <= 2 && mShown->kind == VrOptions::Kind::Choice) {
      CGuiTableGroup* table = level.last == 1 ? x190_tablegroup_double : x194_tablegroup_triple;
      for (int i = 0; i <= level.last; ++i) {
        static_cast< CGuiTextPane* >(table->GetWorkerWidget(i))
            ->TextSupport()
            .SetText(Wide(mShown->names[i]));
      }
      table->SetUserSelection(level.at);
      table->SetIsVisible(true);
      table->SetIsActive(true);
      UpdateSideTable(table);
      table->SetLocalPosition((level.last == 1 ? x48_tableDoubleStart : x54_tableTripleStart) +
                              offset);
    } else {
      x18c_slidergroup_slider->SetIsActive(true);
      x18c_slidergroup_slider->SetVisibility(true, kTM_Children);
      // Its ends read 00 and 100, which few of these are; the value is in the text.
      for (const char* end : {"model_00", "model_100"}) {
        if (CGuiWidget* widget = x8_frame.FindWidget(end)) {
          widget->SetIsVisible(false);
        }
      }
      x18c_slidergroup_slider->SetMinVal(0.f);
      x18c_slidergroup_slider->SetMaxVal(float(level.last));
      x18c_slidergroup_slider->SetIncrement(1.f);
      x18c_slidergroup_slider->SetCurVal(float(level.at));
      x18c_slidergroup_slider->SetLocalPosition(x3c_sliderStart + offset);
    }
  }
  ShowText();
}

// The value a slider stands for, then the option's sentence: under it, or over it on the last rows.
void CPortVrOptionsScreen::ShowText() {
  std::string text;
  if (mShown == nullptr) {
    text = WithButton(VrOptions::kRestoreHelp);
  } else if (mShown->kind == VrOptions::Kind::Action) {
    text = WithButton(mShown->help);
  } else {
    const VrMenu::View view = MenuView();
    PortVrSettings settings = *mSettings;
    const VrOptions::Level level = VrOptions::LevelOf(*mShown, settings, view);
    if (mPending) {
      VrOptions::Move(*mShown, settings, view, *mPending - level.at);
    }
    if (level.last > 2 || mShown->kind == VrOptions::Kind::Number) {
      text = VrOptions::ValueText(*mShown, settings, view) + "\n\n";
    }
    text += mShown->help;
  }
  const bool above = x1c_rightSel - x18_firstViewRightSel > 2;
  CGuiTextSupport& body = x174_textpane_body->TextSupport();
  body.SetVerticalJustification(above ? kVerticalJustification_Top
                                      : kVerticalJustification_Bottom);
  body.SetText(Wide(text));
}

void CPortVrOptionsScreen::OnSliderChanged(CGuiSliderGroup* caller, float value) {
  if (x10_mode == kM_RightTable) {
    SetPosition(int(caller->GetCurVal() + 0.5f));
  }
}

void CPortVrOptionsScreen::OnChoiceChanged(CGuiTableGroup* caller, int oldSel) {
  if (x10_mode == kM_RightTable) {
    SetPosition(caller->GetUserSelection());
    UpdateSideTable(caller);
    Sound(0x59d);
  }
}

void CPortVrOptionsScreen::SetPosition(int position) {
  if (mShown == nullptr) {
    return;
  }
  mPending = position;
  mPendingTime = 0.f;
  if (!mShown->settles) {
    ApplyPending();
  }
  ShowText();
}

void CPortVrOptionsScreen::ApplyPending() {
  if (mPending && mShown != nullptr) {
    const VrMenu::View view = MenuView();
    PortVrSettings settings = GetVrSettings();
    VrOptions::Move(*mShown, settings, view,
                    *mPending - VrOptions::LevelOf(*mShown, settings, view).at);
    Store(settings);
  }
  mPending.reset();
}

void CPortVrOptionsScreen::Store(const PortVrSettings& settings) {
  SetVrSettings(settings);
  *mSettings = GetVrSettings();
}

void CPortVrOptionsScreen::Press() {
  if (mShown == nullptr) {
    PortVrSettings settings = GetVrSettings();
    VrOptions::Restore(Page(), MenuView().standalone, settings);
    Store(settings);
    Sound(0x598);
  } else if (mShown->kind == VrOptions::Kind::Action) {
    if (mShown->action == VrOptions::Do::CalibrateHeight) {
      OpenXRRequestHeightCalibration();
    } else if (mShown->action == VrOptions::Do::Recenter) {
      OpenXRRequestRecenter();
    }
    Sound(0x598);
  }
}
#endif
