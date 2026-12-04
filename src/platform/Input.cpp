#include "platform/Input.h"

#include <windows.h>

#include "core/AppState.h"
#include "core/InputRules.h"
#include "core/Messages.h"

namespace {

// Generic Desktop usage page and the keyboard/mouse top-level collections.
constexpr USHORT kUsagePageGenericDesktop = 0x01;
constexpr USHORT kUsageKeyboard = 0x06;
constexpr USHORT kUsageMouse = 0x02;

void InitDevice(_Out_ RAWINPUTDEVICE& device, _In_ USHORT usage, _In_ DWORD flags,
                _In_opt_ HWND target) noexcept
{
    device.usUsagePage = kUsagePageGenericDesktop;
    device.usUsage = usage;
    device.dwFlags = flags;
    device.hwndTarget = target;
}

// Adds the presses found in one packet. At most one WM_APP_INPUT is posted
// until the queued message is handled, so fast input cannot flood the queue.
void CountPresses(_Inout_ AppState& state, _In_ unsigned presses) noexcept
{
    if (presses == 0)
        return;

    state.clicks += presses;
    if (state.hwnd != nullptr && !state.inputPending
        && PostMessageW(state.hwnd, WM_APP_INPUT, 0, 0))
    {
        state.inputPending = true;
    }
}

} // namespace

void Input::Install(_Inout_ AppState& state) noexcept
{
    if (state.hwnd == nullptr)
        return;

    RAWINPUTDEVICE devices[2]{};
    InitDevice(devices[0], kUsageKeyboard, RIDEV_INPUTSINK, state.hwnd);
    InitDevice(devices[1], kUsageMouse, RIDEV_INPUTSINK, state.hwnd);

    // Registration belongs to the process and survives while the window exists.
    // Raw Input replaces low-level hooks because Windows removes a hook after a
    // callback timeout without clearing the handle; recovering from that would
    // need a watchdog timer. Repeating this call on show, unlock and resume
    // retries a failed registration. The pressed-key mask is not reset: a key
    // held across a re-registration must not count again on auto-repeat.
    RegisterRawInputDevices(devices, ARRAYSIZE(devices), sizeof(RAWINPUTDEVICE));
}

void Input::Uninstall() noexcept
{
    RAWINPUTDEVICE devices[2]{};
    InitDevice(devices[0], kUsageKeyboard, RIDEV_REMOVE, nullptr);
    InitDevice(devices[1], kUsageMouse, RIDEV_REMOVE, nullptr);
    RegisterRawInputDevices(devices, ARRAYSIZE(devices), sizeof(RAWINPUTDEVICE));
}

void Input::HandleRawInput(_Inout_ AppState& state, _In_ LPARAM lParam) noexcept
{
    RAWINPUT raw{};
    UINT size = static_cast<UINT>(sizeof(raw));
    const UINT copied = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT,
                                        &raw, &size, sizeof(RAWINPUTHEADER));
    if (copied == static_cast<UINT>(-1) || copied < static_cast<UINT>(sizeof(RAWINPUTHEADER)))
        return;

    // A PIN typed on the lock screen must not drum the hidden cat or inflate
    // the counter. Press and release still update the mask; unlock clears it,
    // so a key still held across unlock can count once on auto-repeat.
    const bool count = !state.locked && !state.lockScreen;

    unsigned presses = 0;
    if (raw.header.dwType == RIM_TYPEKEYBOARD)
        presses = InputRules::ApplyKeyboard(state.inputMask, raw.data.keyboard, count);
    else if (raw.header.dwType == RIM_TYPEMOUSE)
        presses = InputRules::ApplyMouse(state.inputMask, raw.data.mouse, count);

    CountPresses(state, presses);
}
