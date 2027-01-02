#pragma once
#include "pch.h"
#include <mutex>

namespace SkyDodgeLE {

    enum class CaptureTarget : int {
        None = 0,
        DodgeKey = 1,
        ToggleStyleKey = 2,
        SneakKey = 3
    };

    class InputHandler : public BSTEventSink<InputEvent> {
    public:
        static InputHandler& Get();
        static bool IsAnyMenuOpen();

        void Register();
        void Update(float deltaSec);
        bool ConsumeDodgeRequest();
        bool ConsumeSneakRequest();
        bool ConsumeAttackRequest();
        int GetDirection8(float& outX, float& outY);

        void BeginCapture(CaptureTarget target);
        void ApplyCapturedInput(int targetId, int device, std::uint32_t code);
        void CancelCapture();
        CaptureTarget GetCaptureTarget() const { return m_captureTarget; }

        EventResult ReceiveEvent(InputEvent** evns, InputEventDispatcher* dispatcher) override;

    private:
        InputHandler() = default;
        void UpdateMovementBit(std::uint32_t keyCode, bool isDown);
        void QueueDodge();

        mutable std::mutex m_lock;
        bool m_dodgeQueued = false;
        bool m_sneakQueued = false;
        bool m_attackQueued = false;
        float m_bufferTimer = 0.0f;
        bool m_sprintDown = false;
        float m_sprintHoldTime = 0.0f;
        float m_lastSprintTap = 999.0f;

        bool m_keyW = false, m_keyS = false, m_keyA = false, m_keyD = false;
        int m_lastDir8 = 4;
        CaptureTarget m_captureTarget = CaptureTarget::None;
        DWORD m_captureArmTick = 0;
    };

}
