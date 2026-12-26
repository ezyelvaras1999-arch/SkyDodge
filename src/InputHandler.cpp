#include "InputHandler.h"
#include "Config.h"

namespace SkyDodgeLE {

    InputHandler& InputHandler::Get() {
        static InputHandler instance;
        return instance;
    }

    bool InputHandler::IsAnyMenuOpen() {
        MenuManager* mm = MenuManager::GetSingleton();
        if (!mm) return true;

        static const char* kBlockingMenus[] = {
            "Console", "Journal Menu", "InventoryMenu", "MagicMenu", "ContainerMenu",
            "BarterMenu", "GiftMenu", "MapMenu", "StatsMenu", "TweenMenu",
            "Book Menu", "Dialogue Menu", "Lockpicking Menu", "Sleep/Wait Menu",
            "Loading Menu", "MainMenu", "FavoritesMenu", "Crafting Menu",
            "Training Menu", "RaceSex Menu", "MessageBoxMenu", "Console Native UI Menu"
        };

        for (const char* name : kBlockingMenus) {
            BSFixedString n(name);
            if (mm->IsMenuOpen(&n)) return true;
        }
        return false;
    }

    void InputHandler::Register() {
        if (g_inputEventDispatcher && *g_inputEventDispatcher) {
            (*g_inputEventDispatcher)->AddEventSink(this);
            _MESSAGE("SkyDodgeLE: registered g_inputEventDispatcher sink.");
        } else {
            _WARNING("SkyDodgeLE: g_inputEventDispatcher not ready.");
        }
    }

    void InputHandler::QueueDodge() {
        m_dodgeQueued = true;
        m_bufferTimer = Config::Get().Data().inputBufferTime;
    }

    void InputHandler::UpdateMovementBit(std::uint32_t keyCode, bool isDown) {
        // Default DXScanCodes: W=17, S=31, A=30, D=32
        if (keyCode == 17) m_keyW = isDown;
        else if (keyCode == 31) m_keyS = isDown;
        else if (keyCode == 30) m_keyA = isDown;
        else if (keyCode == 32) m_keyD = isDown;
        else return;

        const int ix = (m_keyD ? 1 : 0) - (m_keyA ? 1 : 0);
        const int iy = (m_keyW ? 1 : 0) - (m_keyS ? 1 : 0);
        if (ix == 0 && iy == 0) {
            // Preserve m_lastDir8 during deceleration instead of snapping to forward.
            return;
        }

        if (iy > 0 && ix == 0)      m_lastDir8 = 0; // F
        else if (iy > 0 && ix > 0)  m_lastDir8 = 1; // FR
        else if (iy == 0 && ix > 0) m_lastDir8 = 2; // R
        else if (iy < 0 && ix > 0)  m_lastDir8 = 3; // BR
        else if (iy < 0 && ix == 0) m_lastDir8 = 4; // B
        else if (iy < 0 && ix < 0)  m_lastDir8 = 5; // BL
        else if (iy == 0 && ix < 0) m_lastDir8 = 6; // L
        else if (iy > 0 && ix < 0)  m_lastDir8 = 7; // FL
    }

    EventResult InputHandler::ReceiveEvent(InputEvent** evns, InputEventDispatcher*) {
        if (!evns || !*evns) return kEvent_Continue;
        if (IsAnyMenuOpen()) return kEvent_Continue;

        const auto& cfg = Config::Get().Data();

        for (InputEvent* e = *evns; e; e = e->next) {
            if (e->eventType != InputEvent::kEventType_Button) continue;
            auto* btn = static_cast<ButtonEvent*>(e);

            // SKSE 1.7.3 ButtonEvent stores button value (1.0 / 0.0) in flags field (same as NahIDWin)
            float value = 0.0f;
            memcpy(&value, &btn->flags, sizeof(value));
            const bool isPressed = (value != 0.0f);
            const bool isDown    = isPressed && (btn->timer == 0.0f);
            const bool isUp      = !isPressed && (btn->timer != 0.0f);

            if (btn->deviceType == kDeviceType_Keyboard) {
                UpdateMovementBit(btn->keyMask, isPressed);

                if (cfg.dodgeKeyKeyboard > 0 && btn->keyMask == cfg.dodgeKeyKeyboard && isDown) {
                    QueueDodge();
                }

                // Sprint tap / double-tap detection (default LShift = 42)
                if ((cfg.enableSprintTap || cfg.enableDoubleTapSprint) && btn->keyMask == 42) {
                    if (isDown) {
                        if (cfg.enableDoubleTapSprint && m_lastSprintTap <= cfg.doubleTapWindow) {
                            QueueDodge();
                            m_lastSprintTap = 999.0f;
                        } else {
                            m_lastSprintTap = 0.0f;
                        }
                        m_sprintDown = true;
                        m_sprintHoldTime = 0.0f;
                    } else if (isUp) {
                        if (cfg.enableSprintTap && m_sprintDown && m_sprintHoldTime <= cfg.sprintTapThreshold) {
                            QueueDodge();
                        }
                        m_sprintDown = false;
                    }
                }
            } else if (btn->deviceType == kDeviceType_Gamepad) {
                if (cfg.dodgeKeyGamepad > 0 && btn->keyMask == cfg.dodgeKeyGamepad && isDown) {
                    QueueDodge();
                }
            }
        }
        return kEvent_Continue;
    }

    void InputHandler::Update(float deltaSec) {
        if (m_dodgeQueued) {
            m_bufferTimer -= deltaSec;
            if (m_bufferTimer <= 0.0f) {
                m_dodgeQueued = false;
            }
        }
        if (m_sprintDown) {
            m_sprintHoldTime += deltaSec;
        }
        m_lastSprintTap += deltaSec;
    }

    bool InputHandler::ConsumeDodgeRequest() {
        if (!m_dodgeQueued) return false;
        m_dodgeQueued = false;
        m_bufferTimer = 0.0f;
        return true;
    }

    int InputHandler::GetDirection8(float& outX, float& outY) {
        static const float kDirX[8] = { 0.0f,  0.707f, 1.0f,  0.707f,  0.0f, -0.707f, -1.0f, -0.707f };
        static const float kDirY[8] = { 1.0f,  0.707f, 0.0f, -0.707f, -1.0f, -0.707f,  0.0f,  0.707f };
        const int idx = std::clamp(m_lastDir8, 0, 7);
        outX = kDirX[idx];
        outY = kDirY[idx];
        return idx;
    }

}
