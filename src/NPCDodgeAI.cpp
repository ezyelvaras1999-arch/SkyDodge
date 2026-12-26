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

        if (distance < cfg.minThreatRange || distance > cfg.maxThreatRange) return;

        const int dir8 = ChooseDirectionByStyle(npc);
        if (DodgeController::Get().TryExecuteDodge(npc, dir8, 0.0f, 0.0f, 0, true)) {
            st.cooldown = cfg.npcCooldownSeconds;
        }
    }

    bool NPCDodgeAI::IsBlacklisted(Actor* npc) const {
        (void)npc;
        return false;
    }

    int NPCDodgeAI::ChooseDirectionByStyle(Actor* npc) const {
        (void)npc;
        return 6; // Default sidestep Left
    }

}
