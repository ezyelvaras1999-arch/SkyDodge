#pragma once
#include <cstdint>

namespace SkyDodgeLE::CapturePopup {

    // Opens a topmost Win32 dark Nordic-style popup for live input capture.
    // The input box starts EMPTY while listening, displays the captured key name
    // immediately when pressed, and closes automatically after ~380ms.
    void Show(int targetId);

    // Displays the captured input name inside the highlighted box and schedules auto-close.
    void ShowCaptured(int device, std::uint32_t code);

    // Closes immediately (e.g., on Esc cancel).
    void Close();

    // Formats a Skyrim DX scancode / mouse button / gamepad button into a readable name.
    const char* FormatInputName(int device, std::uint32_t code);

}
