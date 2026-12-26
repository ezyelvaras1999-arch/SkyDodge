#include "DodgeController.h"
#include "Config.h"
#include "IFrameManager.h"
#include "InputHandler.h"

namespace SkyDodgeLE {

    DodgeController& DodgeController::Get() {
        static DodgeController instance;
        return instance;
    }

    void DodgeController::Update(float deltaSec) {
        InputHandler::Get().Update(deltaSec);
        IFrameManager::Get().Update(deltaSec);

        if (m_playerState != DodgeState::Idle) {
            m_stateElapsed += deltaSec;
            if (Config::Get().Data().enableOrbitDodge) {
                // TODO: pass real PlayerCharacter*
                ApplyOrbitDisplacement(nullptr, m_activeDir8, deltaSec);
            }
        }

        if (InputHandler::Get().ConsumeDodgeRequest()) {
            float dx = 0.0f, dy = -1.0f;
            const int dir8 = InputHandler::Get().GetDirection8(dx, dy);
            const int dodgeType = Config::Get().Data().stepDodgeDefault ? 0 : 1;
            // TODO: pass PlayerCharacter* singleton from SKSE 1.7.3 (g_thePlayer)
            TryExecuteDodge(nullptr, dir8, dx, dy, dodgeType, false);
        }
    }

    bool DodgeController::TryExecuteDodge(Actor* actor, int dir8, float dirX, float dirY, int dodgeType, bool isNPC) {
        if (!actor || !CanDodge(actor, isNPC)) {
            return false;
        }

        const auto& cfg = Config::Get().Data();
        const int clampedDir = std::clamp(dir8, 0, 7);

        if (cfg.interruptSpellCast) {
            BDIInterface::SendGraphEvent(actor, "CastStop");
        }

        DodgeGraphVars vars;
        vars.inDodge = true;
        vars.isStepDodge = (dodgeType == 0);
        vars.isPerfDodge = false;
        vars.dodgeDir8 = clampedDir;
        vars.dodgeDirX = dirX;
        vars.dodgeDirY = dirY;
        vars.dodgeType = dodgeType;
        BDIInterface::SyncGraphVars(actor, vars);

        float iStart = cfg.stepIFrameStart;
        float iDur = cfg.stepIFrameDuration;
        if (dodgeType == 1) {
            iStart = cfg.rollIFrameStart;
            iDur = cfg.rollIFrameDuration;
        } else if (dodgeType == 2) {
            iStart = cfg.dashIFrameStart;
            iDur = cfg.dashIFrameDuration;
        }
        IFrameManager::Get().Activate(actor, iStart, iDur);

        const std::string& ev = cfg.profile.dirEvents[clampedDir];
        BDIInterface::SendGraphEvent(actor, ev.c_str());
        BDIInterface::SendGraphEvent(actor, "Dodged");

        if (!isNPC) {
            m_playerState = (dodgeType == 1) ? DodgeState::Roll :
                            (dodgeType == 2) ? DodgeState::Dash : DodgeState::Step;
            m_stateElapsed = 0.0f;
            m_activeDir8 = clampedDir;
            m_chainCount++;
        }

        (void)ComputeStaminaCost(actor, dodgeType, isNPC);
        return true;
    }

    void DodgeController::NotifyDodgeStop(Actor* actor) {
        if (!actor) return;
        IFrameManager::Get().Clear(actor);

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

    bool DodgeController::CanDodge(Actor* actor, bool isNPC) const {
        if (!actor) return false;
        // TODO (Skyrim LE 1.9.32.0): Check onGround, !menuOpen, stamina >= cost,
        // !overEncumbered, weapon sheathed rule, requiredPerk, attack cancel rules.
        (void)isNPC;
        return true;
    }

    float DodgeController::ComputeStaminaCost(Actor* actor, int dodgeType, bool isNPC) const {
        const auto& cfg = Config::Get().Data();
        float cost = (dodgeType == 1) ? cfg.staminaCostRoll :
                     (dodgeType == 2) ? cfg.staminaCostDash : cfg.staminaCostStep;
        if (isNPC && cfg.scaleStaminaByArmorWeight) {
            // TODO: Scale cost by equipped armor weight class so heavy NPCs don't spam rolls.
        }
        (void)actor;
        return cost;
    }

    void DodgeController::ApplyOrbitDisplacement(Actor* actor, int dir8, float deltaSec) {
        // When dodging Left (6) or Right (2) with a locked target, apply gentle arc yaw
        // around the target (Orbit Dodge And Attack behavior).
        if (!actor || (dir8 != 2 && dir8 != 6)) return;
        (void)deltaSec;
    }

}
