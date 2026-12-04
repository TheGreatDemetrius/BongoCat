#include "core/Animation.h"

#include "core/AppState.h"

namespace {

bool IsPaw(_In_ AnimState anim) noexcept
{
    return anim == AnimState::PawLeft || anim == AnimState::PawRight;
}

AnimState OtherPaw(_In_ AnimState anim) noexcept
{
    return anim == AnimState::PawLeft ? AnimState::PawRight : AnimState::PawLeft;
}

} // namespace

Frame Animation::AnimFrame(_In_ AnimState anim) noexcept
{
    switch (anim)
    {
    case AnimState::PawLeft:
        return Frame::Left;
    case AnimState::PawRight:
        return Frame::Right;
    case AnimState::Blink:
        return Frame::Blink;
    case AnimState::Idle:
    default:
        return Frame::Rest;
    }
}

TimerSet Animation::AnimRequiredTimers(_In_ bool visible, _In_ AnimState anim) noexcept
{
    TimerSet timers{};
    if (!visible)
        return timers;

    timers.tick = true;
    timers.paw = IsPaw(anim);
    timers.blinkFrame = anim == AnimState::Blink;
    return timers;
}

void Animation::AnimShow(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Idle;
}

void Animation::AnimHide(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Idle;
}

void Animation::AnimStartPaw(_Inout_ AppState& state) noexcept
{
    // `nextPaw` is always PawLeft or PawRight; the other paw plays next time.
    state.anim = state.nextPaw;
    state.nextPaw = OtherPaw(state.nextPaw);
}

void Animation::AnimOnPawElapsed(_Inout_ AppState& state) noexcept
{
    if (IsPaw(state.anim))
        state.anim = AnimState::Idle;
}

void Animation::AnimStartBlink(_Inout_ AppState& state) noexcept
{
    if (state.anim == AnimState::Idle)
        state.anim = AnimState::Blink;
}

void Animation::AnimOnBlinkElapsed(_Inout_ AppState& state) noexcept
{
    if (state.anim == AnimState::Blink)
        state.anim = AnimState::Idle;
}
