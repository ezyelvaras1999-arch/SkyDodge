#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    class InputHandler : public BSTEventSink<InputEvent> {
    public:
        static InputHandler& Get();
        static bool IsAnyMenuOpen();

        void Register();
        void Update(float deltaSec);

        EventResult ReceiveEvent(InputEvent** evns, InputEventDispatcher* dispatcher) override;

        bool ConsumeDodgeRequest();
        int GetDirection8(float& outX, float& outY);

    private:
        void QueueDodge();
        void UpdateMovementBit(std::uint32_t keyCode, bool isDown);

        float m_bufferTimer = 0.0f;
        float m_sprintHoldTime = 0.0f;
        float m_lastSprintTap = 999.0f;
        bool m_sprintDown = false;
        bool m_dodgeQueued = false;

        bool m_keyW = false;
        bool m_keyS = false;
        bool m_keyA = false;
        bool m_keyD = false;
        int m_lastDir8 = 4; // 4 = Back default (preserved on release)
    };

}
