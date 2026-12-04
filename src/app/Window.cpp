#include "app/Window.h"

#include <windows.h>

#include "Resource.h"
#include "core/Animation.h"
#include "core/AppState.h"
#include "core/Messages.h"
#include "core/Metrics.h"
#include "core/Timing.h"
#include "app/Commands.h"
#include "platform/Display.h"
#include "platform/Drag.h"
#include "platform/Fullscreen.h"
#include "platform/Input.h"
#include "platform/Session.h"
#include "app/Shutdown.h"
#include "ui/Ui.h"
#include "app/View.h"
#include "app/Visibility.h"

namespace {

LRESULT CALLBACK WndProc(_In_ HWND hwnd, _In_ UINT message, _In_ WPARAM wParam, _In_ LPARAM lParam)
{
    AppState* state = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        state = static_cast<AppState*>(create->lpCreateParams);
        state->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }

    switch (message)
    {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_APP_SHOW:
        // A second instance asks for the cat; suppression still wins.
        if (state != nullptr)
        {
            state->userVisible = true;
            Visibility::Refresh(*state);
        }
        return 0;

    case WM_APP_TRAY:
        if (state != nullptr)
        {
            switch (LOWORD(lParam))
            {
            case WM_LBUTTONUP:
                Visibility::Toggle(*state);
                break;
            case WM_RBUTTONUP:
                Commands::OpenTrayMenu(*state);
                break;
            default:
                break;
            }
        }
        return 0;

    case WM_APP_INPUT:
        if (state != nullptr)
        {
            state->inputPending = false;
            View::HandleInput(*state);
        }
        return 0;

    case WM_INPUT:
        if (state != nullptr)
            Input::HandleRawInput(*state, lParam);
        // DefWindowProc performs the Raw Input cleanup.
        break;

    case WM_TIMER:
        if (state == nullptr)
            return 0;

        // Saving and tray retries do not depend on the cat being visible.
        if (wParam == IDT_SAVE)
        {
            View::SaveCounter(*state);
            return 0;
        }
        if (wParam == IDT_TRAY_RETRY)
        {
            Ui::EnsureTrayIcon(*state);
            return 0;
        }
        if (wParam == IDT_SESSION_RECHECK)
        {
            // One-shot: the lock screen has appeared (or not) by now.
            KillTimer(hwnd, IDT_SESSION_RECHECK);
            Session::Recheck(*state);
            return 0;
        }
        if (wParam == IDT_FULLSCREEN_RECHECK)
        {
            // One-shot trailing check for the last event of a burst.
            KillTimer(hwnd, IDT_FULLSCREEN_RECHECK);
            Fullscreen::Update(*state);
            return 0;
        }

        // KillTimer does not drop WM_TIMER messages that are already queued, so
        // stale animation timers must not animate a hidden cat.
        if (state->visible)
        {
            switch (wParam)
            {
            case IDT_TICK:
                View::ApplyTransition(*state, Animation::AnimStartBlink);
                break;
            case IDT_PAW:
                View::ApplyTransition(*state, Animation::AnimOnPawElapsed);
                break;
            case IDT_BLINK_FRAME:
                View::ApplyTransition(*state, Animation::AnimOnBlinkElapsed);
                break;
            default:
                break;
            }
        }
        return 0;

    case WM_LBUTTONDOWN:
        if (state != nullptr && state->visible)
            Drag::Begin(*state);
        return 0;

    case WM_MOUSEMOVE:
        if (state != nullptr)
            Drag::OnMouseMove(*state);
        return 0;

    case WM_LBUTTONUP:
        if (state != nullptr)
            Drag::OnLButtonUp(*state);
        return 0;

    // Losing the capture (Win+L, another window, hiding) interrupts the gesture.
    case WM_CAPTURECHANGED:
        if (state != nullptr)
            Drag::Cancel(*state);
        return 0;

    case WM_WTSSESSION_CHANGE:
        if (state != nullptr)
            Session::OnChange(*state, wParam);
        return 0;

    case WM_POWERBROADCAST:
        if (state == nullptr || !Session::OnPowerBroadcast(*state, wParam, lParam))
            break; // to DefWindowProcW
        return TRUE;

    case WM_DPICHANGED:
        if (state != nullptr)
            Display::OnDpiChanged(*state, wParam, lParam);
        return 0;

    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if (state != nullptr)
            Display::OnDisplayChanged(*state, message, wParam);
        return 0;

    case WM_QUERYENDSESSION:
        if (state != nullptr)
            Shutdown::OnQueryEndSession(*state);
        return TRUE;

    case WM_ENDSESSION:
        if (state != nullptr)
            Shutdown::OnEndSession(*state, wParam != 0);
        return 0;

    case WM_CLOSE:
        if (state != nullptr)
            Shutdown::Exit(*state);
        else
            DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (state != nullptr)
            Shutdown::Finalize(*state);
        else
            PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    // The taskbar broadcasts this message after explorer.exe restarts. The old
    // icon is gone, so it is added again; if the shell is still not ready, the
    // retry timer keeps trying.
    if (state != nullptr && state->taskbarCreated != 0 && message == state->taskbarCreated)
    {
        if (!Ui::EnsureTrayIcon(*state))
            SetTimer(hwnd, IDT_TRAY_RETRY, kTrayRetryIntervalMs, nullptr);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace

bool Window::Create(_In_ HINSTANCE instance, _Inout_ AppState& state)
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = WndProc;
    windowClass.lpszClassName = kClass;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&windowClass))
        return false;

    // Registered before the window exists so the message is ready for the very
    // first Shell_TrayWnd broadcast.
    state.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    state.dpi = GetDpiForSystem();
    const HWND hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        kClass,
        kTitle,
        WS_POPUP,
        state.pos.x,
        state.pos.y,
        FrameWidth(state.dpi),
        FrameHeight(state.dpi),
        nullptr,
        nullptr,
        instance,
        &state);
    if (hwnd == nullptr)
        return false;

    state.hwnd = hwnd;

    // The window may land on a monitor whose DPI differs from the system DPI.
    const int dpi = GetDpiForWindow(hwnd);
    if (dpi > 0 && dpi != state.dpi)
    {
        state.dpi = dpi;
        SetWindowPos(hwnd, nullptr, 0, 0, FrameWidth(dpi), FrameHeight(dpi),
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    Session::Install(hwnd);

    // Fullscreen detection must run while the cat is hidden, so these hooks
    // live for the whole process. A failure only disables the auto-hide.
    Fullscreen::InstallHooks(state);

    return true;
}
