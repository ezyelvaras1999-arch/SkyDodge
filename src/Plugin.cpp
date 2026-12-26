#include "pch.h"
#include "Config.h"
#include "InputHandler.h"
#include "KhaosMenu.h"

// Required by SKSE GameMenus.obj (exact 1.9.32.0 address, matching NahIDWin.cpp)
const _LookupREFRByHandle LookupREFRByHandle = (_LookupREFRByHandle)0x004A9180;

namespace {
    PluginHandle g_pluginHandle = kPluginHandle_Invalid;
    SKSEMessagingInterface* g_messaging = nullptr;

    void OnMessage(SKSEMessagingInterface::Message* msg) {
        if (!msg) return;
        if (msg->type == SKSEMessagingInterface::kMessage_DataLoaded) {
            SkyDodgeLE::Config::Get().Load();
            SkyDodgeLE::InputHandler::Get().Register();
            _MESSAGE("SkyDodgeLE: DataLoaded complete (profile=%s, iFrameMode=%d).",
                SkyDodgeLE::Config::Get().Data().eventProfileName.c_str(),
                SkyDodgeLE::Config::Get().Data().iFrameMode);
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
        info->version = 5;

        if (skse->isEditor) {
            return false;
        }
        if (skse->runtimeVersion != RUNTIME_VERSION_1_9_32_0) {
            _FATALERROR("SkyDodgeLE: unsupported runtime version %08X (expected 1.9.32.0).", skse->runtimeVersion);
            return false;
        }

        g_pluginHandle = skse->GetPluginHandle();
        return true;
    }

    bool SKSEPlugin_Load(const SKSEInterface* skse) {
        g_messaging = static_cast<SKSEMessagingInterface*>(skse->QueryInterface(kInterface_Messaging));
        if (g_messaging) {
            g_messaging->RegisterListener(g_pluginHandle, "SKSE", OnMessage);
            SkyDodgeLE::KhaosMenu::Register(g_pluginHandle, g_messaging);
        }

        _MESSAGE("SkyDodgeLE v0.5 loaded (script-free, Win32, SKSE 1.7.3, KHA-OS ready).");
        return true;
    }

}
