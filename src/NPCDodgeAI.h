#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    class NPCDodgeAI {
    public:
        static NPCDodgeAI& Get();

        void Update(float deltaSec);
        void OnActorUpdate(Actor* npc, Actor* target, float distance);

    private:
        struct NPCState {
            float cooldown = 0.0f;
            float tickAccum = 0.0f;
        };

        bool IsBlacklisted(Actor* npc) const;
        int ChooseDirectionByStyle(Actor* npc) const;

        std::unordered_map<std::uint32_t, NPCState> m_states;
    };

}
