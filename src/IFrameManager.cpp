#include "IFrameManager.h"
#include "Config.h"

namespace SkyDodgeLE {

    IFrameManager& IFrameManager::Get() {
        static IFrameManager instance;
        return instance;
    }

    void IFrameManager::Activate(std::uint32_t formID, float startDelaySec, float durationSec) {
        if (formID == 0) return;
        Entry e;
        e.elapsed = 0.0f;
        e.startDelay = (std::max)(0.0f, startDelaySec);
        e.endTime = e.startDelay + (std::max)(0.0f, durationSec);
        e.active = (e.startDelay <= 0.0f);
        e.perfectTriggered = false;

        std::lock_guard<std::mutex> lock(m_lock);
        m_entries[formID] = e;
    }

    void IFrameManager::Clear(std::uint32_t formID) {
        if (formID == 0) return;
        std::lock_guard<std::mutex> lock(m_lock);
        m_entries.erase(formID);
    }

    void IFrameManager::ClearAll() {
        std::lock_guard<std::mutex> lock(m_lock);
        m_entries.clear();
    }

    void IFrameManager::Update(float deltaSec) {
        if (deltaSec <= 0.0f) return;
        const float watchdogMax = Config::Get().Snapshot().watchdogMaxSeconds;

        std::lock_guard<std::mutex> lock(m_lock);
        for (auto it = m_entries.begin(); it != m_entries.end(); ) {
            auto& e = it->second;
            e.elapsed += deltaSec;

            if (e.elapsed >= watchdogMax || e.elapsed >= e.endTime) {
                it = m_entries.erase(it);
                continue;
            }
            if (!e.active && e.elapsed >= e.startDelay) {
                e.active = true;
            }
            ++it;
        }
    }

    bool IFrameManager::IsActorInIFrame(std::uint32_t formID) const {
        if (formID == 0) return false;
        std::lock_guard<std::mutex> lock(m_lock);
        const auto it = m_entries.find(formID);
        return (it != m_entries.end()) && it->second.active;
    }

    bool IFrameManager::IsActorInPerfectWindow(std::uint32_t formID) const {
        if (formID == 0) return false;
        const auto cfg = Config::Get().Snapshot();
        if (!cfg.enablePerfectDodge) return false;

        std::lock_guard<std::mutex> lock(m_lock);
        const auto it = m_entries.find(formID);
        if (it == m_entries.end()) return false;
        return it->second.active && !it->second.perfectTriggered &&
            (it->second.elapsed - it->second.startDelay) <= cfg.perfectDodgeWindow;
    }

    bool IFrameManager::ConsumePerfectDodgeTrigger(std::uint32_t formID) {
        if (formID == 0) return false;
        const auto cfg = Config::Get().Snapshot();
        if (!cfg.enablePerfectDodge) return false;

        std::lock_guard<std::mutex> lock(m_lock);
        auto it = m_entries.find(formID);
        if (it == m_entries.end()) return false;
        if (!it->second.active || it->second.perfectTriggered) return false;
        if ((it->second.elapsed - it->second.startDelay) > cfg.perfectDodgeWindow) return false;
        it->second.perfectTriggered = true;
        return true;
    }

}
