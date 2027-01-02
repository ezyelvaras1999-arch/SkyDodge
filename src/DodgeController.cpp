#include "DodgeController.h"
#include "Config.h"
#include "IFrameManager.h"
#include "InputHandler.h"
#include "NPCDodgeAI.h"
#include "pose/PoseDriver32.h"

namespace SkyDodgeLE {

    namespace {
        constexpr UInt32 kActorValue_Stamina = 26;

        bool IsReadablePtr(const void* addr, std::size_t len) {
            if (!addr || len == 0) return false;
            const uintptr_t p = reinterpret_cast<uintptr_t>(addr);
            if (p < 0x00010000u || p + len < p) return false;
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
            if (mbi.State != MEM_COMMIT) return false;
            if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
            return (p + len) <= (reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize);
        }

        // Verified TESV.exe 1.9.32.0.8 camera state check (FreeClimb_LE/Engine.h):
        //   6=Furniture, 7=VATS, 8=Bleedout, 10=Horse, 11=Dragon
        bool IsInBlockedCameraState() {
            void* const* pCam = reinterpret_cast<void* const*>(0x012E7288u);
            if (!IsReadablePtr(pCam, sizeof(void*)) || !*pCam) return false;
            const UInt8* cam = reinterpret_cast<const UInt8*>(*pCam);
            if (!IsReadablePtr(cam + 0x20, sizeof(void*))) return false;
            const UInt8* state = *reinterpret_cast<const UInt8* const*>(cam + 0x20);
            if (!state || !IsReadablePtr(state + 0x0C, sizeof(UInt32))) return false;
            const UInt32 id = *reinterpret_cast<const UInt32*>(state + 0x0C);
            return (id == 6u || id == 7u || id == 8u || id == 10u || id == 11u);
        }

        // Verified TESV.exe 1.9.32.0.8 AIProcess::UpdateRegenDelay (FreeClimb_LE/Engine.h)
        void DelayStaminaRegen(Actor* actor, float delaySec) {
            if (!actor || !IsReadablePtr(actor, 0x8C)) return;
            void* process = *reinterpret_cast<void**>(reinterpret_cast<UInt8*>(actor) + 0x88);
            if (!process) return;
            __try {
                typedef void (__thiscall *RegenDelayFn)(void*, UInt32, float);
                reinterpret_cast<RegenDelayFn>(0x006FCC90u)(process, kActorValue_Stamina, delaySec);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }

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
            if (m_hasPendingStamina) {
                m_pendingStaminaTimer += deltaSec;
                if (SkyDodgeLE::Pose::PoseDriver32::Get().HasWrittenPoseSinceStart(player->formID)) {
                    if (m_pendingStaminaCost > 0.0f) {
                        RestoreAV(player, kActorValue_Stamina, -m_pendingStaminaCost);
                    }
                    const auto& cfg = Config::Get().Data();
                    float iStart = cfg.stepIFrameStart;
                    float iDur = cfg.stepIFrameDuration;
                    if (m_pendingDodgeType == 1) { iStart = cfg.rollIFrameStart; iDur = cfg.rollIFrameDuration; }
                    else if (m_pendingDodgeType == 2) { iStart = cfg.dashIFrameStart; iDur = cfg.dashIFrameDuration; }
                    IFrameManager::Get().Activate(player->formID, iStart, iDur);
                    m_hasPendingStamina = false;
                } else if (m_pendingStaminaTimer >= 0.15f) {
                    // Pose never fired on player's skeleton -> cancel silently with ZERO stamina spent!
                    _MESSAGE("SkyDodgeLE: Native dodge cancelled (no pose frame written in 150ms, 0 stamina spent).");
                    m_hasPendingStamina = false;
                    NotifyDodgeStop(player);
                    return;
                }
            }
            if (SkyDodgeLE::Pose::PoseDriver32::Get().IsActorPlaying(player->formID)) {
                if (!m_hasPendingStamina) {
                    const bool isRoll = (m_playerState == DodgeState::Roll);
                    SkyDodgeLE::Pose::PoseDriver32::Get().ApplyRootVelocity(player, deltaSec, m_activeDir8, isRoll, 1.0f);
                    if (Config::Get().Data().noStaminaRegenDuringDodge) {
                        DelayStaminaRegen(player, 0.25f);
                    }
                }
            }
            if (m_stateElapsed >= Config::Get().Data().watchdogMaxSeconds) {
                NotifyDodgeStop(player);
            }
        }

