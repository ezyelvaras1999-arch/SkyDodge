#include <windows.h>
#include "Config.h"
#include "DodgeController.h"
#include "InputHandler.h"
#include <cstdio>
#include "CapturePopup.h"
#include "KhaosIntegrator.h"

using namespace KhaosUI;

namespace {

    char g_lblDodge[64]  = "Dodge Input    (_____)";
    char g_lblToggle[64] = "Dodge Style    (_____)";
    char g_lblSneak[64]  = "Sneak Input    (_____)";

    void FormatSlot(char* out, size_t cap, const char* title, int dev, std::uint32_t code) {
        if (code == 0) {
            std::snprintf(out, cap, "%-14s (_____)", title);
        } else {
            const char* name = SkyDodgeLE::CapturePopup::FormatInputName(dev, code);
            std::snprintf(out, cap, "%-14s (%s)", title, name);
        }
    }
    enum Id : unsigned {
        // General
        ModEnabled = 1, DodgeBackend, EventProfile, CombatStyle, DefaultStyle, LockDefault, DodgeSheathed,
        SpeedMethod, SpeedRatio, ClearFlags, ResetAll,
        // Controls
        CapDodgeKey, CapToggleKey, CapSneakKey, GamepadCompat, SneakStyle,
        SprintTap, SprintThresh, DoubleTap, InputBuf,
        // Dodge & Orbit
        Way8, DodgeInPlace, MultiDodge, MaxMulti, MultiDelay, ChainRedirect,
        CastStop, AtkCancel, PowerAtkCancel, OrbitDodge, MultF, MultS, MultB,
        NativeDodgeAtk, AtkDelay, BowQuick,
        // i-Frames & Cost
        IFrameMode, RollIFrame, StepIFrame, DashIFrame, PerfDodge, PerfWin,
        UseStamPct, RollCost, StepCost, DashCost, NoRegen,
        // NPC & Compat
        NpcEnabled, NpcIFrame, NpcFreq, NpcTick, MinRange, MaxRange, NpcCd, NpcChance,
        ScaleArmor, NpcDodgeAtk, DynSwitch, AutoWeapon, EnableBDI, EnableKeytrace
    };

    float __cdecl Read(unsigned id) {
        const auto& s = SkyDodgeLE::Config::Get().Data();
        switch (id) {
            case ModEnabled:     return s.modEnabled ? 1.f : 0.f;
            case DodgeBackend:   return (float)s.dodgeBackend;
            case EventProfile:   return (float)s.eventProfileIndex;
            case CombatStyle:    return (float)s.combatDodgeStyle;
            case DefaultStyle:   return (float)s.defaultDodgeStyle;
            case LockDefault:    return s.lockDefaultStyle ? 1.f : 0.f;
            case DodgeSheathed:  return s.allowDodgeWithWeaponSheathed ? 1.f : 0.f;
            case SpeedMethod:    return (float)s.dodgeSpeedMethod;
            case SpeedRatio:     return s.speedPenaltyRatio;

            case GamepadCompat:  return s.gamepadCompat ? 1.f : 0.f;
            case SneakStyle:     return (float)s.sneakStyle;
            case SprintTap:      return s.enableSprintTap ? 1.f : 0.f;
            case SprintThresh:   return s.sprintTapThreshold;
            case DoubleTap:      return s.enableDoubleTapSprint ? 1.f : 0.f;
            case InputBuf:       return s.inputBufferTime;

            case Way8:           return s.enable8WayDodge ? 1.f : 0.f;
            case DodgeInPlace:   return s.enableDodgeInPlace ? 1.f : 0.f;
            case MultiDodge:     return s.enableMultiDodge ? 1.f : 0.f;
            case MaxMulti:       return (float)s.maxMultiDodges;
            case MultiDelay:     return s.multiDodgeDelay;
            case ChainRedirect:  return s.allowChainRedirect ? 1.f : 0.f;
            case CastStop:       return s.interruptSpellCast ? 1.f : 0.f;
            case AtkCancel:      return s.allowAttackCancel ? 1.f : 0.f;
            case PowerAtkCancel: return s.allowPowerAttackCancel ? 1.f : 0.f;
            case OrbitDodge:     return s.enableOrbitDodge ? 1.f : 0.f;
            case MultF:          return s.speedMultForward;
            case MultS:          return s.speedMultSide;
            case MultB:          return s.speedMultBackward;
            case NativeDodgeAtk: return s.enableNativeDodgeAttack ? 1.f : 0.f;
            case AtkDelay:       return s.attackDelay;
            case BowQuick:       return s.bowQuickReady ? 1.f : 0.f;

            case IFrameMode:     return (float)s.iFrameMode;
            case RollIFrame:     return s.rollIFrameDuration;
            case StepIFrame:     return s.stepIFrameDuration;
            case DashIFrame:     return s.dashIFrameDuration;
            case PerfDodge:      return s.enablePerfectDodge ? 1.f : 0.f;
            case PerfWin:        return s.perfectDodgeWindow;
            case UseStamPct:     return s.useStaminaPercent ? 1.f : 0.f;
            case RollCost:       return s.staminaCostRoll;
            case StepCost:       return s.staminaCostStep;
            case DashCost:       return s.staminaCostDash;
            case NoRegen:        return s.noStaminaRegenDuringDodge ? 1.f : 0.f;

            case NpcEnabled:     return s.enableNPCDodge ? 1.f : 0.f;
            case NpcIFrame:      return s.npcInvincibleFrame ? 1.f : 0.f;
            case NpcFreq:        return (float)s.npcFrequency;
            case NpcTick:        return (float)s.npcTickMs;
            case MinRange:       return s.minThreatRange;
            case MaxRange:       return s.maxThreatRange;
            case NpcCd:          return s.npcCooldownSeconds;
            case NpcChance:      return s.npcBaseDodgeChance;
            case ScaleArmor:     return s.scaleStaminaByArmorWeight ? 1.f : 0.f;
            case NpcDodgeAtk:    return s.enableNPCDodgeAttack ? 1.f : 0.f;
            case DynSwitch:      return s.enableDynamicSystemSwitch ? 1.f : 0.f;
            case AutoWeapon:     return s.autoDetectWeaponProfile ? 1.f : 0.f;
            case EnableBDI:      return s.enableBDI ? 1.f : 0.f;
            case EnableKeytrace: return s.enableKeytraceSync ? 1.f : 0.f;
            default:             return 0.f;
        }
    }

