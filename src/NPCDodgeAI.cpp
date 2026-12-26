#include "NPCDodgeAI.h"
#include "Config.h"
#include "DodgeController.h"

namespace SkyDodgeLE {

    NPCDodgeAI& NPCDodgeAI::Get() {
        static NPCDodgeAI instance;
        return instance;
    }

    void NPCDodgeAI::Update(float deltaSec) {
        for (auto& [id, st] : m_states) {
            if (st.cooldown > 0.0f) st.cooldown -= deltaSec;
            st.tickAccum += deltaSec;
        }
    }

    void NPCDodgeAI::OnActorUpdate(Actor* npc, Actor* target, float distance) {
        const auto& cfg = Config::Get().Data();
        if (!cfg.enableNPCDodge || !npc || !target) return;
        if (IsBlacklisted(npc)) return;

        auto& st = m_states[npc->formID];
        if (st.cooldown > 0.0f) return;
        if (st.tickAccum * 1000.0f < static_cast<float>(cfg.npcTickMs)) return;
        st.tickAccum = 0.0f;

        // Only evaluate within real effective threat range (prevents far-away roll spam)
        if (distance < cfg.minThreatRange || distance > cfg.maxThreatRange) return;

        // TODO (Skyrim LE 1.9.32.0): Check if target is actually attacking / casting
        // and calculate dodge chance from skill, difficulty, and combat style.
        const int dir8 = ChooseDirectionByStyle(npc);
        if (DodgeController::Get().TryExecuteDodge(npc, dir8, 0.0f, 0.0f, 0, true)) {
            st.cooldown = cfg.npcCooldownSeconds;
        }
    }

    bool NPCDodgeAI::IsBlacklisted(Actor* npc) const {
        // TODO: Check BlacklistPerks / BlacklistKeywords & non-humanoid creature exclusions.
        (void)npc;
        return false;
    }

    int NPCDodgeAI::ChooseDirectionByStyle(Actor* npc) const {
        // Brave/aggressive -> forward/side; Defensive -> back; Blocking pressure -> side.
        // Default sidestep fallback until CombatStyle hook is wired.
        (void)npc;
        return 6; // Left
    }

}
