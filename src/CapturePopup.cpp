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
                case 1: return "DODGE KEY";
                case 2: return "STYLE TOGGLE KEY";
                case 3: return "SNEAK KEY (SWAP)";
                default: return "INPUT CAPTURE";
            }
        }

        void PaintPopup(HWND hwnd) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            // Dark Nordic 6.1 card background
            HBRUSH bg = CreateSolidBrush(RGB(20, 22, 26));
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

            // Outer border
            HPEN outerPen = CreatePen(PS_SOLID, 1, RGB(58, 65, 77));
            HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, outerPen));
            HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
            Rectangle(hdc, 0, 0, rc.right, rc.bottom);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(outerPen);

            SetBkMode(hdc, TRANSPARENT);

            // Header label
            HFONT titleFont = CreateFontA(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, titleFont));
            SetTextColor(hdc, RGB(190, 198, 212));
            RECT titleRc{ 16, 12, rc.right - 16, 34 };
            DrawTextA(hdc, TargetTitle(target), -1, &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Highlighted capture box (starts EMPTY while waiting!)
            RECT boxRc{ 24, 42, rc.right - 24, 86 };
            HBRUSH boxBg = CreateSolidBrush(RGB(13, 15, 18));
            FillRect(hdc, &boxRc, boxBg);
            DeleteObject(boxBg);

            COLORREF accent = captured ? RGB(63, 185, 80) : RGB(88, 166, 255);
            HPEN boxPen = CreatePen(PS_SOLID, 2, accent);
            oldPen = static_cast<HPEN>(SelectObject(hdc, boxPen));
            oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
            Rectangle(hdc, boxRc.left, boxRc.top, boxRc.right, boxRc.bottom);
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(boxPen);

            HFONT keyFont = CreateFontA(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, keyFont);
            SetTextColor(hdc, captured ? RGB(230, 255, 235) : RGB(230, 234, 240));
            if (text[0] != '\0') {
                DrawTextA(hdc, text, -1, &boxRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            // Hint footer
            HFONT hintFont = CreateFontA(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, "Segoe UI");
            SelectObject(hdc, hintFont);
            SetTextColor(hdc, RGB(125, 134, 150));
            RECT hintRc{ 12, 92, rc.right - 12, 114 };
            DrawTextA(hdc,
                captured ? "Saved!" : "Press KB / Mouse / Gamepad   |   Esc cancels   |   Tab ignored",
                -1, &hintRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, oldFont);
            DeleteObject(titleFont);
            DeleteObject(keyFont);
            DeleteObject(hintFont);
            EndPaint(hwnd, &ps);
        }

        LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
            switch (msg) {
                case WM_PAINT:
                    PaintPopup(hwnd);
                    return 0;
                case WM_APP_UPDATE:
                    KillTimer(hwnd, kTimerAutoClose);
                    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                    InvalidateRect(hwnd, nullptr, TRUE);
                    return 0;
                case WM_APP_CAPTURE:
                    InvalidateRect(hwnd, nullptr, TRUE);
                    SetTimer(hwnd, kTimerAutoClose, 420, nullptr);
                    return 0;
                case WM_APP_CLOSE:
                    KillTimer(hwnd, kTimerAutoClose);
                    ShowWindow(hwnd, SW_HIDE);
                    return 0;
                case WM_TIMER:
                    if (wp == kTimerAutoClose) {
                        KillTimer(hwnd, kTimerAutoClose);
                        ShowWindow(hwnd, SW_HIDE);
                    }
                    return 0;
                case WM_MOUSEACTIVATE:
                    return MA_NOACTIVATE;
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

            const int w = 360;
            const int h = 122;
            const int sx = GetSystemMetrics(SM_CXSCREEN);
            const int x = (sx - w) / 2;
            const int y = 64;

            g_hwnd = CreateWindowExA(
                WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                kClassName, "SkyDodgeLE Capture",
                WS_POPUP,
                x, y, w, h,
                nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);

            if (!g_hwnd) return 0;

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
                default:
                    std::snprintf(buf, sizeof(buf), "Mouse %u", code);
                    return buf;
            }
        }
        if (device == 2) {
            switch (code) {
                case 266: return "Pad D-Up";
                case 267: return "Pad D-Down";
                case 268: return "Pad D-Left";
                case 269: return "Pad D-Right";
                case 270: return "Pad Start";
                case 271: return "Pad Back";
                case 272: return "Pad LS";
                case 273: return "Pad RS";
                case 274: return "Pad LB";
                case 275: return "Pad RB";
                case 276: return "Pad A";
                case 277: return "Pad B";
                case 278: return "Pad X";
                case 279: return "Pad Y";
                case 280: return "Pad LT";
                case 281: return "Pad RT";
                default:
                    std::snprintf(buf, sizeof(buf), "Gamepad %u", code);
                    return buf;
            }
        }
        switch (code) {
            case 1:  return "Esc";
            case 14: return "Backspace";
            case 15: return "Tab";
            case 16: return "Q";
            case 17: return "W";
            case 18: return "E";
            case 19: return "R";
            case 20: return "T";
            case 21: return "Y";
            case 22: return "U";
            case 23: return "I";
            case 24: return "O";
            case 25: return "P";
            case 28: return "Enter";
            case 29: return "Left Ctrl";
            case 30: return "A";
            case 31: return "S";
            case 32: return "D";
            case 33: return "F";
            case 34: return "G";
            case 35: return "H";
            case 36: return "J";
            case 37: return "K";
            case 38: return "L";
            case 42: return "Left Shift";
            case 44: return "Z";
            case 45: return "X";
            case 46: return "C";
            case 47: return "V";
            case 48: return "B";
            case 49: return "N";
            case 50: return "M";
            case 54: return "Right Shift";
            case 56: return "Left Alt";
            case 57: return "Space";
            case 58: return "Caps Lock";
            case 157: return "Right Ctrl";
            case 184: return "Right Alt";
            default:
                std::snprintf(buf, sizeof(buf), "Key %u", code);
                return buf;
        }
    }

    void Show(int targetId) {
        EnsureLock();
        EnterCriticalSection(&g_lock);
        g_targetId = targetId;
        g_captured = false;
        g_keyText[0] = '\0'; // Starts empty while waiting!
        LeaveCriticalSection(&g_lock);

        if (!g_thread) {
            g_thread = CreateThread(nullptr, 0, PopupThreadProc, nullptr, 0, nullptr);
        } else if (g_hwnd) {
            PostMessageA(g_hwnd, WM_APP_UPDATE, 0, 0);
        }
    }

    void ShowCaptured(int device, std::uint32_t code) {
        EnsureLock();
        const char* name = FormatInputName(device, code);
        EnterCriticalSection(&g_lock);
        g_captured = true;
        strncpy_s(g_keyText, name, _TRUNCATE);
        LeaveCriticalSection(&g_lock);
        if (g_hwnd) PostMessageA(g_hwnd, WM_APP_CAPTURE, 0, 0);
    }

    void Close() {
        if (g_hwnd) PostMessageA(g_hwnd, WM_APP_CLOSE, 0, 0);
    }

}
