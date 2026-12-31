#pragma once
#include "pch.h"

#include <mutex>

namespace SkyDodgeLE {

    // Strictly NO HP restore and NO mutation of shared TESActorBase records.
    // All i-frame immunity is per-instance FormID checked in HandleHealthDamageHook.
    class IFrameManager {
    public:
        static IFrameManager& Get();

        void Activate(std::uint32_t formID, float startDelaySec, float durationSec);
        void Clear(std::uint32_t formID);
        void ClearAll();
        void Update(float deltaSec);

        bool IsActorInIFrame(std::uint32_t formID) const;
        bool IsActorInPerfectWindow(std::uint32_t formID) const;

        // Returns true at most once per dodge so rapid multi-hits don't spam Perfect Dodge rewards.
        bool ConsumePerfectDodgeTrigger(std::uint32_t formID);

    private:
        struct Entry {
            float elapsed = 0.0f;
            float startDelay = 0.0f;
            float endTime = 0.0f;
            bool active = false;
            bool perfectTriggered = false;
        };

        mutable std::mutex m_lock;
        std::unordered_map<std::uint32_t, Entry> m_entries;
    };

}
