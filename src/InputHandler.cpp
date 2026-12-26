#include "InputHandler.h"
#include "Config.h"

namespace SkyDodgeLE {

    InputHandler& InputHandler::Get() {
        static InputHandler instance;
        return instance;
    }

    void InputHandler::Register() {
        // TODO (Skyrim LE 1.9.32.0): Register BSTEventSink<InputEvent*>
        // on InputEventDispatcher::GetSingleton().
    }

    void InputHandler::Update(float deltaSec) {
        if (m_dodgeQueued) {
            m_bufferTimer -= deltaSec;
            if (m_bufferTimer <= 0.0f) {
                m_dodgeQueued = false;
            }
        }
        m_lastSprintTap += deltaSec;
        (void)m_sprintHoldTime;
    }

    bool InputHandler::ConsumeDodgeRequest() {
        if (!m_dodgeQueued) return false;
        m_dodgeQueued = false;
        m_bufferTimer = 0.0f;
        return true;
    }

    int InputHandler::GetDirection8(float& outX, float& outY) {
        // TODO: Read WASD / Left Thumbstick vector.
        // When magnitude > deadzone, update m_lastDir8 (0=F..7=FL).
        // When released (deceleration), keep m_lastDir8 instead of snapping to forward.
        static const float kDirX[8] = { 0.0f,  0.707f, 1.0f,  0.707f,  0.0f, -0.707f, -1.0f, -0.707f };
        static const float kDirY[8] = { 1.0f,  0.707f, 0.0f, -0.707f, -1.0f, -0.707f,  0.0f,  0.707f };
        const int idx = std::clamp(m_lastDir8, 0, 7);
        outX = kDirX[idx];
        outY = kDirY[idx];
        return idx;
    }

}