    void __cdecl Write(unsigned id, float v) {
        auto& cfg = SkyDodgeLE::Config::Get();
        auto& s = cfg.Mutable();
        switch (id) {
            case ModEnabled:     s.modEnabled = (v >= 0.5f); break;
            case DodgeBackend: {
                int b = (int)(v + 0.5f);
                if (b < 0) b = 0; if (b > 2) b = 2;
                s.dodgeBackend = b;
                SkyDodgeLE::DodgeController::Get().ForceReset();
                break;
            }
            case EventProfile: {
                int idx = (int)v;
                if (idx < 0) idx = 0; if (idx > 4) idx = 4;
                s.eventProfileIndex = idx;
                cfg.SwitchProfileRuntime(SkyDodgeLE::Config::ProfileFileByIndex(idx));
                break;
            }
            case CombatStyle:    s.combatDodgeStyle = (int)v; break;
            case DefaultStyle:   s.defaultDodgeStyle = (int)v; break;
            case LockDefault:    s.lockDefaultStyle = (v >= 0.5f); break;
            case DodgeSheathed:  s.allowDodgeWithWeaponSheathed = (v >= 0.5f); break;
            case SpeedMethod:    s.dodgeSpeedMethod = (int)v; break;
            case SpeedRatio:     s.speedPenaltyRatio = v; break;
            case ClearFlags:     SkyDodgeLE::DodgeController::Get().ForceReset(); return;
            case ResetAll:       cfg.ResetDefaults(); return;

            case CapDodgeKey:    SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::DodgeKey); return;
            case CapToggleKey:   SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::ToggleStyleKey); return;
            case CapSneakKey:    SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::SneakKey); return;
            case GamepadCompat:  s.gamepadCompat = (v >= 0.5f); break;
            case SneakStyle:     s.sneakStyle = (int)v; break;
            case SprintTap:      s.enableSprintTap = (v >= 0.5f); break;
            case SprintThresh:   s.sprintTapThreshold = v; break;
            case DoubleTap:      s.enableDoubleTapSprint = (v >= 0.5f); break;
            case InputBuf:       s.inputBufferTime = v; break;

            case Way8:           s.enable8WayDodge = (v >= 0.5f); break;
            case DodgeInPlace:   s.enableDodgeInPlace = (v >= 0.5f); break;
            case MultiDodge:     s.enableMultiDodge = (v >= 0.5f); break;
            case MaxMulti:       s.maxMultiDodges = (int)(v + 0.5f); break;
            case MultiDelay:     s.multiDodgeDelay = v; break;
            case ChainRedirect:  s.allowChainRedirect = (v >= 0.5f); break;
            case CastStop:       s.interruptSpellCast = (v >= 0.5f); break;
            case AtkCancel:      s.allowAttackCancel = (v >= 0.5f); break;
            case PowerAtkCancel: s.allowPowerAttackCancel = (v >= 0.5f); break;
            case OrbitDodge:     s.enableOrbitDodge = (v >= 0.5f); break;
            case MultF:          s.speedMultForward = v; break;
            case MultS:          s.speedMultSide = v; break;
            case MultB:          s.speedMultBackward = v; break;
            case NativeDodgeAtk: s.enableNativeDodgeAttack = (v >= 0.5f); break;
            case AtkDelay:       s.attackDelay = v; break;
            case BowQuick:       s.bowQuickReady = (v >= 0.5f); break;

            case IFrameMode:     s.iFrameMode = (int)v; break;
            case RollIFrame:     s.rollIFrameDuration = v; break;
            case StepIFrame:     s.stepIFrameDuration = v; break;
            case DashIFrame:     s.dashIFrameDuration = v; break;
            case PerfDodge:      s.enablePerfectDodge = (v >= 0.5f); break;
            case PerfWin:        s.perfectDodgeWindow = v; break;
            case UseStamPct:     s.useStaminaPercent = (v >= 0.5f); break;
            case RollCost:       s.staminaCostRoll = v; break;
            case StepCost:       s.staminaCostStep = v; break;
            case DashCost:       s.staminaCostDash = v; break;
            case NoRegen:        s.noStaminaRegenDuringDodge = (v >= 0.5f); break;

            case NpcEnabled:     s.enableNPCDodge = (v >= 0.5f); break;
            case NpcIFrame:      s.npcInvincibleFrame = (v >= 0.5f); break;
            case NpcFreq:        s.npcFrequency = (int)v; break;
            case NpcTick:        s.npcTickMs = (int)(v + 0.5f); break;
            case MinRange:       s.minThreatRange = v; break;
            case MaxRange:       s.maxThreatRange = v; break;
            case NpcCd:          s.npcCooldownSeconds = v; break;
            case NpcChance:      s.npcBaseDodgeChance = v; break;
            case ScaleArmor:     s.scaleStaminaByArmorWeight = (v >= 0.5f); break;
            case NpcDodgeAtk:    s.enableNPCDodgeAttack = (v >= 0.5f); break;
            case DynSwitch:      s.enableDynamicSystemSwitch = (v >= 0.5f); break;
            case AutoWeapon:     s.autoDetectWeaponProfile = (v >= 0.5f); break;
            case EnableBDI:      s.enableBDI = (v >= 0.5f); break;
            case EnableKeytrace: s.enableKeytraceSync = (v >= 0.5f); break;
            default: return;
        }
        cfg.Save();
    }

    constexpr const char* kBackends[] = { "Auto (Native->Nemesis)", "Native (PoseDriver32)", "Nemesis (Behavior)" };
    constexpr const char* kProfiles[] = { "TK Dodge", "DMCO", "TUDM", "Dodge for All", "SkyDodge (Own)" };
    constexpr const char* kCombatStyles[] = { "Roll + Sidestep", "Roll only", "Sidestep only" };
    constexpr const char* kDefaultStyles[] = { "Last used", "Roll only", "Sidestep only" };
    constexpr const char* kSpeedMethods[] = { "Weight Dependent", "Armor Dependent", "Disabled" };
    constexpr const char* kSneakStyles[] = { "Sneak Style 1", "Sneak Style 2" };
    constexpr const char* kIFrameModes[] = { "Pre-hit Immunity", "SetGhost (TUDM)" };
    constexpr const char* kNpcFreqs[] = { "Not frequent", "Moderate", "Frequent", "Very frequent" };

    constexpr KhaosUI::Setting g_genLeft[] = {
        { ModEnabled,   "Enable SkyDodge LE",   Check },
        { DodgeBackend, "Dodge backend",        Choice, 0, 0, kBackends, Count(kBackends) },
        { EventProfile, "Event profile",        Choice, 0, 0, kProfiles, Count(kProfiles) },
        { CombatStyle,  "Combat dodge style",   Choice, 0, 0, kCombatStyles, Count(kCombatStyles) },
        { DefaultStyle, "Default dodge style",  Choice, 0, 0, kDefaultStyles, Count(kDefaultStyles) },
        { LockDefault,  "Lock default style",   Check }
    };
    constexpr KhaosUI::Setting g_genRight[] = {
        { DodgeSheathed, "Dodge weapon sheathed", Check },
        { SpeedMethod,   "Speed penalty",         Choice, 0, 0, kSpeedMethods, Count(kSpeedMethods) },
        { SpeedRatio,    "Speed penalty ratio",   Slider, 0.f, 1.f },
        { ClearFlags,    "Clear active flags",    Action },
        { ResetAll,      "Reset defaults",        Action }
    };
    constexpr Group g_tabGeneral[] = {
        { "GENERAL", g_genLeft, Count(g_genLeft), 0 },
        { "BEHAVIOR & ACTIONS", g_genRight, Count(g_genRight), 1 }
    };

    KhaosUI::Setting g_ctrlLeft[] = {
        { CapDodgeKey,   g_lblDodge,                         Action },
        { CapToggleKey,  g_lblToggle,                        Action },
        { CapSneakKey,   g_lblSneak,                         Action },
        { GamepadCompat, "Gamepad compat (auto graph)",      Check }
    };
    constexpr KhaosUI::Setting g_ctrlRight[] = {
        { SprintTap,    "Sprint tap dodge",     Check },
        { SprintThresh, "Sprint tap time (s)",  Slider, 0.08f, 0.50f },
        { DoubleTap,    "Double-tap Sprint",    Check },
        { InputBuf,     "Input buffer (s)",     Slider, 0.05f, 0.50f }
    };
    const Group g_tabControls[] = {
        { "BINDINGS & SWAP", g_ctrlLeft, Count(g_ctrlLeft), 0 },
        { "SPRINT & BUFFER", g_ctrlRight, Count(g_ctrlRight), 1 }
    };

    constexpr KhaosUI::Setting g_movLeft[] = {
        { Way8,           "8-way dodge",          Check },
        { DodgeInPlace,   "Dodge in place",       Check },
        { MultiDodge,     "Multi-dodge",          Check },
        { MaxMulti,       "Max multi-dodges",     Slider, 1.f, 5.f },
        { MultiDelay,     "Multi-dodge delay (s)",Slider, 0.05f, 0.80f },
        { ChainRedirect,  "Chain redirect",       Check },
        { CastStop,       "Interrupt spell cast", Check },
        { AtkCancel,      "Attack cancel",        Check },
        { PowerAtkCancel, "Power attack cancel",  Check }
    };
    constexpr KhaosUI::Setting g_movRight[] = {
        { OrbitDodge,     "Orbit dodge",         Check },
        { MultF,          "Forward speed mult",  Slider, 0.50f, 2.00f },
        { MultS,          "Side speed mult",     Slider, 0.50f, 2.00f },
        { MultB,          "Backward speed mult", Slider, 0.50f, 2.00f },
        { NativeDodgeAtk, "Native dodge attack", Check },
        { AtkDelay,       "Attack delay (s)",    Slider, 0.10f, 1.00f },
        { BowQuick,       "Bow quick ready",     Check }
    };
    constexpr Group g_tabDodge[] = {
        { "CHAIN & CANCEL", g_movLeft, Count(g_movLeft), 0 },
        { "ORBIT & ATTACK", g_movRight, Count(g_movRight), 1 }
    };

    constexpr KhaosUI::Setting g_ifLeft[] = {
        { IFrameMode, "i-Frame mode",       Choice, 0, 0, kIFrameModes, Count(kIFrameModes) },
        { RollIFrame, "Roll i-Frame (s)",   Slider, 0.05f, 0.90f },
        { StepIFrame, "Step i-Frame (s)",   Slider, 0.05f, 0.80f },
        { DashIFrame, "Dash i-Frame (s)",   Slider, 0.05f, 0.80f },
        { PerfDodge,  "Perfect dodge",      Check },
        { PerfWin,    "Perfect window (s)", Slider, 0.05f, 0.40f }
    };
    constexpr KhaosUI::Setting g_ifRight[] = {
        { UseStamPct, "Use stamina (%)",       Check },
        { RollCost,   "Roll stamina cost",     Slider, 0.f, 60.f },
        { StepCost,   "Step stamina cost",     Slider, 0.f, 60.f },
        { DashCost,   "Dash stamina cost",     Slider, 0.f, 60.f },
        { NoRegen,    "No regen during dodge", Check }
    };
    constexpr Group g_tabIFrames[] = {
        { "I-FRAMES (NO HP RESTORE)", g_ifLeft, Count(g_ifLeft), 0 },
        { "STAMINA COST", g_ifRight, Count(g_ifRight), 1 }
    };

    constexpr KhaosUI::Setting g_npcLeft[] = {
        { NpcEnabled,  "NPC dodge AI",          Check },
        { NpcIFrame,   "NPC i-Frames",          Check },
        { NpcFreq,     "NPC frequency",         Choice, 0, 0, kNpcFreqs, Count(kNpcFreqs) },
        { NpcTick,     "NPC tick (ms)",         Slider, 50.f, 500.f },
        { MinRange,    "Min threat range",      Slider, 20.f, 150.f },
        { MaxRange,    "Max threat range",      Slider, 120.f, 500.f },
        { NpcCd,       "NPC cooldown (s)",      Slider, 0.50f, 5.00f },
        { NpcChance,   "Base dodge chance",     Slider, 0.f, 1.f },
        { ScaleArmor,  "Scale cost by armor",   Check },
        { NpcDodgeAtk, "NPC dodge attack",      Check }
    };
    constexpr KhaosUI::Setting g_npcRight[] = {
        { DynSwitch,      "Dynamic system switch",  Check },
        { AutoWeapon,     "Auto-detect weapon pack",Check },
        { EnableBDI,      "Enable BDI sync",        Check },
        { EnableKeytrace, "Enable Keytrace sync",   Check }
    };
    constexpr Group g_tabNpc[] = {
        { "NPC AI", g_npcLeft, Count(g_npcLeft), 0 },
        { "COMPATIBILITY", g_npcRight, Count(g_npcRight), 1 }
    };

    const Tab g_tabs[] = {
        { "General",       g_tabGeneral,  Count(g_tabGeneral) },
        { "Controls",      g_tabControls, Count(g_tabControls) },
        { "Dodge & Orbit", g_tabDodge,    Count(g_tabDodge) },
        { "i-Frames",      g_tabIFrames,  Count(g_tabIFrames) },
        { "NPC & Compat",  g_tabNpc,      Count(g_tabNpc) }
    };

    const Page g_page = {
        1, sizeof(Page),
        "SCRIPT-FREE 8-WAY DODGE   /   NEMESIS-FREE INJECT",
        "VERSION 0.16",
        g_tabs, Count(g_tabs),
        Read, Write
    };
}


