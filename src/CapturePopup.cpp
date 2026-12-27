#include "CapturePopup.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

namespace SkyDodgeLE::CapturePopup {

    namespace {
        constexpr const char* kClassName = "SkyDodgeLE_CapturePopupWnd";
        constexpr UINT_PTR kTimerAutoClose = 1001;
        constexpr UINT WM_APP_UPDATE  = WM_APP + 1;
        constexpr UINT WM_APP_CAPTURE = WM_APP + 2;
        constexpr UINT WM_APP_CLOSE   = WM_APP + 3;

        HWND g_hwnd = nullptr;
        HWND g_prevFg = nullptr;
        HANDLE g_thread = nullptr;
        CRITICAL_SECTION g_lock;
        bool g_lockInit = false;

        int g_targetId = 0;
        bool g_captured = false;
        char g_keyText[64] = { 0 };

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

        void PaintPopup(HWND hwnd) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            // Nordic charcoal card
            HBRUSH bg = CreateSolidBrush(RGB(15, 17, 21));
            FillRect(hdc, &rc, bg);
            DeleteObject(bg);

            int target = 0;
            bool captured = false;
            char text[64] = { 0 };
            EnterCriticalSection(&g_lock);
            target = g_targetId;
            captured = g_captured;
            strncpy_s(text, g_keyText, _TRUNCATE);
            LeaveCriticalSection(&g_lock);

            // Subtle Nordic outer border (rounded)
            HPEN outerPen = CreatePen(PS_SOLID, 1, RGB(107, 116, 130));
            HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, outerPen));
            HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
            RoundRect(hdc, 0, 0, rc.right, rc.bottom, 10, 10);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(outerPen);

            SetBkMode(hdc, TRANSPARENT);

            // Header label (left/clean Nordic)
            HFONT titleFont = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, titleFont));
            SetTextColor(hdc, RGB(196, 204, 216));
            RECT titleRc{ 20, 14, rc.right - 20, 34 };
            DrawTextA(hdc, TargetTitle(target), -1, &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Highlighted capture slot (EMPTY while waiting)
            RECT boxRc{ 26, 40, rc.right - 26, 82 };
            HBRUSH boxBg = CreateSolidBrush(RGB(24, 27, 33));
            oldBrush = static_cast<HBRUSH>(SelectObject(hdc, boxBg));
            COLORREF accent = captured ? RGB(118, 185, 138) : RGB(220, 230, 242);
            HPEN boxPen = CreatePen(PS_SOLID, captured ? 2 : 1, accent);
            oldPen = static_cast<HPEN>(SelectObject(hdc, boxPen));
            RoundRect(hdc, boxRc.left, boxRc.top, boxRc.right, boxRc.bottom, 6, 6);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(boxBg);
            DeleteObject(boxPen);

            HFONT keyFont = CreateFontA(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, keyFont);
            SetTextColor(hdc, captured ? RGB(214, 244, 222) : RGB(236, 240, 245));
            if (text[0] != '\0') {
                DrawTextA(hdc, text, -1, &boxRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            // Minimal hint footer
            HFONT hintFont = CreateFontA(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, hintFont);
            SetTextColor(hdc, RGB(130, 140, 156));
            RECT hintRc{ 14, 88, rc.right - 14, 108 };
            DrawTextA(hdc,
                captured ? "Saved" : "KB / Mouse / Gamepad   |   Esc cancels",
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
                    return 0;
                case WM_APP_CAPTURE:
                    InvalidateRect(hwnd, nullptr, TRUE);
                    SetTimer(hwnd, kTimerAutoClose, 420, nullptr);
                    return 0;
                case WM_APP_CLOSE:
                    KillTimer(hwnd, kTimerAutoClose);
                    ShowWindow(hwnd, SW_HIDE);
                    RestoreGameFocus();
                    return 0;
                case WM_TIMER:
                    if (wp == kTimerAutoClose) {
                        KillTimer(hwnd, kTimerAutoClose);
                        ShowWindow(hwnd, SW_HIDE);
                        RestoreGameFocus();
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

            HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, 10, 10);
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
            case 1:  return "Esc";
            case 14: return "Backspace";
            case 15: return "Tab";
            case 28: return "Enter";
            case 29: return "LCtrl";
            case 42: return "LShift";
            case 54: return "RShift";
            case 56: return "LAlt";
            case 57: return "Space";
            case 58: return "CapsLock";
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
        EnterCriticalSection(&g_lock);
        g_targetId = targetId;
        g_captured = false;
        g_keyText[0] = '\0'; // Starts empty while waiting!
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
        strncpy_s(g_keyText, name, _TRUNCATE);
        LeaveCriticalSection(&g_lock);

        if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_CAPTURE, 0, 0);
        }
    }

    void Close() {
        if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_CLOSE, 0, 0);
        }
    }

}
