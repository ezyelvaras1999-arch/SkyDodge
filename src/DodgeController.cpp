#include "DodgeController.h"
#include "Config.h"
#include "IFrameManager.h"
#include "InputHandler.h"
#include "NPCDodgeAI.h"
#include "pose/PoseDriver32.h"

namespace SkyDodgeLE {

    namespace {
        constexpr UInt32 kActorValue_Stamina = 26;

        void RestoreAV(Actor* actor, UInt32 av, float delta) {
            if (!actor) return;
            __try {
                UInt32 bits = 0;
                memcpy(&bits, &delta, sizeof(bits));
                actor->actorValueOwner.Unk_06(2, av, bits);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }

    DodgeController& DodgeController::Get() {
        static DodgeController instance;
        return instance;
    }

    void DodgeController::Update(float deltaSec) {
        InputHandler::Get().Update(deltaSec);
        IFrameManager::Get().Update(deltaSec);
        NPCDodgeAI::Get().Update(deltaSec);

        PlayerCharacter* player = *g_thePlayer;
        if (!player || !Config::Get().Data().modEnabled) return;

        if (m_playerState != DodgeState::Idle) {
            m_stateElapsed += deltaSec;
            if (SkyDodgeLE::Pose::PoseDriver32::Get().IsActorPlaying(player->formID)) {
                const bool isRoll = (m_playerState == DodgeState::Roll);
                SkyDodgeLE::Pose::PoseDriver32::Get().ApplyRootVelocity(player, deltaSec, m_activeDir8, isRoll, 1.0f);
            }
            if (m_stateElapsed >= Config::Get().Data().watchdogMaxSeconds) {
                NotifyDodgeStop(player);
            }
        }

        if (InputHandler::Get().ConsumeDodgeRequest()) {
            const auto& cfg = Config::Get().Data();
            float dx = 0.0f, dy = -1.0f;
            const int dir8 = InputHandler::Get().GetDirection8(dx, dy);
            int dodgeType = cfg.stepDodgeDefault ? 0 : 1;
            if (cfg.combatDodgeStyle == 1) dodgeType = 1;
            else if (cfg.combatDodgeStyle == 2) dodgeType = 0;
            TryExecuteDodge(player, dir8, dx, dy, dodgeType, false);
        }
    }

    bool DodgeController::TryExecuteDodge(Actor* actor, int dir8, float dirX, float dirY, int dodgeType, bool isNPC) {
        if (!actor || !CanDodge(actor, dodgeType, isNPC)) return false;

        const auto& cfg = Config::Get().Data();
        const int clampedDir = std::clamp(dir8, 0, 7);

        // Realtime backend selection: 0=Auto (Native->Nemesis), 1=Native (PoseDriver32), 2=Nemesis (Behavior).
        bool usedPoseDriver = false;
        const char* ev = (dodgeType == 1 && !cfg.profile.rollEvents[clampedDir].empty())
            ? cfg.profile.rollEvents[clampedDir].c_str()
            : ResolveEventForDirection(clampedDir);
        const bool tryNative = (cfg.dodgeBackend == 0 || cfg.dodgeBackend == 1);
        const bool allowNemesis = (cfg.dodgeBackend == 0 || cfg.dodgeBackend == 2);

        if (cfg.dodgeBackend == 2) {
            SkyDodgeLE::Pose::PoseDriver32::Get().StopDodge(actor->formID, 0.05f);
        }
        if (tryNative && SkyDodgeLE::Pose::PoseDriver32::Get().LoadedClipCount() > 0) {
            SkyDodgeLE::Pose::PosePlayParams32 pp{};
            pp.isRoll = (dodgeType == 1);
            pp.dir8   = clampedDir;
            usedPoseDriver = SkyDodgeLE::Pose::PoseDriver32::Get().StartDodge(actor->formID, pp);
        }
        DodgeGraphVars vars;
        vars.inDodge = true;
        vars.isStepDodge = (dodgeType == 0);
        vars.dodgeDir8 = clampedDir;
        vars.dodgeDirX = dirX;
        vars.dodgeDirY = dirY;
        vars.dodgeType = dodgeType;

        if (!usedPoseDriver) {
            if (!allowNemesis) {
                _MESSAGE("SkyDodgeLE: dodge dir=%d REJECTED (Native backend active, no matching clip loaded).", clampedDir);
                return false;
            }
            // Sync DodgeID / DodgeSpeed / IsDodging BEFORE sending event so TUDM selects the right style immediately.
            BDIInterface::SyncGraphVars(actor, vars);
            // Send animation event FIRST so we NEVER drain stamina when the graph rejects it!
            const bool ok = BDIInterface::SendGraphEvent(actor, ev);
            if (!ok) {
                vars.inDodge = false;
                BDIInterface::SyncGraphVars(actor, vars);
                _MESSAGE("SkyDodgeLE: dodge dir=%d event='%s' REJECTED (no stamina spent, backend=%d, mode=%d).",
                    clampedDir, ev, cfg.dodgeBackend, cfg.iFrameMode);
                return false;
            }
        }

        if (cfg.interruptSpellCast) {
            BDIInterface::SendGraphEvent(actor, "CastStop");
        }

        const float cost = ComputeStaminaCost(actor, dodgeType, isNPC);
        if (cost > 0.0f) {
            RestoreAV(actor, kActorValue_Stamina, -cost);
        }

        if (usedPoseDriver) {
            BDIInterface::SyncGraphVars(actor, vars);
        }

        float iStart = cfg.stepIFrameStart;
        float iDur = cfg.stepIFrameDuration;
        if (dodgeType == 1) { iStart = cfg.rollIFrameStart; iDur = cfg.rollIFrameDuration; }
        else if (dodgeType == 2) { iStart = cfg.dashIFrameStart; iDur = cfg.dashIFrameDuration; }
        IFrameManager::Get().Activate(actor->formID, iStart, iDur);

        _MESSAGE("SkyDodgeLE: dodge dir=%d event='%s' ACCEPTED [%s] (cost=%.1f mode=%d).", clampedDir, ev, usedPoseDriver ? "PoseDriver32" : "Behavior", cost, cfg.iFrameMode);

        if (!isNPC) {
            m_playerState = (dodgeType == 1) ? DodgeState::Roll :
                            (dodgeType == 2) ? DodgeState::Dash : DodgeState::Step;
            m_stateElapsed = 0.0f;
            m_activeDir8 = clampedDir;
            m_chainCount++;
        }
        return true;
    }

    void DodgeController::NotifyDodgeStop(Actor* actor) {
        if (!actor) return;
        IFrameManager::Get().Clear(actor->formID);
        SkyDodgeLE::Pose::PoseDriver32::Get().StopDodge(actor->formID);

        DodgeGraphVars vars;
        vars.inDodge = false;
        BDIInterface::SyncGraphVars(actor, vars);

        m_playerState = DodgeState::Idle;
        m_stateElapsed = 0.0f;
        m_chainCount = 0;
    }

    void DodgeController::NotifyDodgeAttack(Actor* actor, bool isPowerAttack) {
        const auto& cfg = Config::Get().Data();
        if (!actor || !cfg.enableNativeDodgeAttack) return;
        if (m_stateElapsed < cfg.attackDelay) return;
        m_playerState = DodgeState::DodgeAttack;
        BDIInterface::SendGraphEvent(actor, isPowerAttack ? "powerAttackStart" : "attackStart");
    }

    void DodgeController::ForceReset() {
        IFrameManager::Get().ClearAll();
        SkyDodgeLE::Pose::PoseDriver32::Get().ClearAll();
        m_playerState = DodgeState::Idle;
        m_stateElapsed = 0.0f;
        m_chainCount = 0;
    }

    bool DodgeController::CanDodge(Actor* actor, int dodgeType, bool isNPC) const {
        if (!actor) return false;
        const auto& cfg = Config::Get().Data();
        if (!isNPC && InputHandler::IsAnyMenuOpen()) return false;
        if (!isNPC && !cfg.allowDodgeWithWeaponSheathed && !actor->actorState.IsWeaponDrawn()) return false;

        if (!isNPC && m_playerState != DodgeState::Idle) {
            if (!cfg.enableMultiDodge || m_chainCount >= cfg.maxMultiDodges || m_stateElapsed < cfg.multiDodgeDelay) {
                return false;
            }
        }

        const float currentStamina = actor->actorValueOwner.GetCurrent(kActorValue_Stamina);
        return currentStamina >= ComputeStaminaCost(actor, dodgeType, isNPC);
    }

    float DodgeController::ComputeStaminaCost(Actor* actor, int dodgeType, bool isNPC) const {
        const auto& cfg = Config::Get().Data();
        float raw = (dodgeType == 1) ? cfg.staminaCostRoll :
                    (dodgeType == 2) ? cfg.staminaCostDash : cfg.staminaCostStep;
        if (cfg.useStaminaPercent && actor) {
            raw = actor->actorValueOwner.GetMaximum(kActorValue_Stamina) * (raw / 100.0f);
        }
        (void)isNPC;
        return raw;
    }

    const char* DodgeController::ResolveEventForDirection(int dir8) const {
        const auto& cfg = Config::Get().Data();
        const int idx = std::clamp(dir8, 0, 7);
        if ((idx % 2 == 1) && cfg.diagonalFallbackMode == 2) {
            return cfg.fallbackProfile.dirEvents[idx].c_str();
        }
        return cfg.profile.dirEvents[idx].c_str();
    }

}
