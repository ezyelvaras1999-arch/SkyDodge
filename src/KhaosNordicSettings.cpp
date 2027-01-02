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

    // ONLY truly wired, functioning options (no decorative/dead toggles).
    enum Id : unsigned {
        // General
        ModEnabled = 1, DodgeBackend, EventProfile, CombatStyle, DodgeSheathed,
        ClearFlags, ResetAll,
        // Controls
        CapDodgeKey, CapToggleKey, CapSneakKey,
        SprintTap, SprintThresh, DoubleTap, InputBuf,
        // Combat & Flow
        MultiDodge, MaxMulti, MultiDelay, CastStop,
        NativeDodgeAtk, AtkDelay,
        // i-Frames & Cost
        IFrameMode, RollIFrame, StepIFrame, DashIFrame,
        UseStamPct, RollCost, StepCost, DashCost, NoRegen
    };

    float __cdecl Read(unsigned id) {
        const auto& s = SkyDodgeLE::Config::Get().Data();
        switch (id) {
            case ModEnabled:     return s.modEnabled ? 1.f : 0.f;
            case DodgeBackend:   return (float)s.dodgeBackend;
            case EventProfile:   return (float)s.eventProfileIndex;
            case CombatStyle:    return (float)s.combatDodgeStyle;
            case DodgeSheathed:  return s.allowDodgeWithWeaponSheathed ? 1.f : 0.f;

            case SprintTap:      return s.enableSprintTap ? 1.f : 0.f;
            case SprintThresh:   return s.sprintTapThreshold;
            case DoubleTap:      return s.enableDoubleTapSprint ? 1.f : 0.f;
            case InputBuf:       return s.inputBufferTime;

            case MultiDodge:     return s.enableMultiDodge ? 1.f : 0.f;
            case MaxMulti:       return (float)s.maxMultiDodges;
            case MultiDelay:     return s.multiDodgeDelay;
            case CastStop:       return s.interruptSpellCast ? 1.f : 0.f;
            case NativeDodgeAtk: return s.enableNativeDodgeAttack ? 1.f : 0.f;
            case AtkDelay:       return s.attackDelay;

            case IFrameMode:     return (float)s.iFrameMode;
            case RollIFrame:     return s.rollIFrameDuration;
            case StepIFrame:     return s.stepIFrameDuration;
            case DashIFrame:     return s.dashIFrameDuration;
            case UseStamPct:     return s.useStaminaPercent ? 1.f : 0.f;
            case RollCost:       return s.staminaCostRoll;
            case StepCost:       return s.staminaCostStep;
            case DashCost:       return s.staminaCostDash;
            case NoRegen:        return s.noStaminaRegenDuringDodge ? 1.f : 0.f;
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
                SkyDodgeLE::DodgeController::Get().ForceReset();
                break;
            }
            case CombatStyle:    s.combatDodgeStyle = (int)v; break;
            case DodgeSheathed:  s.allowDodgeWithWeaponSheathed = (v >= 0.5f); break;
            case ClearFlags:     SkyDodgeLE::DodgeController::Get().ForceReset(); return;
            case ResetAll:       cfg.ResetDefaults(); SkyDodgeLE::DodgeController::Get().ForceReset(); return;

            case CapDodgeKey:    SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::DodgeKey); return;
            case CapToggleKey:   SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::ToggleStyleKey); return;
            case CapSneakKey:    SkyDodgeLE::InputHandler::Get().BeginCapture(SkyDodgeLE::CaptureTarget::SneakKey); return;
            case SprintTap:      s.enableSprintTap = (v >= 0.5f); break;
            case SprintThresh:   s.sprintTapThreshold = v; break;
            case DoubleTap:      s.enableDoubleTapSprint = (v >= 0.5f); break;
            case InputBuf:       s.inputBufferTime = v; break;

            case MultiDodge:     s.enableMultiDodge = (v >= 0.5f); break;
            case MaxMulti:       s.maxMultiDodges = (int)(v + 0.5f); break;
            case MultiDelay:     s.multiDodgeDelay = v; break;
            case CastStop:       s.interruptSpellCast = (v >= 0.5f); break;
            case NativeDodgeAtk: s.enableNativeDodgeAttack = (v >= 0.5f); break;
            case AtkDelay:       s.attackDelay = v; break;

            case IFrameMode:     s.iFrameMode = (int)v; break;
            case RollIFrame:     s.rollIFrameDuration = v; break;
            case StepIFrame:     s.stepIFrameDuration = v; break;
            case DashIFrame:     s.dashIFrameDuration = v; break;
            case UseStamPct:     s.useStaminaPercent = (v >= 0.5f); break;
            case RollCost:       s.staminaCostRoll = v; break;
            case StepCost:       s.staminaCostStep = v; break;
            case DashCost:       s.staminaCostDash = v; break;
            case NoRegen:        s.noStaminaRegenDuringDodge = (v >= 0.5f); break;
            default: return;
        }
        cfg.Save();
    }

    constexpr const char* kBackends[]     = { "Auto (TUDM->Nemesis)", "Native (PoseDriver32)", "Nemesis (Behavior)" };
    constexpr const char* kProfiles[]     = { "TK Dodge", "DMCO", "TUDM", "Dodge for All", "SkyDodge (Own)" };
    constexpr const char* kCombatStyles[] = { "Roll + Sidestep", "Roll only", "Sidestep only" };
    constexpr const char* kIFrameModes[]  = { "Pre-hit Immunity", "SetGhost (TUDM)" };

    constexpr KhaosUI::Setting g_genLeft[] = {
        { ModEnabled,   "Enable SkyDodge LE", Check },
        { DodgeBackend, "Dodge backend",      Choice, 0, 0, kBackends, Count(kBackends) },
        { EventProfile, "Event profile",      Choice, 0, 0, kProfiles, Count(kProfiles) },
        { CombatStyle,  "Combat dodge style", Choice, 0, 0, kCombatStyles, Count(kCombatStyles) }
    };
    constexpr KhaosUI::Setting g_genRight[] = {
        { DodgeSheathed, "Dodge weapon sheathed", Check },
        { ClearFlags,    "Clear active flags",    Action },
        { ResetAll,      "Reset defaults",        Action }
    };
    constexpr Group g_tabGeneral[] = {
        { "GENERAL", g_genLeft, Count(g_genLeft), 0 },
        { "ACTIONS", g_genRight, Count(g_genRight), 1 }
    };

    KhaosUI::Setting g_ctrlLeft[] = {
        { CapDodgeKey,  g_lblDodge,  Action },
        { CapToggleKey, g_lblToggle, Action },
        { CapSneakKey,  g_lblSneak,  Action }
    };
    constexpr KhaosUI::Setting g_ctrlRight[] = {
        { SprintTap,    "Sprint tap dodge",    Check },
        { SprintThresh, "Sprint tap time (s)", Slider, 0.08f, 0.50f },
        { DoubleTap,    "Double-tap Sprint",   Check },
        { InputBuf,     "Input buffer (s)",    Slider, 0.05f, 0.50f }
    };
    const Group g_tabControls[] = {
        { "BINDINGS (KB / MOUSE / PAD)", g_ctrlLeft, Count(g_ctrlLeft), 0 },
        { "SPRINT & BUFFER", g_ctrlRight, Count(g_ctrlRight), 1 }
    };

    constexpr KhaosUI::Setting g_movLeft[] = {
        { MultiDodge, "Multi-dodge",           Check },
        { MaxMulti,   "Max multi-dodges",      Slider, 1.f, 5.f },
        { MultiDelay, "Multi-dodge delay (s)", Slider, 0.05f, 0.80f }
    };
    constexpr KhaosUI::Setting g_movRight[] = {
        { CastStop,       "Interrupt spell cast", Check },
        { NativeDodgeAtk, "Dodge attack (LMB)",   Check },
        { AtkDelay,       "Attack delay (s)",     Slider, 0.05f, 0.80f }
    };
    constexpr Group g_tabDodge[] = {
        { "CHAIN", g_movLeft, Count(g_movLeft), 0 },
        { "CANCEL & ATTACK", g_movRight, Count(g_movRight), 1 }
    };

    constexpr KhaosUI::Setting g_ifLeft[] = {
        { IFrameMode, "i-Frame mode",     Choice, 0, 0, kIFrameModes, Count(kIFrameModes) },
        { RollIFrame, "Roll i-Frame (s)", Slider, 0.05f, 0.90f },
        { StepIFrame, "Step i-Frame (s)", Slider, 0.05f, 0.80f },
        { DashIFrame, "Dash i-Frame (s)", Slider, 0.05f, 0.80f }
    };
    constexpr KhaosUI::Setting g_ifRight[] = {
        { UseStamPct, "Use stamina (%)",       Check },
        { RollCost,   "Roll stamina cost",     Slider, 0.f, 60.f },
        { StepCost,   "Step stamina cost",     Slider, 0.f, 60.f },
        { DashCost,   "Dash stamina cost",     Slider, 0.f, 60.f },
        { NoRegen,    "No regen during dodge", Check }
    };
    constexpr Group g_tabIFrames[] = {
        { "I-FRAMES", g_ifLeft, Count(g_ifLeft), 0 },
        { "STAMINA COST", g_ifRight, Count(g_ifRight), 1 }
    };

    const Tab g_tabs[] = {
        { "General",       g_tabGeneral,  Count(g_tabGeneral) },
        { "Controls",      g_tabControls, Count(g_tabControls) },
        { "Combat & Flow", g_tabDodge,    Count(g_tabDodge) },
        { "i-Frames",      g_tabIFrames,  Count(g_tabIFrames) }
    };

    const Page g_page = {
        1, sizeof(Page),
        "SKYDODGE LE   /   NATIVE & NEMESIS",
        "VERSION 0.44",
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
        "8-way dodge (Native PoseDriver32 & Nemesis)"
    };
    return true;
}

KHAOS_REGISTER_SETTINGS(g_page)
