#include "app/Shutdown.h"

#include "Resource.h"
#include "core/AppState.h"
#include "platform/Drag.h"
#include "platform/Fullscreen.h"
#include "platform/Input.h"
#include "render/Renderer.h"
#include "platform/Session.h"
#include "ui/Ui.h"
#include "app/View.h"
#include "app/Visibility.h"

void Shutdown::Exit(_Inout_ AppState& state)
{
    // WM_CLOSE, WM_ENDSESSION and the tray menu may all request teardown.
    if (state.exiting)
        return;
    state.exiting = true;

    // Exiting interrupts the gesture: the window is pinned and the position kept.
    Drag::Cancel(state);

    // Hiding through the normal path keeps `visible`, the animation and the
    // counter consistent with a user-requested hide.
    Visibility::Hide(state);

    // Timers must be gone before the window starts to disappear.
    View::SyncTimers(state);
    KillTimer(state.hwnd, IDT_SAVE);
    KillTimer(state.hwnd, IDT_TRAY_RETRY);
    KillTimer(state.hwnd, IDT_SESSION_RECHECK);
    KillTimer(state.hwnd, IDT_FULLSCREEN_RECHECK);

    // WM_DESTROY is the single teardown point: it stops input and the event
    // hooks, saves the counter and position, removes the tray icon and releases
    // the frames.
    DestroyWindow(state.hwnd);
}

void Shutdown::OnQueryEndSession(_Inout_ AppState& state) noexcept
{
    // The counter is saved when Windows asks to end the session; the window
    // itself stays open until WM_ENDSESSION confirms the shutdown.
    View::SaveCounter(state);
}

void Shutdown::OnEndSession(_Inout_ AppState& state, _In_ bool ending)
{
    // A cancelled shutdown leaves the application running.
    if (ending)
        Exit(state);
}

void Shutdown::Finalize(_Inout_ AppState& state) noexcept
{
    // Single teardown point: stop input and callbacks first, then persist state.
    KillTimer(state.hwnd, IDT_SAVE);
    KillTimer(state.hwnd, IDT_TRAY_RETRY);
    KillTimer(state.hwnd, IDT_SESSION_RECHECK);
    KillTimer(state.hwnd, IDT_FULLSCREEN_RECHECK);
    Input::Uninstall();
    Fullscreen::UninstallHooks();
    Session::Uninstall(state.hwnd);
    Ui::RemoveTrayIcon(state.hwnd);
    View::SaveCounter(state);
    View::SavePosition(state);
    Renderer::Release(state.frames);
    state.surface.Reset();
    PostQuitMessage(0);
}
