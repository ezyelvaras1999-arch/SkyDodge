#include "Config.h"

namespace SkyDodgeLE {

    Config& Config::Get() {
        static Config instance;
        return instance;
    }

    void Config::SetIniPath(const char* path) {
        if (path && path[0]) m_iniPath = path;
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
        const char* path = (explicitPath && explicitPath[0]) ? explicitPath : m_iniPath.c_str();
        if (ini.LoadFile(path) < 0) {
            _WARNING("SkyDodgeLE: could not load %s, using defaults.", path);
            return false;
        }
        std::lock_guard<std::mutex> lock(m_lock);
        m_iniPath = path;

        auto& s = m_settings;
        s.modEnabled = ini.GetBoolValue("General", "ModEnabled", s.modEnabled);
        s.dodgeBackend = static_cast<int>(ini.GetLongValue("Dodge", "DodgeBackend", s.dodgeBackend));

        s.dodgeDevice = static_cast<int>(ini.GetLongValue("Controls", "DodgeDevice", s.dodgeDevice));
        s.dodgeKeyKeyboard = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeKeyKeyboard", s.dodgeKeyKeyboard));
        s.dodgeKeyMouse = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeKeyMouse", s.dodgeKeyMouse));
        s.dodgeKeyGamepad = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeKeyGamepad", s.dodgeKeyGamepad));
        s.toggleStyleDevice = static_cast<int>(ini.GetLongValue("Controls", "ToggleStyleDevice", s.toggleStyleDevice));
        s.dodgeStyleToggleKey = static_cast<std::uint32_t>(ini.GetLongValue("Controls", "DodgeStyleToggleKey", s.dodgeStyleToggleKey));
        s.sneakKey = static_cast<int>(ini.GetLongValue("Controls", "SneakKey", s.sneakKey));
        s.gamepadCompat = ini.GetBoolValue("Controls", "GamepadCompat", s.gamepadCompat);
        s.sneakStyle = static_cast<int>(ini.GetLongValue("Controls", "SneakStyle", s.sneakStyle));
        s.enableSprintTap = ini.GetBoolValue("Controls", "EnableSprintTap", s.enableSprintTap);
        s.sprintTapThreshold = static_cast<float>(ini.GetDoubleValue("Controls", "SprintTapThreshold", s.sprintTapThreshold));
        s.enableDoubleTapSprint = ini.GetBoolValue("Controls", "EnableDoubleTapSprint", s.enableDoubleTapSprint);
        s.doubleTapWindow = static_cast<float>(ini.GetDoubleValue("Controls", "DoubleTapWindow", s.doubleTapWindow));
        s.inputBufferTime = static_cast<float>(ini.GetDoubleValue("Controls", "InputBufferTime", s.inputBufferTime));

        s.combatDodgeStyle = static_cast<int>(ini.GetLongValue("Dodge", "CombatDodgeStyle", s.combatDodgeStyle));
        s.defaultDodgeStyle = static_cast<int>(ini.GetLongValue("Dodge", "DefaultDodgeStyle", s.defaultDodgeStyle));
        s.lockDefaultStyle = ini.GetBoolValue("Dodge", "LockDefaultStyle", s.lockDefaultStyle);
        s.dodgeSpeedMethod = static_cast<int>(ini.GetLongValue("Dodge", "DodgeSpeedMethod", s.dodgeSpeedMethod));
        s.speedPenaltyRatio = static_cast<float>(ini.GetDoubleValue("Dodge", "SpeedPenaltyRatio", s.speedPenaltyRatio));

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
        s.npcInvincibleFrame = ini.GetBoolValue("NPCAI", "NPCInvincibleFrame", s.npcInvincibleFrame);
        s.npcFrequency = static_cast<int>(ini.GetLongValue("NPCAI", "NPCFrequency", s.npcFrequency));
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

        s.enableLog = ini.GetBoolValue("Debug", "EnableLog", s.enableLog);
        s.logLevel = static_cast<int>(ini.GetLongValue("Debug", "LogLevel", s.logLevel));
        _MESSAGE("SkyDodgeLE: config loaded (profile=%s, iFrameMode=%d, style=%d, dev=%d, key=%u, sneakKey=%d, enableLog=%d).",
            s.eventProfileName.c_str(), s.iFrameMode, s.combatDodgeStyle, s.dodgeDevice, s.dodgeKeyKeyboard, s.sneakKey, s.enableLog ? 1 : 0);
        return true;
    }

