#include "app/View.h"

#include "core/Animation.h"
#include "core/AppState.h"
#include "core/Metrics.h"
#include "core/Timing.h"
#include "platform/Placement.h"
#include "render/Renderer.h"
#include "Resource.h"
#include "platform/Settings.h"
#include "core/Skins.h"
#include "ui/Ui.h"

namespace {

// Arms or disarms one timer and records its real state. A failed SetTimer must
// stay false, so the next SyncTimers retries instead of assuming the timer runs.
void ArmTimer(_In_ HWND hwnd, _In_ UINT_PTR id, _In_ UINT interval, _In_ bool required,
              _Inout_ bool& armed) noexcept
{
    if (required == armed)
        return;

    if (required)
    {
        armed = SetTimer(hwnd, id, interval, nullptr) != 0;
    }
    else
    {
        KillTimer(hwnd, id);
        armed = false;
    }
}

} // namespace

bool View::EnsureFrames(_Inout_ AppState& state)
{
    const int width = FrameWidth(state.dpi);
    const int height = FrameHeight(state.dpi);
    if (Renderer::Ensure(state.frames, state.skin, state.dpi, width, height))
        return true;

    // A failed skin switch keeps the frames already on screen.
    const bool current = state.frames.skin >= 0 && state.frames.dpi == state.dpi
                         && state.frames.width == width && state.frames.height == height;
    if (current || state.skin == 0)
        return false;

    // A damaged skin must not leave the cat invisible; fall back to the default.
    if (!Renderer::Ensure(state.frames, 0, state.dpi, width, height))
        return false;

    // The frames on screen are the default skin now, so the selection must say
    // so: the menu check and the next Ensure read state.skin. Nothing is written
    // here on purpose. The skins are compiled into the executable, so a failure
    // is usually transient (a new scaling), and this background fallback must not
    // replace the stored skin. Commands::ChangeSkin owns persisting a switch the
    // user asked for.
    state.skin = 0;
    return true;
}

bool View::PresentFrame(_In_ AppState& state)
{
    if (!state.visible)
        return false;

    // A failed relayout can leave the frames at another DPI or size. Presenting
    // them would resize the window back and undo the DPI change.
    if (state.frames.width != FrameWidth(state.dpi) || state.frames.height != FrameHeight(state.dpi))
        return false;

    const auto index = static_cast<size_t>(Animation::AnimFrame(state.anim));
    return Renderer::Present(state.hwnd, state.pos, state.frames.frames[index], state.surface);
}

void View::SaveCounter(_Inout_ AppState& state) noexcept
{
    if (state.clicks == state.clicksSaved)
        return;

    Settings::SaveCounter(state.clicks);
    state.clicksSaved = state.clicks;
}

void View::SavePosition(_Inout_ AppState& state) noexcept
{
    if (state.posSavedKnown && state.posSaved.x == state.desiredPos.x
        && state.posSaved.y == state.desiredPos.y)
    {
        return;
    }

    Settings::SavePosition(state.desiredPos);
    state.posSaved = state.desiredPos;
    state.posSavedKnown = true;
}

void View::SyncTimers(_Inout_ AppState& state) noexcept
{
    const TimerSet required = Animation::AnimRequiredTimers(state.visible, state.anim);

    // IDT_TICK is periodic: restarting it on every input would shift the blink
    // grid, so it is only started once and stopped when the cat hides.
    ArmTimer(state.hwnd, IDT_TICK, kTickIntervalMs, required.tick, state.timers.tick);
    ArmTimer(state.hwnd, IDT_PAW, kFrameDurationMs, required.paw, state.timers.paw);
    ArmTimer(state.hwnd, IDT_BLINK_FRAME, kFrameDurationMs, required.blinkFrame, state.timers.blinkFrame);
}

void View::ApplyTransition(_Inout_ AppState& state, _In_ Transition transition)
{
    const AnimState previous = state.anim;
    transition(state);
    SyncTimers(state);
    if (state.anim != previous)
        PresentFrame(state);
}

void View::StartPaw(_Inout_ AppState& state)
{
    const AnimState previous = state.anim;
    Animation::AnimStartPaw(state);

    // Restart the frame timer so a new paw survives a full frame duration. If it
    // cannot be armed, returning to Idle is better than freezing the paw.
    if (SetTimer(state.hwnd, IDT_PAW, kFrameDurationMs, nullptr) != 0)
    {
        state.timers.paw = true;
    }
    else
    {
        KillTimer(state.hwnd, IDT_PAW);
        state.timers.paw = false;
        Animation::AnimOnPawElapsed(state);
    }

    SyncTimers(state);
    if (state.anim != previous)
        PresentFrame(state);
}

void View::Relayout(_Inout_ AppState& state)
{
    EnsureFrames(state);
    // Resize for the current DPI; Pin moves the window to state.pos, even when
    // no clamping is needed, so the window cannot stay at an old clamped spot.
    SetWindowPos(state.hwnd, nullptr, 0, 0, FrameWidth(state.dpi), FrameHeight(state.dpi),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    Placement::Pin(state);
    PresentFrame(state);
}

void View::HandleInput(_Inout_ AppState& state)
{
    // At most one balloon per message, even when several thresholds were crossed.
    // A hidden cat defers the toast so it does not interrupt a fullscreen app.
    if (CrossedThreshold(state.clicksSeen, state.clicks))
    {
        if (!state.visible)
            state.unlockBalloonPending = true;
        else if (!Ui::ShowBalloon(state.hwnd, IDS_NEW_SKIN))
            state.unlockBalloonPending = true;
    }
    state.clicksSeen = state.clicks;

    // A queued message may arrive after the cat was hidden; it must not animate
    // an invisible cat.
    if (state.visible)
        StartPaw(state);
}
