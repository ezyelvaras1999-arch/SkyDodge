#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    void BDIInterface::SyncGraphVars(Actor* actor, const DodgeGraphVars& vars) {
        if (!actor || !Config::Get().Data().enableBDI) {
            return;
        }
        // TODO (Skyrim LE 1.9.32.0): Call IAnimationGraphManagerHolder::SetGraphVariable*
        // for:
        //   "bInDodge"      -> vars.inDodge
        //   "bIsStepDodge"  -> vars.isStepDodge
        //   "bIsPerfDodge"  -> vars.isPerfDodge
        //   "iDodgeDir8"    -> vars.dodgeDir8
        //   "fDodgeDirX"    -> vars.dodgeDirX
        //   "fDodgeDirY"    -> vars.dodgeDirY
        //   "iDodgeType"    -> vars.dodgeType
        //   Config::Get().Data().profile.stepVar -> vars.isStepDodge
        if (Config::Get().Data().enableKeytraceSync) {
            SyncKeytraceVars(actor, vars);
        }
    }

    void BDIInterface::SendGraphEvent(Actor* actor, const char* eventName) {
        if (!actor || !eventName || !eventName[0]) {
            return;
        }
        // TODO (Skyrim LE 1.9.32.0): Invoke NotifyAnimationGraph(eventName)
        // on actor's IAnimationGraphManagerHolder.
    }

    void BDIInterface::SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars) {
        // TODO: Mirror directional/dodge state variables expected by Keytrace LE
        // packs so external Dodge+Attack mods trigger seamlessly.
        (void)actor;
        (void)vars;
    }

}