    bool Config::Save() {
        std::lock_guard<std::mutex> lock(m_lock);
        CSimpleIniA ini;
        ini.SetUnicode();
        ini.LoadFile(m_iniPath.c_str());

        const auto& s = m_settings;
        ini.SetBoolValue("General", "ModEnabled", s.modEnabled);
        ini.SetLongValue("Dodge", "DodgeBackend", s.dodgeBackend);

        ini.SetLongValue("Controls", "DodgeDevice", s.dodgeDevice);
        ini.SetLongValue("Controls", "DodgeKeyKeyboard", s.dodgeKeyKeyboard);
        ini.SetLongValue("Controls", "DodgeKeyMouse", s.dodgeKeyMouse);
        ini.SetLongValue("Controls", "DodgeKeyGamepad", s.dodgeKeyGamepad);
        ini.SetLongValue("Controls", "ToggleStyleDevice", s.toggleStyleDevice);
        ini.SetLongValue("Controls", "DodgeStyleToggleKey", s.dodgeStyleToggleKey);
        ini.SetLongValue("Controls", "SneakKey", s.sneakKey);
        ini.SetBoolValue("Controls", "GamepadCompat", s.gamepadCompat);
        ini.SetLongValue("Controls", "SneakStyle", s.sneakStyle);
        ini.SetBoolValue("Controls", "EnableSprintTap", s.enableSprintTap);
        ini.SetDoubleValue("Controls", "SprintTapThreshold", s.sprintTapThreshold);
        ini.SetBoolValue("Controls", "EnableDoubleTapSprint", s.enableDoubleTapSprint);
        ini.SetDoubleValue("Controls", "DoubleTapWindow", s.doubleTapWindow);
        ini.SetDoubleValue("Controls", "InputBufferTime", s.inputBufferTime);

        ini.SetLongValue("Dodge", "CombatDodgeStyle", s.combatDodgeStyle);
        ini.SetLongValue("Dodge", "DefaultDodgeStyle", s.defaultDodgeStyle);
        ini.SetBoolValue("Dodge", "LockDefaultStyle", s.lockDefaultStyle);
        ini.SetLongValue("Dodge", "DodgeSpeedMethod", s.dodgeSpeedMethod);
        ini.SetDoubleValue("Dodge", "SpeedPenaltyRatio", s.speedPenaltyRatio);
        ini.SetBoolValue("Dodge", "StepDodgeDefault", s.stepDodgeDefault);
        ini.SetBoolValue("Dodge", "EnableDodgeInPlace", s.enableDodgeInPlace);
        ini.SetLongValue("Dodge", "DefaultDirection", s.defaultDirection);
        ini.SetBoolValue("Dodge", "Enable8WayDodge", s.enable8WayDodge);
        ini.SetLongValue("Dodge", "DirectionMode", s.directionMode);
        ini.SetLongValue("Dodge", "DiagonalFallbackMode", s.diagonalFallbackMode);
        ini.SetValue("Dodge", "FallbackProfile", s.fallbackProfileName.c_str());
        ini.SetBoolValue("Dodge", "EnableMultiDodge", s.enableMultiDodge);
        ini.SetLongValue("Dodge", "MaxMultiDodges", s.maxMultiDodges);
        ini.SetDoubleValue("Dodge", "MultiDodgeDelay", s.multiDodgeDelay);
        ini.SetBoolValue("Dodge", "AllowChainRedirect", s.allowChainRedirect);
        ini.SetBoolValue("Dodge", "InterruptSpellCast", s.interruptSpellCast);
        ini.SetBoolValue("Dodge", "AllowDodgeWithWeaponSheathed", s.allowDodgeWithWeaponSheathed);
        ini.SetBoolValue("Dodge", "AllowAttackCancel", s.allowAttackCancel);
        ini.SetBoolValue("Dodge", "AllowPowerAttackCancel", s.allowPowerAttackCancel);
        ini.SetBoolValue("Dodge", "UseStaminaPercent", s.useStaminaPercent);
        ini.SetDoubleValue("Dodge", "StaminaCostStep", s.staminaCostStep);
        ini.SetDoubleValue("Dodge", "StaminaCostRoll", s.staminaCostRoll);
        ini.SetDoubleValue("Dodge", "StaminaCostDash", s.staminaCostDash);
        ini.SetBoolValue("Dodge", "NoStaminaRegenDuringDodge", s.noStaminaRegenDuringDodge);
        ini.SetValue("Dodge", "RequiredPerk", s.requiredPerk.c_str());

        ini.SetLongValue("IFrames", "iFrameMode", s.iFrameMode);
        ini.SetDoubleValue("IFrames", "StepIFrameStart", s.stepIFrameStart);
        ini.SetDoubleValue("IFrames", "StepIFrameDuration", s.stepIFrameDuration);
        ini.SetDoubleValue("IFrames", "RollIFrameStart", s.rollIFrameStart);
        ini.SetDoubleValue("IFrames", "RollIFrameDuration", s.rollIFrameDuration);
        ini.SetDoubleValue("IFrames", "DashIFrameStart", s.dashIFrameStart);
        ini.SetDoubleValue("IFrames", "DashIFrameDuration", s.dashIFrameDuration);
        ini.SetBoolValue("IFrames", "EnablePerfectDodge", s.enablePerfectDodge);
        ini.SetDoubleValue("IFrames", "PerfectDodgeWindow", s.perfectDodgeWindow);
        ini.SetDoubleValue("IFrames", "WatchdogMaxSeconds", s.watchdogMaxSeconds);

        ini.SetBoolValue("OrbitDodge", "EnableOrbitDodge", s.enableOrbitDodge);
        ini.SetDoubleValue("OrbitDodge", "SpeedMultForward", s.speedMultForward);
        ini.SetDoubleValue("OrbitDodge", "SpeedMultSide", s.speedMultSide);
        ini.SetDoubleValue("OrbitDodge", "SpeedMultBackward", s.speedMultBackward);
        ini.SetBoolValue("OrbitDodge", "AnalogDodge", s.analogDodge);

        ini.SetBoolValue("DodgeAttack", "EnableNativeDodgeAttack", s.enableNativeDodgeAttack);
        ini.SetDoubleValue("DodgeAttack", "AttackDelay", s.attackDelay);
        ini.SetLongValue("DodgeAttack", "PowerAttackKeyboard", s.powerAttackKeyboard);
        ini.SetLongValue("DodgeAttack", "PowerAttackGamepad", s.powerAttackGamepad);
        ini.SetBoolValue("DodgeAttack", "BowQuickReady", s.bowQuickReady);

        ini.SetLongValue("Compatibility", "EventProfileIndex", s.eventProfileIndex);
        ini.SetValue("Compatibility", "EventProfile", ProfileFileByIndex(s.eventProfileIndex));
        ini.SetBoolValue("Compatibility", "EnableDynamicSystemSwitch", s.enableDynamicSystemSwitch);
        ini.SetBoolValue("Compatibility", "AutoDetectWeaponProfile", s.autoDetectWeaponProfile);
        ini.SetBoolValue("Compatibility", "EnableBDI", s.enableBDI);
        ini.SetBoolValue("Compatibility", "EnableKeytraceSync", s.enableKeytraceSync);

        ini.SetBoolValue("NPCAI", "EnableNPCDodge", s.enableNPCDodge);
        ini.SetBoolValue("NPCAI", "NPCInvincibleFrame", s.npcInvincibleFrame);
        ini.SetLongValue("NPCAI", "NPCFrequency", s.npcFrequency);
        ini.SetLongValue("NPCAI", "TickMs", s.npcTickMs);
        ini.SetDoubleValue("NPCAI", "MinThreatRange", s.minThreatRange);
        ini.SetDoubleValue("NPCAI", "MaxThreatRange", s.maxThreatRange);
        ini.SetDoubleValue("NPCAI", "CooldownSeconds", s.npcCooldownSeconds);
        ini.SetDoubleValue("NPCAI", "BaseDodgeChance", s.npcBaseDodgeChance);
        ini.SetBoolValue("NPCAI", "ScaleStaminaByArmorWeight", s.scaleStaminaByArmorWeight);
        ini.SetBoolValue("NPCAI", "EnableNPCDodgeAttack", s.enableNPCDodgeAttack);
        ini.SetDoubleValue("NPCAI", "NPCDodgeAttackChance", s.npcDodgeAttackChance);
        ini.SetValue("NPCAI", "BlacklistPerks", s.blacklistPerks.c_str());
        ini.SetValue("NPCAI", "BlacklistKeywords", s.blacklistKeywords.c_str());

        ini.SetBoolValue("Debug", "EnableLog", s.enableLog);
        ini.SetLongValue("Debug", "LogLevel", s.logLevel);

        return ini.SaveFile(m_iniPath.c_str()) >= 0;
    }

    void Config::ResetDefaults() {
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_settings = Settings();
            LoadProfileInto(m_settings.eventProfileName, m_settings.profile);
            LoadProfileInto(m_settings.fallbackProfileName, m_settings.fallbackProfile);
        }
        Save();
    }

    bool Config::SwitchProfileRuntime(const std::string& profileFile) {
        std::lock_guard<std::mutex> lock(m_lock);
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