        if (InputHandler::Get().ConsumeSneakRequest()) {
            bool isSneaking = false;
            BDIInterface::GetGraphVarBool(player, "IsSneaking", isSneaking);
            const char* evSneak = isSneaking ? "SneakStop" : "SneakStart";
            const bool okSneak = BDIInterface::SendGraphEvent(player, evSneak);
            _MESSAGE("SkyDodgeLE: Sneak swap -> '%s' (ok=%d).", evSneak, okSneak ? 1 : 0);
        }

        if (InputHandler::Get().ConsumeAttackRequest()) {
            if (m_playerState != DodgeState::Idle && m_playerState != DodgeState::DodgeAttack) {
                NotifyDodgeAttack(player, false);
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
        const bool isTudmProf = (cfg.eventProfileName.find("tudm") != std::string::npos) ||
                                (cfg.eventProfileName.find("TUDM") != std::string::npos);
        const bool tryNative = (cfg.dodgeBackend == 1) || (cfg.dodgeBackend == 0 && !isTudmProf);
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
            bool castL = false, castR = false;
            BDIInterface::GetGraphVarBool(actor, "IsCastingLeft", castL);
            BDIInterface::GetGraphVarBool(actor, "IsCastingRight", castR);
            if (castL || castR) {
                BDIInterface::SendGraphEvent(actor, "CastStop");
            }
        }

        const float cost = ComputeStaminaCost(actor, dodgeType, isNPC);
        if (usedPoseDriver && !isNPC) {
            // Do NOT spend stamina until HookHkbGenerate confirms a pose frame was actually written!
            m_pendingStaminaCost = cost;
            m_pendingStaminaTimer = 0.0f;
            m_pendingDodgeType = dodgeType;
            m_hasPendingStamina = true;
            BDIInterface::SyncGraphVars(actor, vars);
        } else {
            if (cost > 0.0f) {
                RestoreAV(actor, kActorValue_Stamina, -cost);
            }
            float iStart = cfg.stepIFrameStart;
            float iDur = cfg.stepIFrameDuration;
            if (dodgeType == 1) { iStart = cfg.rollIFrameStart; iDur = cfg.rollIFrameDuration; }
            else if (dodgeType == 2) { iStart = cfg.dashIFrameStart; iDur = cfg.dashIFrameDuration; }
            IFrameManager::Get().Activate(actor->formID, iStart, iDur);
        }

        _MESSAGE("SkyDodgeLE: dodge dir=%d event='%s' ACCEPTED [%s] (cost=%.1f mode=%d deferred=%d).",
            clampedDir, ev, usedPoseDriver ? "PoseDriver32" : "Behavior", cost, cfg.iFrameMode,
            (usedPoseDriver && !isNPC) ? 1 : 0);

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
        m_hasPendingStamina = false;
        m_pendingStaminaCost = 0.0f;
        m_pendingStaminaTimer = 0.0f;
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
        m_hasPendingStamina = false;
        m_pendingStaminaCost = 0.0f;
        m_pendingStaminaTimer = 0.0f;
    }

    bool DodgeController::CanDodge(Actor* actor, int dodgeType, bool isNPC) const {
        if (!actor) return false;
        const auto& cfg = Config::Get().Data();
        if (!isNPC && InputHandler::IsAnyMenuOpen()) return false;
        if (!isNPC && IsInBlockedCameraState()) return false;
        if (IsReadablePtr(actor, 0x70)) {
            const UInt32 flags1 = *reinterpret_cast<const UInt32*>(reinterpret_cast<const UInt8*>(actor) + 0x68);
            const UInt32 flags2 = *reinterpret_cast<const UInt32*>(reinterpret_cast<const UInt8*>(actor) + 0x6C);
            const UInt32 sitSleep = (flags1 >> 14) & 0x0Fu;
            const UInt32 lifeState = (flags1 >> 21) & 0x0Fu;
            const UInt32 knockState = (flags1 >> 25) & 0x07u;
            const bool swimming = (flags1 & (1u << 10)) != 0u;
            const bool staggered = (flags2 & (1u << 13)) != 0u;
            if (sitSleep != 0u || lifeState != 0u || knockState != 0u || swimming || staggered) return false;
        }
        bool isRiding = false;
        if (BDIInterface::GetGraphVarBool(actor, "IsRiding", isRiding) && isRiding) return false;
        if (BDIInterface::GetGraphVarBool(actor, "bIsRiding", isRiding) && isRiding) return false;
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
