#include "Config.h"

namespace SkyDodgeLE {

    Config& Config::Get() {
        static Config instance;
        return instance;
    }

    const char* Config::ProfileFileByIndex(int index) {
        switch (index) {
            case 0: return "tk_dodge.ini";
            case 1: return "dmco.ini";
            case 2: return "tudm.ini";
            case 3: return "dodge_for_all.ini";
            case 4: return "skydodge.ini";
            default: return "skydodge.ini";
        }
    }

    bool Config::Load(const char* explicitPath) {
        CSimpleIniA ini;
        ini.SetUnicode();

        const char* path = (explicitPath && explicitPath[0]) ? explicitPath : "Data/SKSE/Plugins/SkyDodgeLE.ini";
        if (ini.LoadFile(path) < 0) {
            _WARNING("SkyDodgeLE: could not load %s, using defaults.", path);
            return false;
        }

        auto& s = m_settings;
        s.dodgeKeyKeyboard = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeKeyKeyboard", s.dodgeKeyKeyboard));
        s.dodgeKeyGamepad = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeKeyGamepad", s.dodgeKeyGamepad));
        s.enableSprintTap = ini.GetBoolValue("Controls", "EnableSprintTap", s.enableSprintTap);
        s.sprintTapThreshold = static_cast<float>(ini.GetDoubleValue("Controls", "SprintTapThreshold", s.sprintTapThreshold));
        s.enableDoubleTapSprint = ini.GetBoolValue("Controls", "EnableDoubleTapSprint", s.enableDoubleTapSprint);
        s.doubleTapWindow = static_cast<float>(ini.GetDoubleValue("Controls", "DoubleTapWindow", s.doubleTapWindow));
        s.inputBufferTime = static_cast<float>(ini.GetDoubleValue("Controls", "InputBufferTime", s.inputBufferTime));

        s.stepDodgeDefault = ini.GetBoolValue("Dodge", "StepDodgeDefault", s.stepDodgeDefault);
        s.enableDodgeInPlace = ini.GetBoolValue("Dodge", "EnableDodgeInPlace", s.enableDodgeInPlace);
        s.defaultDirection = static_cast<int>(ini.GetLongValue("Dodge", "DefaultDirection", s.defaultDirection));
        s.enable8WayDodge = ini.GetBoolValue("Dodge", "Enable8WayDodge", s.enable8WayDodge);
        s.directionMode = static_cast<int>(ini.GetLongValue("Dodge", "DirectionMode", s.directionMode));
        s.diagonalFallbackMode = static_cast<int>(ini.GetLongValue("Dodge", "DiagonalFallbackMode", s.diagonalFallbackMode));
        s.fallbackProfileName = ini.GetValue("Dodge", "FallbackProfile", s.fallbackProfileName.c_str());
        s.enableMultiDodge = ini.GetBoolValue("Dodge", "EnableMultiDodge", s.enableMultiDodge);
        s.maxMultiDodges = static_cast<int>(ini.GetLongValue("Dodge", "MaxMultiDodges", s.maxMultiDodges));
        s.multiDodgeDelay = static_cast<float>(ini.GetDoubleValue("Dodge", "MultiDodgeDelay", s.multiDodgeDelay));
        s.allowChainRedirect = ini.GetBoolValue("Dodge", "AllowChainRedirect", s.allowChainRedirect);
        s.interruptSpellCast = ini.GetBoolValue("Dodge", "InterruptSpellCast", s.interruptSpellCast);
        s.allowDodgeWithWeaponSheathed = ini.GetBoolValue("Dodge", "AllowDodgeWithWeaponSheathed", s.allowDodgeWithWeaponSheathed);
        s.allowAttackCancel = ini.GetBoolValue("Dodge", "AllowAttackCancel", s.allowAttackCancel);
        s.allowPowerAttackCancel = ini.GetBoolValue("Dodge", "AllowPowerAttackCancel", s.allowPowerAttackCancel);
        s.useStaminaPercent = ini.GetBoolValue("Dodge", "UseStaminaPercent", s.useStaminaPercent);
        s.staminaCostStep = static_cast<float>(ini.GetDoubleValue("Dodge", "StaminaCostStep", s.staminaCostStep));
        s.staminaCostRoll = static_cast<float>(ini.GetDoubleValue("Dodge", "StaminaCostRoll", s.staminaCostRoll));
        s.staminaCostDash = static_cast<float>(ini.GetDoubleValue("Dodge", "StaminaCostDash", s.staminaCostDash));
        s.noStaminaRegenDuringDodge = ini.GetBoolValue("Dodge", "NoStaminaRegenDuringDodge", s.noStaminaRegenDuringDodge);
        s.requiredPerk = ini.GetValue("Dodge", "RequiredPerk", "");

        s.iFrameMode = static_cast<int>(ini.GetLongValue("IFrames", "iFrameMode", s.iFrameMode));
        s.stepIFrameStart = static_cast<float>(ini.GetDoubleValue("IFrames", "StepIFrameStart", s.stepIFrameStart));
        s.stepIFrameDuration = static_cast<float>(ini.GetDoubleValue("IFrames", "StepIFrameDuration", s.stepIFrameDuration));
        s.rollIFrameStart = static_cast<float>(ini.GetDoubleValue("IFrames", "RollIFrameStart", s.rollIFrameStart));
        s.rollIFrameDuration = static_cast<float>(ini.GetDoubleValue("IFrames", "RollIFrameDuration", s.rollIFrameDuration));
        s.dashIFrameStart = static_cast<float>(ini.GetDoubleValue("IFrames", "DashIFrameStart", s.dashIFrameStart));
        s.dashIFrameDuration = static_cast<float>(ini.GetDoubleValue("IFrames", "DashIFrameDuration", s.dashIFrameDuration));
        s.enablePerfectDodge = ini.GetBoolValue("IFrames", "EnablePerfectDodge", s.enablePerfectDodge);
        s.perfectDodgeWindow = static_cast<float>(ini.GetDoubleValue("IFrames", "PerfectDodgeWindow", s.perfectDodgeWindow));
        s.watchdogMaxSeconds = static_cast<float>(ini.GetDoubleValue("IFrames", "WatchdogMaxSeconds", s.watchdogMaxSeconds));

        s.enableOrbitDodge = ini.GetBoolValue("OrbitDodge", "EnableOrbitDodge", s.enableOrbitDodge);
        s.speedMultForward = static_cast<float>(ini.GetDoubleValue("OrbitDodge", "SpeedMultForward", s.speedMultForward));
        s.speedMultSide = static_cast<float>(ini.GetDoubleValue("OrbitDodge", "SpeedMultSide", s.speedMultSide));
        s.speedMultBackward = static_cast<float>(ini.GetDoubleValue("OrbitDodge", "SpeedMultBackward", s.speedMultBackward));
        s.analogDodge = ini.GetBoolValue("OrbitDodge", "AnalogDodge", s.analogDodge);

        s.enableNativeDodgeAttack = ini.GetBoolValue("DodgeAttack", "EnableNativeDodgeAttack", s.enableNativeDodgeAttack);
        s.attackDelay = static_cast<float>(ini.GetDoubleValue("DodgeAttack", "AttackDelay", s.attackDelay));
        s.powerAttackKeyboard = static_cast<std::uint32_t>(ini.GetLongValue("DodgeAttack", "PowerAttackKeyboard", s.powerAttackKeyboard));
        s.powerAttackGamepad = static_cast<std::uint32_t>(ini.GetLongValue("DodgeAttack", "PowerAttackGamepad", s.powerAttackGamepad));
        s.bowQuickReady = ini.GetBoolValue("DodgeAttack", "BowQuickReady", s.bowQuickReady);

        s.eventProfileIndex = static_cast<int>(ini.GetLongValue("Compatibility", "EventProfileIndex", s.eventProfileIndex));
        s.eventProfileName = ini.GetValue("Compatibility", "EventProfile", ProfileFileByIndex(s.eventProfileIndex));
        s.enableDynamicSystemSwitch = ini.GetBoolValue("Compatibility", "EnableDynamicSystemSwitch", s.enableDynamicSystemSwitch);
        s.autoDetectWeaponProfile = ini.GetBoolValue("Compatibility", "AutoDetectWeaponProfile", s.autoDetectWeaponProfile);
        s.enableBDI = ini.GetBoolValue("Compatibility", "EnableBDI", s.enableBDI);
        s.enableKeytraceSync = ini.GetBoolValue("Compatibility", "EnableKeytraceSync", s.enableKeytraceSync);

        LoadProfileInto(s.eventProfileName, s.profile);
        LoadProfileInto(s.fallbackProfileName, s.fallbackProfile);

        s.enableNPCDodge = ini.GetBoolValue("NPCAI", "EnableNPCDodge", s.enableNPCDodge);
        s.npcTickMs = static_cast<int>(ini.GetLongValue("NPCAI", "TickMs", s.npcTickMs));
        s.minThreatRange = static_cast<float>(ini.GetDoubleValue("NPCAI", "MinThreatRange", s.minThreatRange));
        s.maxThreatRange = static_cast<float>(ini.GetDoubleValue("NPCAI", "MaxThreatRange", s.maxThreatRange));
        s.npcCooldownSeconds = static_cast<float>(ini.GetDoubleValue("NPCAI", "CooldownSeconds", s.npcCooldownSeconds));
        s.npcBaseDodgeChance = static_cast<float>(ini.GetDoubleValue("NPCAI", "BaseDodgeChance", s.npcBaseDodgeChance));
        s.scaleStaminaByArmorWeight = ini.GetBoolValue("NPCAI", "ScaleStaminaByArmorWeight", s.scaleStaminaByArmorWeight);
        s.enableNPCDodgeAttack = ini.GetBoolValue("NPCAI", "EnableNPCDodgeAttack", s.enableNPCDodgeAttack);
        s.npcDodgeAttackChance = static_cast<float>(ini.GetDoubleValue("NPCAI", "NPCDodgeAttackChance", s.npcDodgeAttackChance));
        s.blacklistPerks = ini.GetValue("NPCAI", "BlacklistPerks", "");
        s.blacklistKeywords = ini.GetValue("NPCAI", "BlacklistKeywords", "");

        s.logLevel = static_cast<int>(ini.GetLongValue("Debug", "LogLevel", s.logLevel));
        _MESSAGE("SkyDodgeLE: config loaded (profile=%s, iFrameMode=%d, stepDefault=%d, key=%u, sprintTap=%d).",
            s.eventProfileName.c_str(), s.iFrameMode, s.stepDodgeDefault ? 1 : 0, s.dodgeKeyKeyboard, s.enableSprintTap ? 1 : 0);
        return true;
    }

