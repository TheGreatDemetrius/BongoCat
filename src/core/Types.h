#pragma once

// Frame order must match the resource order in res\BongoCat.rc and core\Skins.h.
enum class Frame
{
    Rest = 0,
    Left = 1,
    Right = 2,
    Blink = 3,
};

enum class AnimState
{
    Idle,
    PawLeft,
    PawRight,
    Blink,
};

// Pressed keys and mouse buttons; already-set bits are auto-repeat.
struct InputMask
{
    bool keys[256]{};
    bool buttons[5]{};
};

// Window timers currently armed; Animation::AnimRequiredTimers is the target
// set. IDT_SAVE, IDT_TRAY_RETRY, IDT_SESSION_RECHECK and IDT_FULLSCREEN_RECHECK
// are managed directly, not by SyncTimers.
struct TimerSet
{
    bool tick = false;
    bool paw = false;
    bool blinkFrame = false;
};
