#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    class InputHandler {
    public:
        static InputHandler& Get();

        void Register();
        void Update(float deltaSec);

        // Returns buffered dodge press if within InputBufferTime
        bool ConsumeDodgeRequest();
        // Returns current 8-direction movement vector, preserving lastDir8 on release
        int GetDirection8(float& outX, float& outY);

    private:
        float m_bufferTimer = 0.0f;
        float m_sprintHoldTime = 0.0f;
        float m_lastSprintTap = 999.0f;
        bool m_dodgeQueued = false;
        int m_lastDir8 = 4; // 4 = Back default
    };

}
