#include "IFrameManager.h"
#include "Config.h"

namespace SkyDodgeLE {

    IFrameManager& IFrameManager::Get() {
        static IFrameManager instance;
        return instance;
    }

    void IFrameManager::Activate(Actor* actor, float startDelaySec, float durationSec) {
        if (!actor) return;
        Entry e;
        e.actor = actor;
        e.elapsed = 0.0f;
        e.startDelay = (std::max)(0.0f, startDelaySec);
        e.endTime = e.startDelay + (std::max)(0.0f, durationSec);
        e.ghostApplied = false;
        e.active = (e.startDelay <= 0.0f);

        if (e.active && Config::Get().Data().iFrameMode == 1) {
            ApplyGhost(actor, true);
            e.ghostApplied = true;
        }
        m_entries[actor->formID] = e;
    }

    void IFrameManager::Clear(Actor* actor) {
        if (!actor) return;
        auto it = m_entries.find(actor->formID);
        if (it == m_entries.end()) return;
        if (it->second.ghostApplied) {
            ApplyGhost(actor, false);
        }
        m_entries.erase(it);
    }

    void IFrameManager::ClearAll() {
        for (auto& [id, e] : m_entries) {
            if (e.ghostApplied && e.actor) {
                ApplyGhost(e.actor, false);
            }
        }
        m_entries.clear();
    }

    void IFrameManager::Update(float deltaSec) {
        const auto& cfg = Config::Get().Data();
        for (auto it = m_entries.begin(); it != m_entries.end(); ) {
            auto& e = it->second;
            e.elapsed += deltaSec;

            const bool timedOut = (e.elapsed >= cfg.watchdogMaxSeconds) || (e.elapsed >= e.endTime);
            if (timedOut || !e.actor) {
                if (e.ghostApplied && e.actor) {
                    ApplyGhost(e.actor, false);
                }
                it = m_entries.erase(it);
                continue;
            }

            if (!e.active && e.elapsed >= e.startDelay) {
                e.active = true;
                if (cfg.iFrameMode == 1) {
                    ApplyGhost(e.actor, true);
                    e.ghostApplied = true;
                }
            }
            ++it;
        }
    }

    bool IFrameManager::IsActorInIFrame(std::uint32_t formID) const {
        auto it = m_entries.find(formID);
        return (it != m_entries.end()) && it->second.active;
    }

    bool IFrameManager::IsActorInPerfectWindow(std::uint32_t formID) const {
        const auto& cfg = Config::Get().Data();
        if (!cfg.enablePerfectDodge) return false;
        auto it = m_entries.find(formID);
        if (it == m_entries.end()) return false;
        return it->second.active && (it->second.elapsed - it->second.startDelay) <= cfg.perfectDodgeWindow;
    }

    void IFrameManager::ApplyGhost(Actor* actor, bool enable) {
        if (!actor) return;
        __try {
            auto* base = DYNAMIC_CAST(actor->baseForm, TESForm, TESActorBase);
            if (base) {
                constexpr UInt32 kActorBaseFlag_IsGhost = 0x20000000;
                if (enable) base->actorData.flags |= kActorBaseFlag_IsGhost;
                else base->actorData.flags &= ~kActorBaseFlag_IsGhost;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

}
