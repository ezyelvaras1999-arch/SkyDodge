#include "CapturePopup.h"
#include "KhaosThemeAPI.h"

#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Callback implemented in InputHandler.cpp so async key capture saves through one path.
extern void SkyDodgeLE_OnAsyncCaptured(int targetId, int device, std::uint32_t code);
extern void SkyDodgeLE_OnAsyncCancelled();

namespace SkyDodgeLE::CapturePopup {

    namespace {
        constexpr const char* kClassName = "SkyDodgeLE_CapturePopupWnd";
        constexpr UINT_PTR kTimerAutoClose = 1001;
        constexpr UINT_PTR kTimerPollInput = 1002;
        constexpr UINT WM_APP_UPDATE  = WM_APP + 1;
        constexpr UINT WM_APP_CAPTURE = WM_APP + 2;
        constexpr UINT WM_APP_CLOSE   = WM_APP + 3;

        // Minimal dynamic XInput structs (avoids linking XInput.lib).
        struct XI_Gamepad {
            WORD  wButtons;
            BYTE  bLeftTrigger;
            BYTE  bRightTrigger;
            SHORT sThumbLX;
            SHORT sThumbLY;
            SHORT sThumbRX;
            SHORT sThumbRY;
        };
        struct XI_State {
            DWORD dwPacketNumber;
            XI_Gamepad Gamepad;
        };
        using XInputGetStateFn = DWORD (WINAPI *)(DWORD, XI_State*);
        XInputGetStateFn g_xinputGetState = nullptr;
        bool g_xinputTried = false;

        struct PopupTheme {
            COLORREF bg        = RGB(16, 18, 22);
            COLORREF border    = RGB(107, 116, 130);
            COLORREF frameBg   = RGB(24, 27, 33);
            COLORREF text      = RGB(232, 236, 242);
            COLORREF textDim   = RGB(140, 149, 164);
            COLORREF accent    = RGB(220, 230, 242);
            COLORREF saved     = RGB(118, 185, 138);
            int rounding       = 8;
            int frameRounding  = 5;
            float scale        = 1.0f;
            bool fromKhaos     = false;
        };

        COLORREF ToColorRef(const float rgba[4]) {
            const auto clampByte = [](float v) -> BYTE {
                if (v < 0.0f) v = 0.0f;
                if (v > 1.0f) v = 1.0f;
                return static_cast<BYTE>(v * 255.0f + 0.5f);
            };
            return RGB(clampByte(rgba[0]), clampByte(rgba[1]), clampByte(rgba[2]));
        }

        PopupTheme ReadKhaosTheme() {
            PopupTheme t{};
            HMODULE mod = GetModuleHandleA("KHAOS.dll");
            if (!mod) return t;
            auto getSnap = reinterpret_cast<KHAOS_UI_GetThemeSnapshotFn>(
                GetProcAddress(mod, "KHAOS_UI_GetThemeSnapshot"));
            if (!getSnap) return t;

            KHAOS_UI_ThemeSnapshot snap{};
            snap.apiVersion = KHAOS_UI_THEME_API_VERSION;
            snap.structSize = sizeof(snap);
            if (!getSnap(&snap)) return t;
            if (snap.colorCount < KHAOS_UI_COLOR_COUNT) return t;

            t.bg            = ToColorRef(snap.colors[KHAOS_UI_COLOR_POPUP_BG]);
            t.border        = ToColorRef(snap.colors[KHAOS_UI_COLOR_BORDER]);
            t.frameBg       = ToColorRef(snap.colors[KHAOS_UI_COLOR_FRAME_BG]);
            t.text          = ToColorRef(snap.colors[KHAOS_UI_COLOR_TEXT]);
            t.textDim       = ToColorRef(snap.colors[KHAOS_UI_COLOR_TEXT_DISABLED]);
            t.accent        = ToColorRef(snap.colors[KHAOS_UI_COLOR_CHECK_MARK]);
            t.rounding      = static_cast<int>((snap.popupRounding > 0.f ? snap.popupRounding : snap.windowRounding) + 0.5f);
            t.frameRounding = static_cast<int>(snap.frameRounding + 0.5f);
            t.scale         = (snap.uiScale >= 0.75f && snap.uiScale <= 2.0f) ? snap.uiScale : 1.0f;
            if (t.rounding < 2) t.rounding = 4;
            if (t.frameRounding < 2) t.frameRounding = 4;
            t.fromKhaos     = true;
            return t;
        }

        void EnsureXInput() {
            if (g_xinputTried) return;
            g_xinputTried = true;
            HMODULE m = LoadLibraryA("xinput1_3.dll");
            if (!m) m = LoadLibraryA("xinput9_1_0.dll");
            if (!m) m = LoadLibraryA("xinput1_4.dll");
            if (m) {
                g_xinputGetState = reinterpret_cast<XInputGetStateFn>(GetProcAddress(m, "XInputGetState"));
            }
        }

