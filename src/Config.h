#pragma once
#include "pch.h"

#include <mutex>

namespace SkyDodgeLE {

    struct EventProfile {
        std::string name = "skydodge.ini";
        std::string dirEvents[8]{
            "SD_StepF", "SD_StepFR", "SD_StepR", "SD_StepBR",
            "SD_StepB", "SD_StepBL", "SD_StepL", "SD_StepFL"
        };
        std::string rollEvents[8]{
            "SD_RollF", "SD_RollFR", "SD_RollR", "SD_RollBR",
            "SD_RollB", "SD_RollBL", "SD_RollL", "SD_RollFL"
        };
        std::string stopEvent = "SD_DodgeStop";
        std::string stepVar = "SD_DodgeType";
    };

    struct Settings {
        bool modEnabled = true;
        // 0 = Auto (Native se houver clips, senao Nemesis), 1 = Native (PoseDriver32), 2 = Nemesis (Behavior)
        int dodgeBackend = 0;

        // Controls (device: 0=Keyboard, 1=Mouse, 2=Gamepad)
        int dodgeDevice = 0;
        std::uint32_t dodgeKeyKeyboard = 56;
        std::uint32_t dodgeKeyMouse = 0;
        std::uint32_t dodgeKeyGamepad = 0;

        int toggleStyleDevice = 0;
        std::uint32_t dodgeStyleToggleKey = 34; // G

        int sneakKey = 42; // LShift (TUDM-style Sneak key swap target)
        bool gamepadCompat = false;
        int sneakStyle = 0; // 0=Style 1, 1=Style 2

        bool enableSprintTap = true;
        float sprintTapThreshold = 0.22f;
        bool enableDoubleTapSprint = false;
        float doubleTapWindow = 0.28f;
        float inputBufferTime = 0.20f;

        // TUDM MCM Dodge Styles & Speed Penalty
        int combatDodgeStyle = 0;   // 0=Roll+Sidestep, 1=Roll only, 2=Sidestep only
        int defaultDodgeStyle = 0;  // 0=Last used, 1=Roll only, 2=Sidestep only
        bool lockDefaultStyle = false;
        int dodgeSpeedMethod = 0;   // 0=Weight, 1=Armor, 2=Disabled
        float speedPenaltyRatio = 0.35f;

        bool stepDodgeDefault = true;
        bool enableDodgeInPlace = true;
        int defaultDirection = 4;
        bool enable8WayDodge = true;
        int directionMode = 0;
        int diagonalFallbackMode = 0;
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

        int iFrameMode = 0;
        float stepIFrameStart = 0.02f;
        float stepIFrameDuration = 0.28f;
        float rollIFrameStart = 0.04f;
        float rollIFrameDuration = 0.36f;
        float dashIFrameStart = 0.02f;
        float dashIFrameDuration = 0.30f;
        bool enablePerfectDodge = true;
        float perfectDodgeWindow = 0.16f;
        float watchdogMaxSeconds = 1.25f;

        bool enableOrbitDodge = true;
        float speedMultForward = 1.00f;
        float speedMultSide = 1.05f;
        float speedMultBackward = 1.00f;
        bool analogDodge = false;

        bool enableNativeDodgeAttack = true;
        float attackDelay = 0.42f;
        std::uint32_t powerAttackKeyboard = 45;
        std::uint32_t powerAttackGamepad = 0;
        bool bowQuickReady = true;

        int eventProfileIndex = 4;
        std::string eventProfileName = "skydodge.ini";
        bool enableDynamicSystemSwitch = true;
        bool autoDetectWeaponProfile = true;
        bool enableBDI = true;
        bool enableKeytraceSync = true;
        EventProfile profile;
        EventProfile fallbackProfile;

        bool enableNPCDodge = true;
        bool npcInvincibleFrame = true;
        int npcFrequency = 2; // 0=Not frequent, 1=Moderate, 2=Frequent, 3=Very frequent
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

        bool enableLog = true;
        int logLevel = 1;
    };

    class Config {
    public:
        static Config& Get();
        void SetIniPath(const char* path);
        const char* GetIniPath() const { return m_iniPath.c_str(); }
        bool Load(const char* explicitPath = nullptr);
        bool Save();
        void ResetDefaults();
        bool SwitchProfileRuntime(const std::string& profileFile);
        static const char* ProfileFileByIndex(int index);
        Settings& Mutable() { return m_settings; }
        const Settings& Data() const { return m_settings; }
        Settings Snapshot() const {
            std::lock_guard<std::mutex> lock(m_lock);
            return m_settings;
        }

    private:
        bool LoadProfileInto(const std::string& profileFile, EventProfile& outProfile);
        mutable std::mutex m_lock;
        std::string m_iniPath = "Data/SKSE/Plugins/SkyDodgeLE.ini";
        Settings m_settings;
    };

}
