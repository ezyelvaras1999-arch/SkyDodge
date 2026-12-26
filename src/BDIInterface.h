#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    // Graph variables pushed to Behavior Data Injector / OAR / Keytrace LE
    struct DodgeGraphVars {
        bool inDodge = false;
        bool isStepDodge = true;
        bool isPerfDodge = false;
        int dodgeDir8 = 4;    // 0=F, 1=FR, 2=R, 3=BR, 4=B, 5=BL, 6=L, 7=FL
        float dodgeDirX = 0.0f;
        float dodgeDirY = -1.0f;
        int dodgeType = 0;    // 0=Step, 1=Roll, 2=Dash
    };

    class BDIInterface {
    public:
        static void SyncGraphVars(Actor* actor, const DodgeGraphVars& vars);
        static void SendGraphEvent(Actor* actor, const char* eventName);
        static void SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars);
    };

}
