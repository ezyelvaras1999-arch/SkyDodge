#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    // Strictly NO HP restore.
    //   mode 0 = Pre-hit immunity via Actor::HandleHealthDamage hook (0x006E4700)
    //   mode 1 = Temporary SetGhost flag (TUDM-style) with failsafe watchdog
    class IFrameManager {
    public:
        static IFrameManager& Get();

        void Activate(Actor* actor, float startDelaySec, float durationSec);
        void Clear(Actor* actor);
        void ClearAll();
        void Update(float deltaSec);

        bool IsActorInIFrame(std::uint32_t formID) const;
        bool IsActorInPerfectWindow(std::uint32_t formID) const;

    private:
        struct Entry {
            Actor* actor = nullptr;
            float elapsed = 0.0f;
            float startDelay = 0.0f;
            float endTime = 0.0f;
            bool ghostApplied = false;
            bool active = false;
        };

        void ApplyGhost(Actor* actor, bool enable);
        std::unordered_map<std::uint32_t, Entry> m_entries;
    };

}
