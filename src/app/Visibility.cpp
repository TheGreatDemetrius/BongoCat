#include "app/Visibility.h"

#include "Resource.h"
#include "core/Animation.h"
#include "core/AppState.h"
#include "platform/Drag.h"
#include "platform/Input.h"
#include "platform/Placement.h"
#include "platform/Session.h"
#include "ui/Ui.h"
#include "app/View.h"

void Visibility::Show(_Inout_ AppState& state)
{
    if (state.visible)
        return;

    state.visible = true;
    Animation::AnimShow(state);
    // Pin needs the real window size, so it runs after the frames are decoded.
    View::EnsureFrames(state);
    // A transient resolution change may have clamped the displayed position;
    // showing restores the user's wish.
    state.pos = state.desiredPos;
    Placement::Pin(state);
    View::PresentFrame(state);
    ShowWindow(state.hwnd, SW_SHOWNOACTIVATE);

    // Raw Input registration belongs to the whole process; this call retries a
    // failed registration. The pressed-key mask is kept, so a key held across a
    // hide/show does not count again on auto-repeat.
    Input::Install(state);
    View::SyncTimers(state);

    // Balloons deferred while the cat was hidden are announced now, not during a
    // fullscreen app. The first-run one also waits for the tray icon.
    Ui::ShowPendingBalloon(state, state.firstRunBalloonPending, IDS_FIRST_RUN);
    Ui::ShowPendingBalloon(state, state.unlockBalloonPending, IDS_NEW_SKIN);
}

void Visibility::Hide(_Inout_ AppState& state)
{
    if (!state.visible)
        return;

    // Hiding interrupts the gesture like any other capture loss.
    Drag::Cancel(state);
    state.visible = false;
    Animation::AnimHide(state);
    View::SyncTimers(state);
    ShowWindow(state.hwnd, SW_HIDE);

    // Hiding is a save point for the counter only; the position is the user's
    // wish and is persisted after a drag or on exit.
    View::SaveCounter(state);
}

bool Visibility::Desired(_In_ const AppState& state) noexcept
{
    return state.userVisible && !state.locked && !state.lockScreen
           && !state.displayOff && !state.fullscreen
           && !state.visibilityDeferred;
}

void Visibility::Refresh(_Inout_ AppState& state)
{
    // Every path that may show the cat passes through here, so the lock screen
    // and secure desktops are checked live instead of relying on the last WTS
    // notification (which arrives only when the credential prompt appears).
    state.lockScreen = Session::Covered();
    Reevaluate(state);
}

void Visibility::Reevaluate(_Inout_ AppState& state)
{
    const bool desired = Desired(state);
    if (desired == state.visible)
        return;

    if (desired)
        Show(state);
    else
        Hide(state);
}

void Visibility::Toggle(_Inout_ AppState& state)
{
    state.userVisible = !state.userVisible;
    Refresh(state);
}
