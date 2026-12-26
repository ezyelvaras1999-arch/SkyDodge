#pragma once
#include "pch.h"

namespace SkyDodgeLE {

    struct EventProfile {
        std::string name = "tk_dodge.ini";
        std::string dirEvents[8]{
            "TKDodgeForward", "TKDodgeForward", "TKDodgeRight", "TKDodgeBack",
            "TKDodgeBack",    "TKDodgeBack",    "TKDodgeLeft",  "TKDodgeForward"
        };
        std::string stopEvent = "TKDodgeStop";
        std::string stepVar = "bIsStepDodge";
    };

    struct Settings {
        // Controls
        std::uint32_t dodgeKeyKeyboard = 56;
        std::uint32_t dodgeKeyGamepad = 0;
        bool enableSprintTap = true;
        float sprintTapThreshold = 0.22f;
        bool enableDoubleTapSprint = false;
        float doubleTapWindow = 0.28f;
        float inputBufferTime = 0.20f;

        // Dodge
        bool stepDodgeDefault = true;
        bool enableDodgeInPlace = true;
        int defaultDirection = 4; // 4 = Back
        bool enable8WayDodge = true;
        int directionMode = 0;            // 0=Input, 1=Camera, 2=Character, 3=Original
        int diagonalFallbackMode = 0;     // 0=4-way, 1=same profile generic, 2=fallback profile
        std::string fallbackProfileName = "tk_dodge.ini";
        bool enableMultiDodge = true;
        int maxMultiDodges = 2;
        float multiDodgeDelay = 0.22f;
        bool allowChainRedirect = true;
        bool interruptSpellCast = true;
        bool allowDodgeWithWeaponSheathed = false;
        bool allowAttackCancel = true;
        bool allowPowerAttackCancel = true;
        bool useStaminaPercent = true;
        float staminaCostStep = 12.0f;
        float staminaCostRoll = 18.0f;
        float staminaCostDash = 15.0f;
        bool noStaminaRegenDuringDodge = true;
        std::string requiredPerk;

        // IFrames (NO HP restore)
        int iFrameMode = 0; // 0 = pre-hit immunity, 1 = temporary SetGhost
        float stepIFrameStart = 0.02f;
        float stepIFrameDuration = 0.28f;
        float rollIFrameStart = 0.04f;
        float rollIFrameDuration = 0.36f;
        float dashIFrameStart = 0.02f;
        float dashIFrameDuration = 0.30f;
        bool enablePerfectDodge = true;
        float perfectDodgeWindow = 0.16f;
        float watchdogMaxSeconds = 1.25f;

        // Orbit Dodge
        bool enableOrbitDodge = true;
        float speedMultForward = 1.00f;
        float speedMultSide = 1.05f;
        float speedMultBackward = 1.00f;
        bool analogDodge = false;

        // Dodge Attack
        bool enableNativeDodgeAttack = true;
        float attackDelay = 0.42f;
        std::uint32_t powerAttackKeyboard = 45;
        std::uint32_t powerAttackGamepad = 0;
        bool bowQuickReady = true;

        // Compatibility (incl. Super Dodge dynamic switching)
        std::string eventProfileName = "tk_dodge.ini";
        bool enableDynamicSystemSwitch = true;
        bool autoDetectWeaponProfile = true;
        bool enableBDI = true;
        bool enableKeytraceSync = true;
        EventProfile profile;
        EventProfile fallbackProfile;

        // NPC AI
        bool enableNPCDodge = true;
        int npcTickMs = 100;
        float minThreatRange = 60.0f;
        float maxThreatRange = 280.0f;
        float npcCooldownSeconds = 1.80f;
        float npcBaseDodgeChance = 0.30f;
        bool scaleStaminaByArmorWeight = true;
        bool enableNPCDodgeAttack = true;
        float npcDodgeAttackChance = 0.25f;
        std::string blacklistPerks;
        std::string blacklistKeywords;

        // Debug
        int logLevel = 2;
    };

    class Config {
    public:
        static Config& Get();
        bool Load();
        bool SwitchProfileRuntime(const std::string& profileFile);
        const Settings& Data() const { return m_settings; }

    private:
        bool LoadProfileInto(const std::string& profileFile, EventProfile& outProfile);
        Settings m_settings;
    };

}
