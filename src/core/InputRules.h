#pragma once

#include <windows.h>
#include <sal.h>

#include <cstddef>

#include "core/Types.h"

// Pure Raw Input rules shared by the input handler and its tests. The Win32
// message plumbing stays in platform/Input.cpp; these functions only update the
// pressed-key mask and report how many new presses a packet contains.
namespace InputRules {

// Indexes into InputMask::buttons.
inline constexpr std::size_t kButtonLeft = 0;
inline constexpr std::size_t kButtonRight = 1;
inline constexpr std::size_t kButtonMiddle = 2;
inline constexpr std::size_t kButtonX1 = 3;
inline constexpr std::size_t kButtonX2 = 4;

// Virtual keys that Raw Input can deliver but that are not real presses.
constexpr bool IsTrackedVirtualKey(_In_ USHORT vk) noexcept
{
    return vk < 256 && vk != VK_PACKET && vk != VK_PROCESSKEY && vk != 0xFF;
}

namespace Detail {

// Raw Input reports both Shift keys as VK_SHIFT, both Ctrl keys as VK_CONTROL
// and both Alt keys as VK_MENU, so indexing by VKey alone would make the second
// modifier look like auto-repeat. The scan code separates the Shift keys
// (0x2A left, 0x36 right); RI_KEY_E0 marks the right Ctrl and Alt.
constexpr USHORT ModifierSlot(_In_ const RAWKEYBOARD& keyboard) noexcept
{
    const USHORT vk = keyboard.VKey;
    const bool extended = (keyboard.Flags & RI_KEY_E0) != 0;

    if (vk == VK_SHIFT)
    {
        switch (keyboard.MakeCode)
        {
        case 0x2A:
            return VK_LSHIFT;
        case 0x36:
            return VK_RSHIFT;
        default:
            // Remote or injected packets may carry no scan code; the generic
            // slot keeps the press counted instead of guessing a side.
            return VK_SHIFT;
        }
    }
    if (vk == VK_CONTROL)
        return extended ? VK_RCONTROL : VK_LCONTROL;
    if (vk == VK_MENU)
        return extended ? VK_RMENU : VK_LMENU;
    return vk;
}

// Records one transition. A bit that is already set means auto-repeat and is
// ignored; `count` is false on the lock screen, where a PIN must not drum the
// cat but the mask still has to follow the physical key.
inline unsigned CountPress(_Inout_ bool& pressed, _In_ bool count) noexcept
{
    if (pressed)
        return 0;

    pressed = true;
    return count ? 1u : 0u;
}

} // namespace Detail

// Applies one keyboard packet and returns the number of new presses. A key
// release clears its bit; an untracked virtual key changes nothing.
inline unsigned ApplyKeyboard(_Inout_ InputMask& mask, _In_ const RAWKEYBOARD& keyboard,
                              _In_ bool count) noexcept
{
    if (!IsTrackedVirtualKey(keyboard.VKey))
        return 0;

    // Left and right modifiers share one VKey, so the side is resolved before
    // the mask is indexed; a release then clears the slot of that side only.
    const USHORT slot = Detail::ModifierSlot(keyboard);

    if ((keyboard.Flags & RI_KEY_BREAK) != 0)
    {
        mask.keys[slot] = false;
        return 0;
    }

    return Detail::CountPress(mask.keys[slot], count);
}

// Applies one mouse packet and returns the number of newly pressed buttons.
// Flags for buttons that are not tracked (wheel, horizontal wheel) are ignored.
inline unsigned ApplyMouse(_Inout_ InputMask& mask, _In_ const RAWMOUSE& mouse,
                           _In_ bool count) noexcept
{
    const USHORT flags = mouse.usButtonFlags;
    unsigned presses = 0;

    const auto button = [&](USHORT down, USHORT up, std::size_t index) noexcept
    {
        if ((flags & down) != 0)
            presses += Detail::CountPress(mask.buttons[index], count);
        if ((flags & up) != 0)
            mask.buttons[index] = false;
    };

    button(RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP, kButtonLeft);
    button(RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP, kButtonRight);
    button(RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, kButtonMiddle);
    button(RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP, kButtonX1);
    button(RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP, kButtonX2);

    return presses;
}

// Forgets every key and button that was down. Windows does not deliver the
// release of a key pressed before a secure desktop appeared, so the mask is
// reset on session unlock/logon and display-on. A key held across a UAC prompt
// or Ctrl+Alt+Del can still swallow its next press.
inline void ResetMask(_Inout_ InputMask& mask) noexcept
{
    mask = InputMask{};
}

} // namespace InputRules
