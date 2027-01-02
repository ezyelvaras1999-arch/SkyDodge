#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    struct DodgeGraphVars {
        bool inDodge = false;
        bool isStepDodge = true;
        bool isPerfDodge = false;
        int dodgeDir8 = 4;
        float dodgeDirX = 0.0f;
        float dodgeDirY = -1.0f;
        int dodgeType = 0; // 0=Step, 1=Roll, 2=Dash
    };

    class BDIInterface {
    public:
        static void SyncGraphVars(Actor* actor, const DodgeGraphVars& vars);
        static bool SendGraphEvent(Actor* actor, const char* eventName);
        static bool SetGraphVarInt(Actor* actor, const char* varName, int value);
        static bool SetGraphVarFloat(Actor* actor, const char* varName, float value);
        static bool SetGraphVarBool(Actor* actor, const char* varName, bool value);
        static bool GetGraphVarBool(Actor* actor, const char* varName, bool& outValue);
        static void SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars);
    };

}
