#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    void BDIInterface::SyncGraphVars(Actor* actor, const DodgeGraphVars& vars) {
        if (!actor || !Config::Get().Data().enableBDI) {
            return;
        }

        // Direct SKSE 1.7.3 IAnimationGraphManagerHolder calls (via Actor::animGraphHolder)
        auto& holder = actor->animGraphHolder;
        holder.SetAnimationVariableBool(BSFixedString("bInDodge"), vars.inDodge);
        holder.SetAnimationVariableBool(BSFixedString("bIsStepDodge"), vars.isStepDodge);
        holder.SetAnimationVariableBool(BSFixedString("bIsPerfDodge"), vars.isPerfDodge);
        holder.SetAnimationVariableInt(BSFixedString("iDodgeDir8"), vars.dodgeDir8);
        holder.SetAnimationVariableFloat(BSFixedString("fDodgeDirX"), vars.dodgeDirX);
        holder.SetAnimationVariableFloat(BSFixedString("fDodgeDirY"), vars.dodgeDirY);
        holder.SetAnimationVariableInt(BSFixedString("iDodgeType"), vars.dodgeType);

        const auto& stepVar = Config::Get().Data().profile.stepVar;
        if (!stepVar.empty() && stepVar != "bIsStepDodge") {
            if (stepVar[0] == 'i') {
                holder.SetAnimationVariableInt(BSFixedString(stepVar.c_str()), vars.isStepDodge ? 1 : 0);
            } else {
                holder.SetAnimationVariableBool(BSFixedString(stepVar.c_str()), vars.isStepDodge);
            }
        }

        if (Config::Get().Data().enableKeytraceSync) {
            SyncKeytraceVars(actor, vars);
        }
    }

    void BDIInterface::SendGraphEvent(Actor* actor, const char* eventName) {
        if (!actor || !eventName || !eventName[0]) {
            return;
        }

        // Direct SKSE 1.7.3 graph notification
        BSFixedString ev(eventName);
        actor->animGraphHolder.NotifyAnimationGraph(&ev);
    }

    void BDIInterface::SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars) {
        auto& holder = actor->animGraphHolder;
        holder.SetAnimationVariableInt(BSFixedString("SkyDodge_Dir8"), vars.dodgeDir8);
        holder.SetAnimationVariableBool(BSFixedString("SkyDodge_Active"), vars.inDodge);
    }

}
