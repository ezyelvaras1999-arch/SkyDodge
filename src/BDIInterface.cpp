#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    namespace {
        // Exact TESV.exe 1.9.32.0 layout verified from NahIDWin-2-main:
        //   holder = (UInt8*)actor + 0x20  (IAnimationGraphManagerHolder)
        //   vtable slot 1 = NotifyAnimationGraph(const BSFixedString*)
        constexpr int kNotifySlot = 1;
        typedef bool (__thiscall *NotifyGraphFn)(void*, const BSFixedString*);
        typedef bool (__thiscall *SetGraphIntFn)(void*, const BSFixedString*, SInt32);
        typedef bool (__thiscall *SetGraphFloatFn)(void*, const BSFixedString*, float);
        typedef bool (__thiscall *SetGraphBoolFn)(void*, const BSFixedString*, bool);

        // Runtime-discovered slots inside IAnimationGraphManagerHolder vtable (never blindly guessed).
        static bool g_varSlotsProbed = false;
        static int  g_slotSetFloat   = -1;
        static int  g_slotSetInt     = -1;
        static int  g_slotSetBool    = -1;
        static volatile long g_varLogCount = 0;

        void* ReadVtblSlot(void* obj, int slot) {
            __try {
                void** vtbl = *reinterpret_cast<void***>(obj);
                if (!vtbl) return nullptr;
                return vtbl[slot];
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return nullptr;
            }
        }

        bool SafeCallNotify(void* holder, void* fn, const BSFixedString* name, bool* outResult) {
            __try {
                bool r = reinterpret_cast<NotifyGraphFn>(fn)(holder, name);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        bool SafeCallSetInt(void* holder, void* fn, const BSFixedString* name, SInt32 val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphIntFn>(fn)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        bool SafeCallSetFloat(void* holder, void* fn, const BSFixedString* name, float val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphFloatFn>(fn)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        bool SafeCallSetBool(void* holder, void* fn, const BSFixedString* name, bool val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphBoolFn>(fn)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        // Probe IAnimationGraphManagerHolder::SetGraphVariable{Float,Int,Bool} wrappers in slots 12..19.
        // We check the standard Skyrim LE 1.9.32.0 wrapper pattern (ret 0x08 -> C2 08 00 inside first 64 bytes)
        // and verify each type against known graph variables without crashing.
        bool HasRet8(void* fn) {
            if (!fn) return false;
            __try {
                const auto* b = reinterpret_cast<const unsigned char*>(fn);
                for (int i = 0; i < 64; ++i) {
                    if (b[i] == 0xC2 && b[i + 1] == 0x08 && b[i + 2] == 0x00) {
                        return true;
                    }
                }
                return false;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        void EnsureVarSlotsProbed(void* holder) {
            if (g_varSlotsProbed || !holder) return;
            g_varSlotsProbed = true;

            int candidates[8]{};
            int nCand = 0;
            for (int slot = 12; slot <= 19 && nCand < 8; ++slot) {
                void* fn = ReadVtblSlot(holder, slot);
                if (HasRet8(fn)) {
                    candidates[nCand++] = slot;
                }
            }

            // Test candidates safely against vanilla/TUDM graph variables.
            BSFixedString vFloat("DodgeSpeed");
            BSFixedString vFloatFallback("staggerDirection");
            BSFixedString vInt("DodgeID");
            BSFixedString vBool("IsDodging");

            for (int i = 0; i < nCand; ++i) {
                const int slot = candidates[i];
                void* fn = ReadVtblSlot(holder, slot);
                if (!fn) continue;
                bool ok = false;
                if (g_slotSetFloat < 0) {
                    if ((SafeCallSetFloat(holder, fn, &vFloat, 1.0f, &ok) && ok) ||
                        (SafeCallSetFloat(holder, fn, &vFloatFallback, 0.0f, &ok) && ok)) {
                        g_slotSetFloat = slot;
                        continue;
                    }
                }
                if (g_slotSetInt < 0) {
                    if (SafeCallSetInt(holder, fn, &vInt, 1, &ok) && ok) {
                        g_slotSetInt = slot;
                        continue;
                    }
                }
                if (g_slotSetBool < 0) {
                    if (SafeCallSetBool(holder, fn, &vBool, false, &ok) && ok) {
                        g_slotSetBool = slot;
                        continue;
                    }
                }
            }

            _MESSAGE("SkyDodgeLE [BDI]: graph var slots probed (cands=%d float=%d int=%d bool=%d).",
                nCand, g_slotSetFloat, g_slotSetInt, g_slotSetBool);
        }
    }

    bool BDIInterface::SetGraphVarInt(Actor* actor, const char* varName, int value) {
        if (!actor || !varName || !varName[0]) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        EnsureVarSlotsProbed(holder);
        if (g_slotSetInt < 0) return false;
        void* fn = ReadVtblSlot(holder, g_slotSetInt);
        if (!fn) return false;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetInt(holder, fn, &name, static_cast<SInt32>(value), &accepted) && accepted;
    }

    bool BDIInterface::SetGraphVarFloat(Actor* actor, const char* varName, float value) {
        if (!actor || !varName || !varName[0]) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        EnsureVarSlotsProbed(holder);
        if (g_slotSetFloat < 0) return false;
        void* fn = ReadVtblSlot(holder, g_slotSetFloat);
        if (!fn) return false;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetFloat(holder, fn, &name, value, &accepted) && accepted;
    }

    bool BDIInterface::SetGraphVarBool(Actor* actor, const char* varName, bool value) {
        if (!actor || !varName || !varName[0]) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        EnsureVarSlotsProbed(holder);
        if (g_slotSetBool < 0) return false;
        void* fn = ReadVtblSlot(holder, g_slotSetBool);
        if (!fn) return false;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetBool(holder, fn, &name, value, &accepted) && accepted;
    }

    void BDIInterface::SyncGraphVars(Actor* actor, const DodgeGraphVars& vars) {
        if (!actor || !Config::Get().Snapshot().enableBDI) return;

        // TUDM verified values (UDActivationScript.psc):
        //   DodgeID    = 0 (Roll) / 1 (Sidestep)
        //   DodgeSpeed = 1.0f (Roll) / 1.647f (Sidestep)
        //   IsDodging  = true while active, false on DodgeStop
        const int dodgeID = vars.isStepDodge ? 1 : 0;
        const float dodgeSpeed = vars.isStepDodge ? 1.647f : 1.0f;

        const bool okId    = SetGraphVarInt(actor, "DodgeID", dodgeID);
        const bool okSpeed = SetGraphVarFloat(actor, "DodgeSpeed", dodgeSpeed);
        const bool okBool  = SetGraphVarBool(actor, "IsDodging", vars.inDodge);

        if (InterlockedIncrement(&g_varLogCount) <= 12) {
            _MESSAGE("SkyDodgeLE [BDI]: SyncGraphVars DodgeID=%d(%d) DodgeSpeed=%.3f(%d) IsDodging=%d(%d).",
                dodgeID, okId ? 1 : 0, dodgeSpeed, okSpeed ? 1 : 0, vars.inDodge ? 1 : 0, okBool ? 1 : 0);
        }

        if (Config::Get().Snapshot().enableKeytraceSync) {
            SyncKeytraceVars(actor, vars);
        }
    }

    bool BDIInterface::SendGraphEvent(Actor* actor, const char* eventName) {
        if (!actor || !eventName || !eventName[0]) return false;

        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        void* fn = ReadVtblSlot(holder, kNotifySlot);
        if (!fn) return false;

        BSFixedString ev(eventName);
        bool accepted = false;
        const bool ok = SafeCallNotify(holder, fn, &ev, &accepted);
        return ok && accepted;
    }

    void BDIInterface::SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars) {
        (void)actor;
        (void)vars;
    }

}
