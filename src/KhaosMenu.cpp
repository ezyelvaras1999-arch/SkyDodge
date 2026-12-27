#include "KhaosMenu.h"
#include "Config.h"
#include "DodgeController.h"
#include "KhaosHost.h"

namespace SkyDodgeLE {

    static void OnConfigChanged() {
        Config::Get().Load(KhaosHost::IniPathBuf());
    }

    static void OnRecoverGame() {
        DodgeController::Get().ForceReset();
        _MESSAGE("SkyDodgeLE (KHA-OS): dodge state and i-frame flags cleared.");
    }

    static void OnApplyProfile(int profileIndex) {
        const char* file = Config::ProfileFileByIndex(profileIndex);
        KhaosHost::WriteIniI("Compatibility", "EventProfileIndex", profileIndex);
        WritePrivateProfileStringA("Compatibility", "EventProfile", file, KhaosHost::IniPathBuf());
        Config::Get().SwitchProfileRuntime(file);
    }

    static void OnResetDefaults() {
        KhaosHost::WriteIniI("Compatibility", "EventProfileIndex", 4);
        WritePrivateProfileStringA("Compatibility", "EventProfile", "skydodge.ini", KhaosHost::IniPathBuf());
        KhaosHost::WriteIniI("Dodge", "StepDodgeDefault", 1);
        KhaosHost::WriteIniI("IFrames", "iFrameMode", 0);
        KhaosHost::WriteIniF("IFrames", "StepIFrameDuration", 0.28f);
        KhaosHost::WriteIniF("IFrames", "RollIFrameDuration", 0.36f);
        KhaosHost::WriteIniI("OrbitDodge", "EnableOrbitDodge", 1);
        KhaosHost::WriteIniI("DodgeAttack", "EnableNativeDodgeAttack", 1);
        KhaosHost::WriteIniI("NPCAI", "EnableNPCDodge", 1);
        Config::Get().Load(KhaosHost::IniPathBuf());
    }

    static void OnFrameTick() {
        static DWORD s_lastTick = 0;
        static volatile LONG s_loggedTick = 0;
        const DWORD now = GetTickCount();
        if (s_lastTick == 0) {
            s_lastTick = now;
            return;
        }
        float dt = (now - s_lastTick) * 0.001f;
        s_lastTick = now;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;

        if (InterlockedCompareExchange(&s_loggedTick, 1, 0) == 0) {
            _MESSAGE("SkyDodgeLE: Present frame tick active (gameplay updates running).");
        }
        DodgeController::Get().Update(dt);
    }

    void KhaosMenu::Init(const char* iniPath) {
        KhaosHost::SetIniPath(iniPath);
        KhaosHost::SetCallbacks(&OnConfigChanged, &OnRecoverGame, &OnApplyProfile, &OnResetDefaults,
            [](const char* msg) { _MESSAGE("%s", msg); });
        KhaosHost::SetFrameTickCallback(&OnFrameTick);
        _MESSAGE("SkyDodgeLE: KHA-OS API v2 initialized (ini=%s).", iniPath ? iniPath : "");
    }

}

// ---- KHA-OS API v2 exports (required by KHAOS.dll)
extern "C" {
    bool KHAOS_Query(KHAOS_PluginInfo* out) {
        const bool ok = KhaosHost::Query(out);
        static volatile LONG s_logged = 0;
        if (InterlockedCompareExchange(&s_logged, 1, 0) == 0) {
            _MESSAGE("KHA-OS: Query called (ok=%d api=%u)", (int)ok, out ? out->apiVersion : 0u);
        }
        return ok;
    }

    void KHAOS_SetHosted(bool hosted) {
        KhaosHost::SetHosted(hosted);
        _MESSAGE("KHA-OS: SetHosted(%d)", (int)hosted);
    }

    void KHAOS_ToggleMenu() {
        KhaosHost::ToggleMenu();
        _MESSAGE("KHA-OS: ToggleMenu -> open=%d", (int)KhaosHost::IsMenuOpen());
    }

    bool KHAOS_IsMenuOpen() {
        return KhaosHost::IsMenuOpen();
    }

    void KHAOS_RenderFrame(void* hwnd, void* device, int width, int height) {
        static volatile LONG s_logged = 0;
        if (KhaosHost::IsMenuOpen() && InterlockedCompareExchange(&s_logged, 1, 0) == 0) {
            _MESSAGE("KHA-OS: first RenderFrame (%dx%d)", width, height);
        }
        KhaosHost::RenderFrame(hwnd, device, width, height);
    }

    bool KHAOS_ProcessWndProc(void* hwnd, unsigned int msg, uintptr_t wParam, intptr_t lParam) {
        return KhaosHost::ProcessWndProc(hwnd, msg, wParam, lParam);
    }
}