void SkyDodgeLE_RefreshKeyLabels() {
    const auto& s = SkyDodgeLE::Config::Get().Data();
    const std::uint32_t dCode = (s.dodgeDevice == 0) ? s.dodgeKeyKeyboard :
                                (s.dodgeDevice == 1) ? s.dodgeKeyMouse : s.dodgeKeyGamepad;
    FormatSlot(g_lblDodge,  sizeof(g_lblDodge),  "Dodge Input", s.dodgeDevice, dCode);
    FormatSlot(g_lblToggle, sizeof(g_lblToggle), "Dodge Style", s.toggleStyleDevice, s.dodgeStyleToggleKey);
    FormatSlot(g_lblSneak,  sizeof(g_lblSneak),  "Sneak Input", 0, (std::uint32_t)(s.sneakKey > 0 ? s.sneakKey : 0));
}

KHAOS_ABI bool __cdecl KHAOS_Query(KHAOS_PluginInfo* info) {
    if (!info || info->structSize < sizeof(*info) || info->apiVersion < KHAOS_API_VERSION_MIN)
        return false;
    SkyDodgeLE_RefreshKeyLabels();
    *info = {
        KHAOS_API_VERSION, sizeof(*info), 0,
        "skydodgele", "SkyDodge LE", "Combat",
        "SkyDodgeLE.dll", "None",
        "Script-free 8-way dodge (KHA-OS Nordic 6.1)"
    };
    return true;
}

KHAOS_REGISTER_SETTINGS(g_page)