        HWND g_hwnd = nullptr;
        HWND g_prevFg = nullptr;
        HANDLE g_thread = nullptr;
        CRITICAL_SECTION g_lock;
        bool g_lockInit = false;

        int g_targetId = 0;
        bool g_captured = false;
        bool g_polling = false;
        DWORD g_armTick = 0;
        char g_keyText[64] = { 0 };
        PopupTheme g_theme{};

        void EnsureLock() {
            if (!g_lockInit) {
                InitializeCriticalSection(&g_lock);
                g_lockInit = true;
            }
        }

        const char* TargetTitle(int id) {
            switch (id) {
                case 1: return "DODGE INPUT";
                case 2: return "DODGE STYLE";
                case 3: return "SNEAK INPUT";
                default: return "INPUT";
            }
        }

        bool PollAsyncInput(int& outDev, std::uint32_t& outCode, bool& outCancel) {
            outDev = 0;
            outCode = 0;
            outCancel = false;

            // 1) Escape cancels, Tab ignored
            if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
                outCancel = true;
                return true;
            }

            // 2) Mouse buttons
            const struct { int vk; std::uint32_t code; } kMouse[] = {
                { VK_LBUTTON,  0 },
                { VK_RBUTTON,  1 },
                { VK_MBUTTON,  2 },
                { VK_XBUTTON1, 3 },
                { VK_XBUTTON2, 4 }
            };
            for (const auto& m : kMouse) {
                if (GetAsyncKeyState(m.vk) & 0x8000) {
                    outDev = 1;
                    outCode = m.code;
                    return true;
                }
            }

            // 3) Keyboard (skip mouse VKs, Esc, Tab, and generic Shift/Ctrl/Alt duplicates)
            for (int vk = 0x08; vk <= 0xDF; ++vk) {
                if (vk == VK_ESCAPE || vk == VK_TAB || vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU)
                    continue;
                if (!(GetAsyncKeyState(vk) & 0x8000))
                    continue;
                UINT sc = MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
                if (sc == 0) continue;
                // Extended keys for Skyrim LE DI scan codes
                if (vk == VK_RCONTROL) sc = 157;
                else if (vk == VK_RMENU) sc = 184;
                else if (vk == VK_RSHIFT) sc = 54;
                else if (vk == VK_HOME) sc = 199;
                else if (vk == VK_UP) sc = 200;
                else if (vk == VK_LEFT) sc = 203;
                else if (vk == VK_RIGHT) sc = 205;
                else if (vk == VK_END) sc = 207;
                else if (vk == VK_DOWN) sc = 208;
                else if (vk == VK_INSERT) sc = 210;
                else if (vk == VK_DELETE) sc = 211;
                outDev = 0;
                outCode = static_cast<std::uint32_t>(sc);
                return true;
            }

            // 4) Gamepad via XInput
            EnsureXInput();
            if (g_xinputGetState) {
                XI_State st{};
                if (g_xinputGetState(0, &st) == ERROR_SUCCESS) {
                    const WORD b = st.Gamepad.wButtons;
                    const WORD kPadBits[] = {
                        0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020,
                        0x0040, 0x0080, 0x0100, 0x0200, 0x1000, 0x2000, 0x4000, 0x8000
                    };
                    for (WORD bit : kPadBits) {
                        if (b & bit) {
                            outDev = 2;
                            outCode = static_cast<std::uint32_t>(bit);
                            return true;
                        }
                    }
                    if (st.Gamepad.bLeftTrigger > 120) {
                        outDev = 2; outCode = 0x0009; return true;
                    }
                    if (st.Gamepad.bRightTrigger > 120) {
                        outDev = 2; outCode = 0x000A; return true;
                    }
                }
            }
            return false;
        }

        void PaintPopup(HWND hwnd) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            int target = 0;
            bool captured = false;
            char text[64] = { 0 };
            PopupTheme th{};
            EnterCriticalSection(&g_lock);
            target = g_targetId;
            captured = g_captured;
            strncpy_s(text, g_keyText, _TRUNCATE);
            th = g_theme;
            LeaveCriticalSection(&g_lock);

            HBRUSH bg = CreateSolidBrush(th.bg);
            FillRect(hdc, &rc, bg);
            DeleteObject(bg);

