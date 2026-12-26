#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    // Optional integration with KHA-OS Protocol (Skyrim LE SKSE MCM UI, no ESP).
    // Works cleanly with or without KHA-OS installed.
    class KhaosMenu {
    public:
        static void Register(PluginHandle handle, SKSEMessagingInterface* messaging);
        static void OnKhaosMessage(SKSEMessagingInterface::Message* msg);
    };

}
