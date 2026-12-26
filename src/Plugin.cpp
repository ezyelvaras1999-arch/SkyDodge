#include "pch.h"
#include "Config.h"
#include "DodgeController.h"
#include "IFrameManager.h"
#include "InputHandler.h"
#include "KhaosHost.h"
#include "KhaosMenu.h"

// Exact TESV.exe 1.9.32.0 addresses verified from NahIDWin-2-main
const _LookupREFRByHandle LookupREFRByHandle = (_LookupREFRByHandle)0x004A9180;

namespace {
    PluginHandle g_pluginHandle = kPluginHandle_Invalid;
    SKSEMessagingInterface* g_messaging = nullptr;
    char g_iniPath[MAX_PATH] = { 0 };

    // Player BSAnimationGraphEvent hook (slot 0x010D2008)
    typedef UInt32 (__thiscall *AnimGraphRecvFn)(void*, void*, void*);
    static AnimGraphRecvFn g_origPlayerAnimRecv = nullptr;

    static const char* ReadEventName(void* evn) {
        if (!evn) return nullptr;
        __try {
            const BSFixedString* s = reinterpret_cast<const BSFixedString*>(evn);
            return (s && s->data && s->data[0]) ? s->data : nullptr;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return nullptr;
        }
    }

    UInt32 __fastcall HookPlayerAnimRecv(void* self, void*, void* evn, void* dispatcher) {
        const char* name = ReadEventName(evn);
        if (name && (*g_thePlayer)) {
            if (_stricmp(name, "TKDodgeStop") == 0 ||
                _stricmp(name, "DodgeStop") == 0 ||
                _stricmp(name, "DfA_DodgeStop") == 0 ||
                _stricmp(name, "TUDM_DodgeStop") == 0) {
                SkyDodgeLE::DodgeController::Get().NotifyDodgeStop(*g_thePlayer);
            }
        }
        return g_origPlayerAnimRecv ? g_origPlayerAnimRecv(self, evn, dispatcher) : 0;
    }

    void InstallPlayerAnimGraphHook() {
        constexpr UInt32 kPlayerGraphRecvSlot = 0x010D2008;
        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(kPlayerGraphRecvSlot), sizeof(void*), PAGE_READWRITE, &oldProt)) {
            g_origPlayerAnimRecv = *reinterpret_cast<AnimGraphRecvFn*>(kPlayerGraphRecvSlot);
            *reinterpret_cast<void**>(kPlayerGraphRecvSlot) = reinterpret_cast<void*>(&HookPlayerAnimRecv);
            VirtualProtect(reinterpret_cast<void*>(kPlayerGraphRecvSlot), sizeof(void*), oldProt, &oldProt);
            _MESSAGE("SkyDodgeLE: BSAnimationGraphEvent hook installed (orig=%08X slot=0x010D2008).",
                static_cast<unsigned>(reinterpret_cast<uintptr_t>(g_origPlayerAnimRecv)));
        }
    }

    // Verify HandleHealthDamage prologue (0x006E4700) for safe iFrameMode=0 hook readiness
    void CheckHealthDamageSignature() {
        static const unsigned char kExpect[16] = {
            0x51,0x56,0x8B,0xF1,0x8B,0x06,0x8B,0x90,0x64,0x02,0x00,0x00,0x6A,0x00,0xFF,0xD2
        };
        unsigned char have[16] = { 0 };
        __try {
            memcpy(have, reinterpret_cast<void*>(0x006E4700), sizeof(have));
            if (memcmp(have, kExpect, sizeof(kExpect)) == 0) {
                _MESSAGE("SkyDodgeLE: HandleHealthDamage 0x006E4700 signature verified (ready for pre-hit iFrames).");
            } else {
                _WARNING("SkyDodgeLE: HandleHealthDamage signature mismatch.");
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            _WARNING("SkyDodgeLE: HandleHealthDamage read failed.");
        }
    }

    void OnMessage(SKSEMessagingInterface::Message* msg) {
        if (!msg) return;
        if (msg->type == SKSEMessagingInterface::kMessage_DataLoaded) {
            SkyDodgeLE::Config::Get().Load();
            SkyDodgeLE::InputHandler::Get().Register();
            InstallPlayerAnimGraphHook();
            CheckHealthDamageSignature();
            const bool phOk = KhaosHost::InstallPresentHookFromDummy();
            _MESSAGE("SkyDodgeLE: DataLoaded (profile=%s, iFrameMode=%d, presentHook=%d).",
                SkyDodgeLE::Config::Get().Data().eventProfileName.c_str(),
                SkyDodgeLE::Config::Get().Data().iFrameMode,
                phOk ? 1 : 0);
        }
    }
}

extern "C" {
    bool SKSEPlugin_Query(const SKSEInterface* skse, PluginInfo* info) {
        gLog.OpenRelative(CSIDL_MYDOCUMENTS, "\\My Games\\Skyrim\\SKSE\\SkyDodgeLE.log");
        gLog.SetPrintLevel(IDebugLog::kLevel_Message);
        gLog.SetLogLevel(IDebugLog::kLevel_DebugMessage);

        info->infoVersion = PluginInfo::kInfoVersion;
        info->name = "SkyDodgeLE";
        info->version = 6;

        if (skse->isEditor) return false;
        if (skse->runtimeVersion != RUNTIME_VERSION_1_9_32_0) {
            _FATALERROR("SkyDodgeLE: unsupported runtime version %08X (expected 1.9.32.0).", skse->runtimeVersion);
            return false;
        }
        g_pluginHandle = skse->GetPluginHandle();
        return true;
    }

    bool SKSEPlugin_Load(const SKSEInterface* skse) {
        GetFullPathNameA("Data\\SKSE\\Plugins\\SkyDodgeLE.ini", MAX_PATH, g_iniPath, nullptr);
        SkyDodgeLE::KhaosMenu::Init(g_iniPath);

        g_messaging = static_cast<SKSEMessagingInterface*>(skse->QueryInterface(kInterface_Messaging));
        if (g_messaging) {
            g_messaging->RegisterListener(g_pluginHandle, "SKSE", OnMessage);
        }

        _MESSAGE("SkyDodgeLE v0.6 loaded (script-free, Win32, KHA-OS API v2, real 1.9.32.0 hooks).");
        return true;
    }
}
