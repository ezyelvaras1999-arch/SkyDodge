#include "InputHandler.h"
#include "Config.h"
#include "CapturePopup.h"

extern void SkyDodgeLE_RefreshKeyLabels();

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
            _MESSAGE("SkyDodgeLE: registered g_inputEventDispatcher sink (KB/Mouse/Gamepad + modal capture).");
        }
    }

    void InputHandler::BeginCapture(CaptureTarget target) {
        m_captureTarget = target;
        m_captureArmTick = GetTickCount();
        CapturePopup::Show(static_cast<int>(target));
        _MESSAGE("SkyDodgeLE: capture armed (target=%d). Waiting for KB/Mouse/Gamepad (Esc cancels, Tab ignored).",
            static_cast<int>(target));
    }

    void InputHandler::QueueDodge() {
        m_dodgeQueued = true;
        m_bufferTimer = Config::Get().Data().inputBufferTime;
    }

    void InputHandler::UpdateMovementBit(std::uint32_t keyCode, bool isDown) {
        if (keyCode == 17) m_keyW = isDown;
        else if (keyCode == 31) m_keyS = isDown;
        else if (keyCode == 30) m_keyA = isDown;
        else if (keyCode == 32) m_keyD = isDown;
        else return;

        const int ix = (m_keyD ? 1 : 0) - (m_keyA ? 1 : 0);
        const int iy = (m_keyW ? 1 : 0) - (m_keyS ? 1 : 0);
        if (ix == 0 && iy == 0) return;

        if (iy > 0 && ix == 0)      m_lastDir8 = 0;
        else if (iy > 0 && ix > 0)  m_lastDir8 = 1;
        else if (iy == 0 && ix > 0) m_lastDir8 = 2;
        else if (iy < 0 && ix > 0)  m_lastDir8 = 3;
        else if (iy < 0 && ix == 0) m_lastDir8 = 4;
        else if (iy < 0 && ix < 0)  m_lastDir8 = 5;
        else if (iy == 0 && ix < 0) m_lastDir8 = 6;
        else if (iy > 0 && ix < 0)  m_lastDir8 = 7;
    }

    EventResult InputHandler::ReceiveEvent(InputEvent** evns, InputEventDispatcher*) {
        if (!evns || !*evns) return kEvent_Continue;

        auto& cfg = Config::Get().Mutable();

        // While modal CapturePopup is armed, consume/block button events so KHA-OS doesn't react.
        if (m_captureTarget != CaptureTarget::None) {
            for (InputEvent* e = *evns; e; e = e->next) {
                if (e->eventType != InputEvent::kEventType_Button) continue;
                auto* btn = static_cast<ButtonEvent*>(e);

                float value = 0.0f;
                memcpy(&value, &btn->flags, sizeof(value));
                const bool isPressed = (value != 0.0f);
                const bool isDown    = isPressed && (btn->timer == 0.0f);
                if (!isDown) continue;

                // Ignore the click/key that triggered the Action button.
                if (GetTickCount() - m_captureArmTick < 220) {
                    return kEvent_Abort;
                }
                if (btn->deviceType == kDeviceType_Keyboard && btn->keyMask == 1) {
                    m_captureTarget = CaptureTarget::None;
                    CapturePopup::Close();
                    _MESSAGE("SkyDodgeLE: key capture cancelled (Esc).");
                    return kEvent_Abort;
                }
                if (btn->deviceType == kDeviceType_Keyboard && btn->keyMask == 15) {
                    _MESSAGE("SkyDodgeLE: capture ignored Tab (code=15).");
                    return kEvent_Abort;
                }

                const int dev = (btn->deviceType == kDeviceType_Mouse) ? 1 :
                                (btn->deviceType == kDeviceType_Gamepad) ? 2 : 0;
                if (m_captureTarget == CaptureTarget::DodgeKey) {
                    cfg.dodgeDevice = dev;
                    if (dev == 0) cfg.dodgeKeyKeyboard = btn->keyMask;
                    else if (dev == 1) cfg.dodgeKeyMouse = btn->keyMask;
                    else cfg.dodgeKeyGamepad = btn->keyMask;
                    _MESSAGE("SkyDodgeLE: captured Dodge Input (device=%d code=%u).", dev, btn->keyMask);
                } else if (m_captureTarget == CaptureTarget::ToggleStyleKey) {
                    cfg.toggleStyleDevice = dev;
                    cfg.dodgeStyleToggleKey = btn->keyMask;
                    _MESSAGE("SkyDodgeLE: captured Dodge Style (device=%d code=%u).", dev, btn->keyMask);
                } else if (m_captureTarget == CaptureTarget::SneakKey) {
                    cfg.sneakKey = static_cast<int>(btn->keyMask);
                    _MESSAGE("SkyDodgeLE: captured Sneak Input (device=%d code=%u).", dev, btn->keyMask);
                }
                CapturePopup::ShowCaptured(dev, btn->keyMask);
                m_captureTarget = CaptureTarget::None;
                Config::Get().Save();
                SkyDodgeLE_RefreshKeyLabels();
                return kEvent_Abort;
            }
            return kEvent_Abort;
        }

        if (IsAnyMenuOpen() || !cfg.modEnabled) return kEvent_Continue;

        for (InputEvent* e = *evns; e; e = e->next) {
            if (e->eventType != InputEvent::kEventType_Button) continue;
            auto* btn = static_cast<ButtonEvent*>(e);

            float value = 0.0f;
            memcpy(&value, &btn->flags, sizeof(value));
            const bool isPressed = (value != 0.0f);
            const bool isDown    = isPressed && (btn->timer == 0.0f);
            const bool isUp      = !isPressed && (btn->timer != 0.0f);

            if (btn->deviceType == kDeviceType_Keyboard) {
                UpdateMovementBit(btn->keyMask, isPressed);
                if (cfg.dodgeStyleToggleKey > 0 && cfg.toggleStyleDevice == 0 &&
                    btn->keyMask == cfg.dodgeStyleToggleKey && isDown && cfg.combatDodgeStyle == 0) {
                    cfg.stepDodgeDefault = !cfg.stepDodgeDefault;
                    _MESSAGE("SkyDodgeLE: toggled style -> %s.", cfg.stepDodgeDefault ? "Sidestep" : "Roll");
                }
                if (cfg.dodgeDevice == 0 && cfg.dodgeKeyKeyboard > 0 && btn->keyMask == cfg.dodgeKeyKeyboard && isDown) {
                    QueueDodge();
                }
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
            } else if (btn->deviceType == kDeviceType_Mouse) {
                if (cfg.toggleStyleDevice == 1 && cfg.dodgeStyleToggleKey == btn->keyMask && isDown && cfg.combatDodgeStyle == 0) {
                    cfg.stepDodgeDefault = !cfg.stepDodgeDefault;
                    _MESSAGE("SkyDodgeLE: toggled style -> %s.", cfg.stepDodgeDefault ? "Sidestep" : "Roll");
                }
                if (cfg.dodgeDevice == 1 && cfg.dodgeKeyMouse == btn->keyMask && isDown) {
                    QueueDodge();
                }
            } else if (btn->deviceType == kDeviceType_Gamepad) {
                if (cfg.toggleStyleDevice == 2 && cfg.dodgeStyleToggleKey == btn->keyMask && isDown && cfg.combatDodgeStyle == 0) {
                    cfg.stepDodgeDefault = !cfg.stepDodgeDefault;
                    _MESSAGE("SkyDodgeLE: toggled style -> %s.", cfg.stepDodgeDefault ? "Sidestep" : "Roll");
                }
                if (cfg.dodgeDevice == 2 && cfg.dodgeKeyGamepad == btn->keyMask && isDown) {
                    QueueDodge();
                }
            }
        }
        return kEvent_Continue;
    }

    void InputHandler::Update(float deltaSec) {
        if (m_dodgeQueued) {
            m_bufferTimer -= deltaSec;
            if (m_bufferTimer <= 0.0f) m_dodgeQueued = false;
        }
        if (m_sprintDown) m_sprintHoldTime += deltaSec;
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
