#pragma once

#include <cstdint>

namespace SkyDodgeLE::CapturePopup {
    // Shows Nordic-themed capture popup and starts async key capture (matches KHAOS.dll).
    // targetId: 1 = Dodge Input, 2 = Dodge Style, 3 = Sneak Input
    void Show(int targetId);

    // Displays captured input name inside the highlighted slot and auto-closes after ~420ms.
    void ShowCaptured(int device, std::uint32_t code);

    // Immediately hides the popup and restores previous foreground window focus.
    void Close();

    // Formats a readable name for a Skyrim LE input (device: 0=KB DI scan code, 1=Mouse, 2=Gamepad).
    const char* FormatInputName(int device, std::uint32_t code);
}
