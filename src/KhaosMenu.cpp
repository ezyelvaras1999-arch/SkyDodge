#include "KhaosMenu.h"
#include "Config.h"

namespace SkyDodgeLE {

    void KhaosMenu::Register(PluginHandle handle, SKSEMessagingInterface* messaging) {
        if (!messaging) {
            return;
        }
        // Listen for KHA-OS Protocol hub messages (optional dependency).
        messaging->RegisterListener(handle, "KHAOS", OnKhaosMessage);
        _MESSAGE("SkyDodgeLE: KHA-OS listener registered.");
    }

    void KhaosMenu::OnKhaosMessage(SKSEMessagingInterface::Message* msg) {
        if (!msg) return;
        // Placeholder handler for KHA-OS live menu sync / INI reload requests.
        // Exposed controls to bind when KHA-OS SDK header/message IDs are attached:
        //   - EventProfile (tk_dodge.ini / dmco.ini / tudm.ini / dodge_for_all.ini)
        //   - iFrameMode (0 = pre-hit immunity, 1 = temporary SetGhost)
        //   - StepDodgeDefault, EnableOrbitDodge, EnableNativeDodgeAttack
        //   - StaminaCostStep/Roll/Dash, EnableNPCDodge, BaseDodgeChance
        //   - Reload INI button -> Config::Get().Load()
        _MESSAGE("SkyDodgeLE: received KHA-OS message type=%u len=%u", msg->type, msg->dataLen);
    }

}
