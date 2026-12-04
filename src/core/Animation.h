#pragma once

#include <sal.h>

#include "core/Types.h"

struct AppState;

// Animation FSM: transitions change only `anim` and `nextPaw`.
// The App keeps the window timers equal to AnimRequiredTimers after every
// transition.
namespace Animation {

// Frame shown for an animation state:
// Idle -> Rest, PawLeft -> Left, PawRight -> Right, Blink -> Blink.
Frame AnimFrame(_In_ AnimState anim) noexcept;

// Timers that must be armed for the given visibility and animation state.
TimerSet AnimRequiredTimers(_In_ bool visible, _In_ AnimState anim) noexcept;

// Visibility transitions reset the animation to Idle.
void AnimShow(_Inout_ AppState& state) noexcept;
void AnimHide(_Inout_ AppState& state) noexcept;

// Input: plays the paw in `nextPaw` and flips `nextPaw`. A new paw interrupts
// the current frame, including Blink; there is no queue.
void AnimStartPaw(_Inout_ AppState& state) noexcept;

// IDT_PAW elapsed: a paw frame returns to Idle.
void AnimOnPawElapsed(_Inout_ AppState& state) noexcept;

// IDT_TICK: blinks only from Idle, so input never shifts the blink grid.
void AnimStartBlink(_Inout_ AppState& state) noexcept;

// IDT_BLINK_FRAME elapsed: a blink frame returns to Idle.
void AnimOnBlinkElapsed(_Inout_ AppState& state) noexcept;

} // namespace Animation
