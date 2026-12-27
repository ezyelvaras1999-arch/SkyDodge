#include "FrameTick.h"
#include "DodgeController.h"

namespace SkyDodgeLE {
namespace FrameTick {
    typedef HRESULT (WINAPI *PresentFn)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
    static PresentFn g_origPresent = nullptr;
    static void** g_hookedVtbl = nullptr;
    static bool g_inTick = false;

    static HRESULT WINAPI HookPresent(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND hwnd, const RGNDATA* dirty) {
        if (!g_inTick) {
            g_inTick = true;
            static DWORD s_lastTick = 0;
            static volatile LONG s_logged = 0;
            const DWORD now = GetTickCount();
            if (s_lastTick != 0) {
                float dt = (now - s_lastTick) * 0.001f;
                if (dt < 0.0f) dt = 0.0f;
                if (dt > 0.1f) dt = 0.1f;
                if (InterlockedCompareExchange(&s_logged, 1, 0) == 0) {
                    _MESSAGE("SkyDodgeLE: Present frame tick active (gameplay updates running).");
                }
                __try { DodgeController::Get().Update(dt); } __except (EXCEPTION_EXECUTE_HANDLER) {}
            }
            s_lastTick = now;
            g_inTick = false;
        }
        return g_origPresent ? g_origPresent(dev, src, dst, hwnd, dirty) : D3D_OK;
    }

    static bool PatchVtbl(void** vtbl) {
        if (!vtbl || vtbl == g_hookedVtbl || vtbl[17] == reinterpret_cast<void*>(&HookPresent)) return false;
        DWORD oldProt = 0;
        if (!VirtualProtect(&vtbl[17], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt)) return false;
        if (!g_origPresent) g_origPresent = reinterpret_cast<PresentFn>(vtbl[17]);
        vtbl[17] = reinterpret_cast<void*>(&HookPresent);
        DWORD tmp = 0;
        VirtualProtect(&vtbl[17], sizeof(void*), oldProt, &tmp);
        g_hookedVtbl = vtbl;
        return true;
    }

    bool Install() {
        if (g_origPresent) return true;
        __try {
            HMODULE d3d = GetModuleHandleA("d3d9.dll");
            if (!d3d) return false;
            typedef IDirect3D9* (WINAPI *CreateFn)(UINT);
            CreateFn create9 = reinterpret_cast<CreateFn>(GetProcAddress(d3d, "Direct3DCreate9"));
            if (!create9) return false;
            IDirect3D9* pD3D = create9(D3D_SDK_VERSION);
            if (!pD3D) return false;
            HWND hWnd = CreateWindowExA(0, "STATIC", "SDT", WS_OVERLAPPED, 0, 0, 16, 16, HWND_MESSAGE, nullptr, GetModuleHandleA(nullptr), nullptr);
            if (!hWnd) { pD3D->Release(); return false; }
            D3DPRESENT_PARAMETERS pp{};
            pp.Windowed = TRUE;
            pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
            pp.hDeviceWindow = hWnd;
            pp.BackBufferFormat = D3DFMT_UNKNOWN;
            IDirect3DDevice9* pDev = nullptr;
            HRESULT hr = pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &pp, &pDev);
            if (FAILED(hr) || !pDev)
                hr = pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, hWnd,
                    D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &pDev);
            bool ok = false;
            if (SUCCEEDED(hr) && pDev) {
                ok = PatchVtbl(*reinterpret_cast<void***>(pDev));
                pDev->Release();
            }
            pD3D->Release();
            DestroyWindow(hWnd);
            return ok;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
}
}
