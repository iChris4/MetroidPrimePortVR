#include "MetroidPrime/ScriptObjects/CScriptControllerAction.hpp"

#include "MetroidPrime/CStateManager.hpp"

#ifdef TARGET_PC
#include "vr/vr_pad.h"

#include "MetroidPrime/Player/CPlayerState.hpp"

// PortVr: the VR controllers' quick scan and quick panel change the visor without the D-pad press
// the frigate's scan tutorial and the Thermal Visor's room wait for. While they have the pad, a
// visor counts as its button from the moment it shows until it is fully up. Not from the start of
// the change: letting go of a quick scan ends the scan and starts the change in one update, and a
// relay that ends a tutorial after a scan needs the next one.
static bool PortVisorPicked(const ControlMapper::ECommands command, const CStateManager& mgr) {
  CPlayerState::EPlayerVisor visor;
  switch (command) {
  case ControlMapper::kC_NoVisor:
    visor = CPlayerState::kPV_Combat;
    break;
  case ControlMapper::kC_XrayVisor:
    visor = CPlayerState::kPV_XRay;
    break;
  case ControlMapper::kC_EnviroVisor:
    visor = CPlayerState::kPV_Scan;
    break;
  case ControlMapper::kC_ThermoVisor:
    visor = CPlayerState::kPV_Thermal;
    break;
  default:
    return false;
  }
  const CPlayerState& state = *mgr.GetPlayerState();
  return PortVr::VrPadOwnsPort0() && state.GetIsVisorTransitioning() &&
         state.GetTransitioningVisor() == visor && state.GetCurrentVisor() == visor;
}
#endif

CScriptControllerAction::CScriptControllerAction(TUniqueId uid, const rstl::string& name,
                                                 const CEntityInfo& info, const bool active,
                                                 const ECommands command,
                                                 const bool mapScreenResponse, const uint w1,
                                                 const bool deactivateOnClose)
: CEntity(uid, info, active, name)
, x34_command(command)
, x38_mapScreenSubaction(w1)
, x3c_24_mapScreenResponse(mapScreenResponse)
, x3c_25_deactivateOnClose(deactivateOnClose)
, x3c_26_pressed(false) {}

ENTITY_ACCEPT_IMPL(CScriptControllerAction)

void CScriptControllerAction::Think(float dt, CStateManager& stateMgr) {
  bool oldPressed = x3c_26_pressed;
  if (x3c_24_mapScreenResponse) {
    switch (x38_mapScreenSubaction) {
    case 0:
      if (stateMgr.GetInMapScreen()) {
        x3c_26_pressed = true;
      } else {
        x3c_26_pressed = false;
      }
      break;
    default:
      break;
    }
  } else {
#ifdef TARGET_PC
    if (ControlMapper::GetDigitalInput(GetCommand(x34_command), stateMgr.GetFinalInput()) ||
        PortVisorPicked(GetCommand(x34_command), stateMgr)) {
#else
    if (ControlMapper::GetDigitalInput(GetCommand(x34_command), stateMgr.GetFinalInput())) {
#endif
      x3c_26_pressed = true;
    } else {
      x3c_26_pressed = false;
    }
  }

  if (GetActive() && x3c_26_pressed != oldPressed) {
    if (x3c_26_pressed) {
      SendScriptMsgs(kSS_Open, stateMgr, kSM_None);
    } else {
      SendScriptMsgs(kSS_Closed, stateMgr, kSM_None);
      if (x3c_25_deactivateOnClose) {
        SetActive(false);
        SendScriptMsgs(kSS_Inactive, stateMgr, kSM_None);
      }
    }
  }
}

ControlMapper::ECommands CScriptControllerAction::GetCommand(const ECommands cmd) {
  return static_cast< ControlMapper::ECommands >(cmd);
}
