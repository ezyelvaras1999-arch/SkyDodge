#include "InputHandler.h"
#include "Config.h"
#include "CapturePopup.h"

extern void SkyDodgeLE_RefreshKeyLabels();

void SkyDodgeLE_OnAsyncCaptured(int targetId, int device, std::uint32_t code) {
    SkyDodgeLE::InputHandler::Get().ApplyCapturedInput(targetId, device, code);
}

void SkyDodgeLE_OnAsyncCancelled() {
    SkyDodgeLE::InputHandler::Get().CancelCapture();
}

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
            _MESSAGE("SkyDodgeLE: registered g_inputEventDispatcher sink (KB/Mouse/Gamepad + async key capture).");
        }
    }

    void InputHandler::BeginCapture(CaptureTarget target) {
        m_captureTarget = target;
        m_captureArmTick = GetTickCount();
        CapturePopup::Show(static_cast<int>(target));
        _MESSAGE("SkyDodgeLE: async capture armed (target=%d). Press a key or Esc to cancel.",
            static_cast<int>(target));
    }

    void InputHandler::ApplyCapturedInput(int targetId, int device, std::uint32_t code) {
        if (m_captureTarget == CaptureTarget::None) return;
        auto& cfg = Config::Get().Mutable();
        const CaptureTarget tgt = static_cast<CaptureTarget>(targetId);
        if (tgt == CaptureTarget::DodgeKey) {
            cfg.dodgeDevice = device;
            if (device == 0) cfg.dodgeKeyKeyboard = code;
            else if (device == 1) cfg.dodgeKeyMouse = code;
            else cfg.dodgeKeyGamepad = code;
            _MESSAGE("SkyDodgeLE: async captured Dodge Input (device=%d code=%u).", device, code);
        } else if (tgt == CaptureTarget::ToggleStyleKey) {
            cfg.toggleStyleDevice = device;
            cfg.dodgeStyleToggleKey = code;
            _MESSAGE("SkyDodgeLE: async captured Dodge Style (device=%d code=%u).", device, code);
        } else if (tgt == CaptureTarget::SneakKey) {
            cfg.sneakKey = static_cast<int>(code);
            _MESSAGE("SkyDodgeLE: async captured Sneak Input (device=%d code=%u).", device, code);
        }
        m_captureTarget = CaptureTarget::None;
        CapturePopup::ShowCaptured(device, code);
        Config::Get().Save();
        SkyDodgeLE_RefreshKeyLabels();
    }

    void InputHandler::CancelCapture() {
        if (m_captureTarget == CaptureTarget::None) return;
        m_captureTarget = CaptureTarget::None;
        CapturePopup::Close();
        _MESSAGE("SkyDodgeLE: async capture cancelled (Esc).");
    }

    void InputHandler::QueueDodge() {
        const float buf = Config::Get().Snapshot().inputBufferTime;
        std::lock_guard<std::mutex> lock(m_lock);
        m_dodgeQueued = true;
        m_bufferTimer = buf;
    }

    void InputHandler::UpdateMovementBit(std::uint32_t keyCode, bool isDown) {
        std::lock_guard<std::mutex> lock(m_lock);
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

        // While async capture popup is armed, block game/menu events so nothing reacts.
        if (m_captureTarget != CaptureTarget::None) {
            return kEvent_Abort;
        }

        auto& cfg = Config::Get().Mutable();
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
                if (cfg.sneakKey > 0 && btn->keyMask == static_cast<std::uint32_t>(cfg.sneakKey) && isDown &&
                    !(cfg.dodgeDevice == 0 && btn->keyMask == cfg.dodgeKeyKeyboard)) {
                    std::lock_guard<std::mutex> lock(m_lock);
                    m_sneakQueued = true;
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
                // Left mouse button (keyMask 0) triggers Dodge Attack when dodging
                if (cfg.enableNativeDodgeAttack && btn->keyMask == 0 && isDown) {
                    std::lock_guard<std::mutex> lock(m_lock);
                    m_attackQueued = true;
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
        std::lock_guard<std::mutex> lock(m_lock);
        if (m_dodgeQueued) {
            m_bufferTimer -= deltaSec;
            if (m_bufferTimer <= 0.0f) m_dodgeQueued = false;
        }
        if (m_sprintDown) m_sprintHoldTime += deltaSec;
        m_lastSprintTap += deltaSec;
    }

    bool InputHandler::ConsumeDodgeRequest() {
        std::lock_guard<std::mutex> lock(m_lock);
        if (!m_dodgeQueued) return false;
        m_dodgeQueued = false;
        m_bufferTimer = 0.0f;
        return true;
    }

    bool InputHandler::ConsumeSneakRequest() {
        std::lock_guard<std::mutex> lock(m_lock);
        if (!m_sneakQueued) return false;
        m_sneakQueued = false;
        return true;
    }

    bool InputHandler::ConsumeAttackRequest() {
        std::lock_guard<std::mutex> lock(m_lock);
        if (!m_attackQueued) return false;
        m_attackQueued = false;
        return true;
    }

    int InputHandler::GetDirection8(float& outX, float& outY) {
        static const float kDirX[8] = { 0.0f,  0.707f, 1.0f,  0.707f,  0.0f, -0.707f, -1.0f, -0.707f };
        static const float kDirY[8] = { 1.0f,  0.707f, 0.0f, -0.707f, -1.0f, -0.707f,  0.0f,  0.707f };
        int rawDir = 4;
        {
            std::lock_guard<std::mutex> lock(m_lock);
            rawDir = m_lastDir8;
        }
        const int idx = std::clamp(rawDir, 0, 7);
        outX = kDirX[idx];
        outY = kDirY[idx];
        return idx;
    }

}
