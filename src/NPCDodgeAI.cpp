#include "NPCDodgeAI.h"
#include "Config.h"
#include "DodgeController.h"

namespace SkyDodgeLE {
    NPCDodgeAI& NPCDodgeAI::Get() { static NPCDodgeAI i; return i; }

    void NPCDodgeAI::Update(float deltaSec) {
        for (auto& [id, st] : m_states) {
            if (st.cooldown > 0.0f) st.cooldown -= deltaSec;
            st.tickAccum += deltaSec;
        }
    }

    void NPCDodgeAI::OnActorUpdate(Actor* npc, Actor* target, float distance) {
        const auto& cfg = Config::Get().Data();
        if (!cfg.enableNPCDodge || !npc || !target) return;
        auto& st = m_states[npc->formID];
        if (st.cooldown > 0.0f || st.tickAccum * 1000.0f < static_cast<float>(cfg.npcTickMs)) return;
        st.tickAccum = 0.0f;
        if (distance < cfg.minThreatRange || distance > cfg.maxThreatRange) return;
        if (DodgeController::Get().TryExecuteDodge(npc, 6, -1.0f, 0.0f, 0, true)) {
            st.cooldown = cfg.npcCooldownSeconds;
        }
    }
}
