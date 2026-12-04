#pragma once

#include <windows.h>
#include <sal.h>

struct AppState;

// Global keyboard and mouse counting through Raw Input. The devices are
// registered for the whole process with RIDEV_INPUTSINK, so presses are counted
// even while the cat is hidden; visibility only gates the animation. Presses on
// the lock screen or a secure desktop are not counted.
//
// Raw Input is used instead of WH_KEYBOARD_LL/WH_MOUSE_LL because Windows
// silently removes a low-level hook whose callback times out, and the
// application cannot tell that the handle became stale. Reinstalling hooks
// would therefore need a watchdog timer; Raw Input has no timeout-sensitive
// callback at all. The tradeoff is that Raw Input does not flag injected
// input, so synthetic keystrokes are counted too.
namespace Input {

// Registers the keyboard and mouse with RIDEV_INPUTSINK. Calling it again is
// safe and retries a failed registration. The pressed-key mask is deliberately
// kept, so a key held across a re-registration does not count again on
// auto-repeat.
void Install(_Inout_ AppState& state) noexcept;

// Unregisters the Raw Input devices.
void Uninstall() noexcept;

// Handles WM_INPUT: counts key and mouse-button transitions.
void HandleRawInput(_Inout_ AppState& state, _In_ LPARAM lParam) noexcept;

} // namespace Input
