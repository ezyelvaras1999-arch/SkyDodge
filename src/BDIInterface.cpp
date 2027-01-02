#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    namespace {
        // Exact TESV.exe 1.9.32.0.8 layout verified from FreeClimb_LE (Engine.h):
        //   holder = (UInt8*)actor + 0x20  (IAnimationGraphManagerHolder)
        //   vtable slot 0x01 = NotifyAnimationGraph(const BSFixedString&)
        //   vtable slot 0x10 = GetGraphVariableFloat(const BSFixedString&, float&)
        //   vtable slot 0x11 = GetGraphVariableInt(const BSFixedString&, SInt32&)
        //   vtable slot 0x12 = GetGraphVariableBool(const BSFixedString&, bool&)
        //   SetGraphVariableBool  = 0x00650C60 (__thiscall on holder)
        //   SetGraphVariableInt   = 0x00650C80 (__thiscall on holder)
        //   SetGraphVariableFloat = 0x00650CA0 (__thiscall on holder)
        constexpr int kNotifySlot = 1;
        constexpr uintptr_t kAddrSetGraphVarBool  = 0x00650C60u;
        constexpr uintptr_t kAddrSetGraphVarInt   = 0x00650C80u;
        constexpr uintptr_t kAddrSetGraphVarFloat = 0x00650CA0u;

        typedef bool (__thiscall *NotifyGraphFn)(void*, const BSFixedString*);
        typedef bool (__thiscall *SetGraphIntFn)(void*, const BSFixedString*, SInt32);
        typedef bool (__thiscall *SetGraphFloatFn)(void*, const BSFixedString*, float);
        typedef bool (__thiscall *SetGraphBoolFn)(void*, const BSFixedString*, bool);

        static volatile long g_varLogCount   = 0;
        static volatile long g_eventLogCount = 0;

        bool IsReadableMem(const void* addr, size_t len) {
            if (!addr || len == 0) return false;
            const uintptr_t p = reinterpret_cast<uintptr_t>(addr);
            if (p < 0x00010000u || p + len < p) return false;
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
            if (mbi.State != MEM_COMMIT) return false;
            if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
            const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            return (p + len) <= end;
        }

        void* ReadVtblSlot(void* obj, int slot) {
            if (!IsReadableMem(obj, sizeof(void*))) return nullptr;
            __try {
                void** vtbl = *reinterpret_cast<void***>(obj);
                if (!vtbl || !IsReadableMem(vtbl + slot, sizeof(void*))) return nullptr;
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

        bool SafeCallSetInt(void* holder, const BSFixedString* name, SInt32 val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphIntFn>(kAddrSetGraphVarInt)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        bool SafeCallSetFloat(void* holder, const BSFixedString* name, float val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphFloatFn>(kAddrSetGraphVarFloat)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        bool SafeCallSetBool(void* holder, const BSFixedString* name, bool val, bool* outResult) {
            __try {
                bool r = reinterpret_cast<SetGraphBoolFn>(kAddrSetGraphVarBool)(holder, name, val);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }

        typedef bool (__thiscall *GetGraphBoolFn)(void*, const BSFixedString*, bool*);
        bool SafeCallGetBool(void* holder, void* fn, const BSFixedString* name, bool* outVal, bool* outResult) {
            __try {
                bool r = reinterpret_cast<GetGraphBoolFn>(fn)(holder, name, outVal);
                if (outResult) *outResult = r;
                return true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }
    }

    bool BDIInterface::SetGraphVarInt(Actor* actor, const char* varName, int value) {
        if (!actor || !varName || !varName[0]) return false;
        if (!IsReadableMem(actor, 0x24)) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetInt(holder, &name, static_cast<SInt32>(value), &accepted) && accepted;
    }

    bool BDIInterface::SetGraphVarFloat(Actor* actor, const char* varName, float value) {
        if (!actor || !varName || !varName[0]) return false;
        if (!IsReadableMem(actor, 0x24)) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetFloat(holder, &name, value, &accepted) && accepted;
    }

    bool BDIInterface::SetGraphVarBool(Actor* actor, const char* varName, bool value) {
        if (!actor || !varName || !varName[0]) return false;
        if (!IsReadableMem(actor, 0x24)) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallSetBool(holder, &name, value, &accepted) && accepted;
    }

    bool BDIInterface::GetGraphVarBool(Actor* actor, const char* varName, bool& outValue) {
        outValue = false;
        if (!actor || !varName || !varName[0]) return false;
        if (!IsReadableMem(actor, 0x24)) return false;
        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        void* fn = ReadVtblSlot(holder, 0x12); // verified GetGraphVariableBool
        if (!fn) return false;
        BSFixedString name(varName);
        bool accepted = false;
        return SafeCallGetBool(holder, fn, &name, &outValue, &accepted) && accepted;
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
        if (!IsReadableMem(actor, 0x24)) return false;

        void* holder = reinterpret_cast<UInt8*>(actor) + 0x20;
        void* fn = ReadVtblSlot(holder, kNotifySlot);
        if (!fn) {
            if (InterlockedIncrement(&g_eventLogCount) <= 16) {
                _MESSAGE("SkyDodgeLE [BDI]: SendGraphEvent '%s' holder=%p fn=NULL", eventName, holder);
            }
            return false;
        }

        BSFixedString ev(eventName);
        bool accepted = false;
        const bool ok = SafeCallNotify(holder, fn, &ev, &accepted);
        if ((!ok || !accepted) && InterlockedIncrement(&g_eventLogCount) <= 16) {
            _MESSAGE("SkyDodgeLE [BDI]: SendGraphEvent '%s' holder=%p fn=%p ok=%d accepted=%d",
                eventName, holder, fn, ok ? 1 : 0, accepted ? 1 : 0);
        }
        return ok && accepted;
    }

    void BDIInterface::SyncKeytraceVars(Actor* actor, const DodgeGraphVars& vars) {
        (void)actor;
        (void)vars;
    }

}
