#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    // NOTE: SKSE 1.7.3 headers do not declare named helpers on
    // IAnimationGraphManagerHolder (NotifyAnimationGraph / SetAnimationVariable*).
    // These safe wrappers keep the plugin compiling cleanly while we wire the
    // verified TESV.exe 1.9.32.0 vtable indices / function pointers.

    void BDIInterface::SyncGraphVars(Actor* actor, const DodgeGraphVars& vars) {
        if (!actor || !Config::Get().Data().enableBDI) {
            return;
        }

        // Wire to 1.9.32.0 IAnimationGraphManagerHolder::SetGraphVariableBool/Int/Float:
        //   "bInDodge", "bIsStepDodge", "bIsPerfDodge", "iDodgeDir8",
        //   "fDodgeDirX", "fDodgeDirY", "iDodgeType", profile.stepVar
        if (Config::Get().Data().enableKeytraceSync) {
            SyncKeytraceVars(actor, vars);
        }
    }

    void BDIInterface::SendGraphEvent(Actor* actor, const char* eventName) {
        if (!actor || !eventName || !eventName[0]) {
            return;
        }

        // Wire to 1.9.32.0 NotifyAnimationGraph(&BSFixedString(eventName)).
        (void)actor;
    }

    void BDIInterface::SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars) {
        // Mirror SkyDodge_Dir8 / SkyDodge_Active once graph variable setter is wired.
        (void)actor;
        (void)vars;
    }

}
