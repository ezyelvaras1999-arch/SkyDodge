#pragma once
#include "pch.h"
#include "BDIInterface.h"

namespace SkyDodgeLE {

    enum class DodgeState : std::uint8_t {
        Idle = 0,
        Step,
        Roll,
        Dash,
        DodgeAttack,
        Recover
    };

    class DodgeController {
    public:
        static DodgeController& Get();

        void Update(float deltaSec);
        bool TryExecuteDodge(Actor* actor, int dir8, float dirX, float dirY, int dodgeType, bool isNPC = false);
        void NotifyDodgeStop(Actor* actor);
        void NotifyDodgeAttack(Actor* actor, bool isPowerAttack);

        DodgeState GetPlayerState() const { return m_playerState; }

    private:
        bool CanDodge(Actor* actor, int dodgeType, bool isNPC) const;
        float ComputeStaminaCost(Actor* actor, int dodgeType, bool isNPC) const;
        void ApplyOrbitDisplacement(Actor* actor, int dir8, float deltaSec);
        const char* ResolveEventForDirection(int dir8) const;
        void AutoDetectProfileForWeapon(Actor* actor);

        DodgeState m_playerState = DodgeState::Idle;
        float m_stateElapsed = 0.0f;
        int m_chainCount = 0;
        int m_activeDir8 = 4;
        std::string m_savedPreferredProfile;
    };

}
