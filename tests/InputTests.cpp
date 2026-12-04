#include "pch.h"

#include "core/InputRules.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

constexpr USHORT kKeyA = 'A';

RAWKEYBOARD Key(USHORT vk, USHORT flags = 0, USHORT makeCode = 0) noexcept
{
    RAWKEYBOARD keyboard{};
    keyboard.VKey = vk;
    keyboard.Flags = flags;
    keyboard.MakeCode = makeCode;
    return keyboard;
}

RAWMOUSE Mouse(USHORT buttonFlags) noexcept
{
    RAWMOUSE mouse{};
    mouse.usButtonFlags = buttonFlags;
    return mouse;
}

} // namespace

TEST_CLASS(InputTests)
{
public:
    TEST_METHOD(Keyboard_PressCountsOnce)
    {
        InputMask mask{};

        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::IsTrue(mask.keys[kKeyA]);
    }

    TEST_METHOD(Keyboard_AutoRepeatIsIgnored)
    {
        InputMask mask{};

        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::IsTrue(mask.keys[kKeyA]);
    }

    TEST_METHOD(Keyboard_ReleaseAllowsTheNextPress)
    {
        InputMask mask{};

        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA, RI_KEY_BREAK), true));
        Assert::IsFalse(mask.keys[kKeyA]);
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
    }

    TEST_METHOD(Keyboard_ShiftKeysHaveSeparateSlots)
    {
        InputMask mask{};

        // Raw Input reports both Shift keys as VK_SHIFT; the scan code tells
        // them apart, so the second one is a press and not auto-repeat.
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_SHIFT, 0, 0x2A), true));
        Assert::IsTrue(mask.keys[VK_LSHIFT]);
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_SHIFT, 0, 0x36), true));
        Assert::IsTrue(mask.keys[VK_RSHIFT]);

        // Releasing one Shift keeps the other held, so its auto-repeat stays
        // ignored instead of drumming the cat.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(
                                 mask, Key(VK_SHIFT, RI_KEY_BREAK, 0x2A), true));
        Assert::IsFalse(mask.keys[VK_LSHIFT]);
        Assert::IsTrue(mask.keys[VK_RSHIFT]);
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(VK_SHIFT, 0, 0x36), true));

        Assert::AreEqual(0u, InputRules::ApplyKeyboard(
                                 mask, Key(VK_SHIFT, RI_KEY_BREAK, 0x36), true));
        Assert::IsFalse(mask.keys[VK_RSHIFT]);
    }

    TEST_METHOD(Keyboard_ShiftWithoutScanCodeKeepsTheGenericSlot)
    {
        InputMask mask{};

        // A remote or injected packet may carry no scan code; the press still
        // counts instead of being guessed into one of the sides.
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_SHIFT), true));
        Assert::IsTrue(mask.keys[VK_SHIFT]);
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(VK_SHIFT, RI_KEY_BREAK), true));
        Assert::IsFalse(mask.keys[VK_SHIFT]);
    }

    TEST_METHOD(Keyboard_ExtendedFlagSeparatesCtrlAndAlt)
    {
        InputMask mask{};

        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_CONTROL, 0, 0x1D), true));
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(
                                 mask, Key(VK_CONTROL, RI_KEY_E0, 0x1D), true));
        Assert::IsTrue(mask.keys[VK_LCONTROL]);
        Assert::IsTrue(mask.keys[VK_RCONTROL]);

        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_MENU, 0, 0x38), true));
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(VK_MENU, RI_KEY_E0, 0x38), true));
        Assert::IsTrue(mask.keys[VK_LMENU]);
        Assert::IsTrue(mask.keys[VK_RMENU]);

        // AltGr arrives as right Alt plus right Ctrl; both count once and their
        // repeats stay ignored.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(VK_MENU, RI_KEY_E0, 0x38), true));
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(
                                 mask, Key(VK_CONTROL, RI_KEY_E0, 0x1D), true));

        // Releasing right Alt leaves right Ctrl held.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(
                                 mask, Key(VK_MENU, RI_KEY_BREAK | RI_KEY_E0, 0x38), true));
        Assert::IsFalse(mask.keys[VK_RMENU]);
        Assert::IsTrue(mask.keys[VK_RCONTROL]);
    }

    TEST_METHOD(Keyboard_InvalidKeysAreIgnored)
    {
        const USHORT invalid[] = {VK_PACKET, VK_PROCESSKEY, 0xFF, 256};

        for (const USHORT vk : invalid)
        {
            InputMask mask{};
            Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(vk), true));
            Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(vk, RI_KEY_BREAK), true));
        }
    }

    TEST_METHOD(Keyboard_LockScreenUpdatesMaskWithoutCounting)
    {
        InputMask mask{};

        // A PIN typed on the lock screen must not drum the cat.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA), false));
        Assert::IsTrue(mask.keys[kKeyA]);

        // A key held across unlock counts only after a real release and press.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA, RI_KEY_BREAK), true));
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
    }

    TEST_METHOD(Mouse_EachButtonCountsAndReleases)
    {
        const USHORT downs[] = {
            RI_MOUSE_LEFT_BUTTON_DOWN,
            RI_MOUSE_RIGHT_BUTTON_DOWN,
            RI_MOUSE_MIDDLE_BUTTON_DOWN,
            RI_MOUSE_BUTTON_4_DOWN,
            RI_MOUSE_BUTTON_5_DOWN,
        };
        const USHORT ups[] = {
            RI_MOUSE_LEFT_BUTTON_UP,
            RI_MOUSE_RIGHT_BUTTON_UP,
            RI_MOUSE_MIDDLE_BUTTON_UP,
            RI_MOUSE_BUTTON_4_UP,
            RI_MOUSE_BUTTON_5_UP,
        };

        for (size_t i = 0; i < ARRAYSIZE(downs); ++i)
        {
            InputMask mask{};
            Assert::AreEqual(1u, InputRules::ApplyMouse(mask, Mouse(downs[i]), true));
            Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(downs[i]), true));
            Assert::IsTrue(mask.buttons[i]);

            Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(ups[i]), true));
            Assert::IsFalse(mask.buttons[i]);
            Assert::AreEqual(1u, InputRules::ApplyMouse(mask, Mouse(downs[i]), true));
        }
    }

    TEST_METHOD(Mouse_MultipleButtonsInOnePacket)
    {
        const USHORT allDown = RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN
                               | RI_MOUSE_MIDDLE_BUTTON_DOWN | RI_MOUSE_BUTTON_4_DOWN
                               | RI_MOUSE_BUTTON_5_DOWN;
        InputMask mask{};

        Assert::AreEqual(5u, InputRules::ApplyMouse(mask, Mouse(allDown), true));
        for (const bool pressed : mask.buttons)
            Assert::IsTrue(pressed);

        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(allDown), true));
    }

    TEST_METHOD(Mouse_DownAndUpInOnePacket)
    {
        InputMask mask{};

        Assert::AreEqual(1u, InputRules::ApplyMouse(
                                 mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_LEFT_BUTTON_UP),
                                 true));
        Assert::IsFalse(mask.buttons[InputRules::kButtonLeft]);
    }

    TEST_METHOD(Mouse_LockScreenUpdatesMaskWithoutCounting)
    {
        InputMask mask{};

        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN), false));
        Assert::IsTrue(mask.buttons[InputRules::kButtonLeft]);

        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN), true));
        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_UP), true));
        Assert::AreEqual(1u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN), true));
    }

    TEST_METHOD(Mouse_UnrelatedFlagsAreIgnored)
    {
        InputMask mask{};

        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_WHEEL), true));
        Assert::AreEqual(0u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_HWHEEL), true));
        for (const bool pressed : mask.buttons)
            Assert::IsFalse(pressed);
    }

    TEST_METHOD(ResetMask_ForgetsKeysStuckByASecureDesktop)
    {
        InputMask mask{};
        InputRules::ApplyKeyboard(mask, Key(kKeyA), true);
        InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN), true);

        // The releases never arrive once Ctrl+Alt+Del or a UAC prompt switches
        // the desktop, so the next real press would be taken for auto-repeat.
        Assert::AreEqual(0u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));

        InputRules::ResetMask(mask);

        Assert::IsFalse(mask.keys[kKeyA]);
        Assert::IsFalse(mask.buttons[InputRules::kButtonLeft]);
        Assert::AreEqual(1u, InputRules::ApplyKeyboard(mask, Key(kKeyA), true));
        Assert::AreEqual(1u, InputRules::ApplyMouse(mask, Mouse(RI_MOUSE_LEFT_BUTTON_DOWN), true));
    }
};

} // namespace BongoCatUnitTest