    bool Config::SwitchProfileRuntime(const std::string& profileFile) {
        if (!m_settings.enableDynamicSystemSwitch) return false;
        EventProfile next;
        if (!LoadProfileInto(profileFile, next)) return false;
        m_settings.profile = next;
        m_settings.eventProfileName = profileFile;
        _MESSAGE("SkyDodgeLE: switched active profile to %s.", profileFile.c_str());
        return true;
    }

    bool Config::LoadProfileInto(const std::string& profileFile, EventProfile& outProfile) {
        CSimpleIniA p;
        p.SetUnicode();
        const std::string fullPath = "Data/SKSE/Plugins/SkyDodgeLE/profiles/" + profileFile;
        if (p.LoadFile(fullPath.c_str()) < 0) {
            _WARNING("SkyDodgeLE: profile %s not found.", fullPath.c_str());
            return false;
        }

        outProfile.name = profileFile;
        const char* keys[8] = {
            "Forward", "ForwardRight", "Right", "BackRight",
            "Back", "BackLeft", "Left", "ForwardLeft"
        };
        for (int i = 0; i < 8; ++i) {
            outProfile.dirEvents[i] = p.GetValue("Events", keys[i], outProfile.dirEvents[i].c_str());
            outProfile.rollEvents[i] = p.GetValue("RollEvents", keys[i], outProfile.dirEvents[i].c_str());
        }
        outProfile.stopEvent = p.GetValue("Events", "Stop", outProfile.stopEvent.c_str());
        outProfile.stepVar = p.GetValue("Events", "StepVar", outProfile.stepVar.c_str());
        return true;
    }

}
