#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    // Lightweight NPC Dodge AI (no IdleHack ESP).
    // Evaluates only within real weapon/projectile range, throttled per actor.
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