            HPEN outerPen = CreatePen(PS_SOLID, 1, th.border);
            HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, outerPen));
            HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
            RoundRect(hdc, 0, 0, rc.right, rc.bottom, th.rounding * 2, th.rounding * 2);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(outerPen);

            SetBkMode(hdc, TRANSPARENT);

            HFONT titleFont = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, titleFont));
            SetTextColor(hdc, th.text);
            RECT titleRc{ 20, 12, rc.right - 20, 32 };
            DrawTextA(hdc, TargetTitle(target), -1, &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Empty highlighted capture slot while waiting
            RECT boxRc{ 26, 38, rc.right - 26, 80 };
            HBRUSH boxBg = CreateSolidBrush(th.frameBg);
            oldBrush = static_cast<HBRUSH>(SelectObject(hdc, boxBg));
            COLORREF slotBorder = captured ? th.saved : th.accent;
            HPEN boxPen = CreatePen(PS_SOLID, captured ? 2 : 1, slotBorder);
            oldPen = static_cast<HPEN>(SelectObject(hdc, boxPen));
            RoundRect(hdc, boxRc.left, boxRc.top, boxRc.right, boxRc.bottom, th.frameRounding * 2, th.frameRounding * 2);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(boxBg);
            DeleteObject(boxPen);

            HFONT keyFont = CreateFontA(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, keyFont);
            SetTextColor(hdc, captured ? th.saved : th.text);
            if (text[0] != '\0') {
                DrawTextA(hdc, text, -1, &boxRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            HFONT hintFont = CreateFontA(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, hintFont);
            SetTextColor(hdc, th.textDim);
            RECT hintRc{ 14, 88, rc.right - 14, 108 };
            DrawTextA(hdc,
                captured ? "Saved" : "Press a key or Esc to cancel.",
                -1, &hintRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, oldFont);
            DeleteObject(titleFont);
            DeleteObject(keyFont);
            DeleteObject(hintFont);
            EndPaint(hwnd, &ps);
        }

        void RestoreGameFocus() {
            if (g_prevFg && IsWindow(g_prevFg)) {
                SetForegroundWindow(g_prevFg);
            }
            g_prevFg = nullptr;
        }

        LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
            switch (msg) {
                case WM_PAINT:
                    PaintPopup(hwnd);
                    return 0;
                case WM_APP_UPDATE:
                    KillTimer(hwnd, kTimerAutoClose);
                    KillTimer(hwnd, kTimerPollInput);
                    if (!g_prevFg) {
                        HWND fg = GetForegroundWindow();
                        if (fg && fg != hwnd) g_prevFg = fg;
                    }
                    ShowWindow(hwnd, SW_SHOW);
                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
                    SetForegroundWindow(hwnd);
                    SetFocus(hwnd);
                    InvalidateRect(hwnd, nullptr, TRUE);
                    SetTimer(hwnd, kTimerPollInput, 16, nullptr);
                    return 0;
                case WM_APP_CAPTURE:
                    KillTimer(hwnd, kTimerPollInput);
                    InvalidateRect(hwnd, nullptr, TRUE);
                    SetTimer(hwnd, kTimerAutoClose, 420, nullptr);
                    return 0;
                case WM_APP_CLOSE:
                    KillTimer(hwnd, kTimerAutoClose);
                    KillTimer(hwnd, kTimerPollInput);
                    ShowWindow(hwnd, SW_HIDE);
                    RestoreGameFocus();
                    return 0;
                case WM_TIMER:
                    if (wp == kTimerAutoClose) {
                        KillTimer(hwnd, kTimerAutoClose);
                        ShowWindow(hwnd, SW_HIDE);
                        RestoreGameFocus();
                    } else if (wp == kTimerPollInput) {
                        bool polling = false;
                        int target = 0;
                        DWORD armTick = 0;
                        EnterCriticalSection(&g_lock);
                        polling = g_polling;
                        target = g_targetId;
                        armTick = g_armTick;
                        LeaveCriticalSection(&g_lock);
                        if (!polling) {
                            KillTimer(hwnd, kTimerPollInput);
                            return 0;
                        }
                        if (GetTickCount() - armTick < 250) {
                            return 0;
                        }
                        int dev = 0;
                        std::uint32_t code = 0;
                        bool cancelled = false;
                        if (PollAsyncInput(dev, code, cancelled)) {
                            EnterCriticalSection(&g_lock);
                            g_polling = false;
                            LeaveCriticalSection(&g_lock);
                            KillTimer(hwnd, kTimerPollInput);
                            if (cancelled) {
                                SkyDodgeLE_OnAsyncCancelled();
                                ShowWindow(hwnd, SW_HIDE);
                                RestoreGameFocus();
                            } else {
                                SkyDodgeLE_OnAsyncCaptured(target, dev, code);
                            }
                        }
                    }
                    return 0;
                default:
                    return DefWindowProcA(hwnd, msg, wp, lp);
            }
        }

        DWORD WINAPI PopupThreadProc(LPVOID) {
            WNDCLASSEXA wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = PopupProc;
            wc.hInstance = GetModuleHandleA(nullptr);
            wc.lpszClassName = kClassName;
            wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
            RegisterClassExA(&wc);

            const int w = 340;
            const int h = 118;
            const int sx = GetSystemMetrics(SM_CXSCREEN);
            const int x = (sx - w) / 2;
            const int y = 72;

            g_hwnd = CreateWindowExA(
                WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                kClassName, "SkyDodgeLE Capture",
                WS_POPUP,
                x, y, w, h,
                nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);

            if (!g_hwnd) return 0;

            HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, 16, 16);
            SetWindowRgn(g_hwnd, rgn, TRUE);

            PostMessageA(g_hwnd, WM_APP_UPDATE, 0, 0);

            MSG msg;
            while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
            return 0;
        }
    }

    const char* FormatInputName(int device, std::uint32_t code) {
        static char buf[48];
        if (device == 1) {
            switch (code) {
                case 0: return "Mouse Left";
                case 1: return "Mouse Right";
                case 2: return "Mouse Middle";
                case 3: return "Mouse 4";
                case 4: return "Mouse 5";
                case 5: return "Mouse 6";
                case 6: return "Mouse 7";
                case 7: return "Mouse 8";
                case 8: return "Wheel Up";
                case 9: return "Wheel Down";
                default:
                    std::snprintf(buf, sizeof(buf), "Mouse %u", code);
                    return buf;
            }
        }
        if (device == 2) {
            switch (code) {
                case 0x0001: return "Pad Up";
                case 0x0002: return "Pad Down";
                case 0x0004: return "Pad Left";
                case 0x0008: return "Pad Right";
                case 0x0010: return "Pad Start";
                case 0x0020: return "Pad Back";
                case 0x0040: return "Pad L3";
                case 0x0080: return "Pad R3";
                case 0x0100: return "Pad LB";
                case 0x0200: return "Pad RB";
                case 0x1000: return "Pad A";
                case 0x2000: return "Pad B";
                case 0x4000: return "Pad X";
                case 0x8000: return "Pad Y";
                case 0x0009: return "Pad LT";
                case 0x000A: return "Pad RT";
                default:
                    std::snprintf(buf, sizeof(buf), "Pad 0x%X", code);
                    return buf;
            }
        }
        switch (code) {
            case 1:   return "Esc";
            case 14:  return "Backspace";
            case 15:  return "Tab";
            case 28:  return "Enter";
            case 29:  return "LCtrl";
            case 42:  return "LShift";
            case 54:  return "RShift";
            case 56:  return "LAlt";
            case 57:  return "Space";
            case 58:  return "CapsLock";
            case 157: return "RCtrl";
            case 184: return "RAlt";
            case 199: return "Home";
            case 200: return "Up";
            case 203: return "Left";
            case 205: return "Right";
            case 207: return "End";
            case 208: return "Down";
            case 210: return "Insert";
            case 211: return "Delete";
            default: break;
        }
        UINT vk = MapVirtualKeyA(code, MAPVK_VSC_TO_VK);
        if (vk != 0) {
            UINT lp = (code << 16);
            if (GetKeyNameTextA(static_cast<LONG>(lp), buf, sizeof(buf)) > 0) {
                return buf;
            }
        }
        std::snprintf(buf, sizeof(buf), "Key %u", code);
        return buf;
    }

    void Show(int targetId) {
        EnsureLock();
        PopupTheme th = ReadKhaosTheme();
        EnterCriticalSection(&g_lock);
        g_targetId = targetId;
        g_captured = false;
        g_polling = true;
        g_armTick = GetTickCount();
        g_keyText[0] = '\0';
        g_theme = th;
        LeaveCriticalSection(&g_lock);

        if (!g_hwnd) {
            if (!g_thread) {
                g_thread = CreateThread(nullptr, 0, PopupThreadProc, nullptr, 0, nullptr);
            }
            return;
        }
        PostMessageA(g_hwnd, WM_APP_UPDATE, 0, 0);
    }

    void ShowCaptured(int device, std::uint32_t code) {
        EnsureLock();
        const char* name = FormatInputName(device, code);
        EnterCriticalSection(&g_lock);
        g_captured = true;
        g_polling = false;
        strncpy_s(g_keyText, name, _TRUNCATE);
        LeaveCriticalSection(&g_lock);

        if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_CAPTURE, 0, 0);
        }
    }

    void Close() {
        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_polling = false;
        LeaveCriticalSection(&g_lock);
        if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_CLOSE, 0, 0);
        }
    }

}
