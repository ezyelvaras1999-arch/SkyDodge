#include "BDIInterface.h"
#include "Config.h"

namespace SkyDodgeLE {

    namespace {
        // Exact TESV.exe 1.9.32.0 layout verified from NahIDWin-2-main:
        //   holder = (UInt8*)actor + 0x20  (IAnimationGraphManagerHolder)
        //   vtable slot 1 = NotifyAnimationGraph(const BSFixedString*)
        constexpr int kNotifySlot = 1;
        typedef bool (__thiscall *NotifyGraphFn)(void*, const BSFixedString*);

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
    }

    void BDIInterface::SyncGraphVars(Actor* actor, const DodgeGraphVars& vars) {
        if (!actor || !Config::Get().Data().enableBDI) return;
        if (Config::Get().Data().enableKeytraceSync) {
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
