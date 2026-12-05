#include "platform/Fullscreen.h"

#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>

#include <cwchar>

#include "core/AppState.h"
#include "core/DesktopRules.h"
#include "core/Messages.h"
#include "core/Timing.h"
#include "core/WindowRules.h"
#include "platform/Placement.h"
#include "platform/Session.h"
#include "app/Visibility.h"

namespace {

// Fullscreen detection must work while the cat is hidden, so these hooks live
// for the whole process. Callbacks arrive on the UI thread.
AppState* g_eventState = nullptr;
HWINEVENTHOOK g_foregroundHook = nullptr;
HWINEVENTHOOK g_locationHook = nullptr;
// Thread whose windows the location hook follows; zero means no foreground.
DWORD g_locationThread = 0;

constexpr int kClassNameCapacity = 64;

// QUNS is session-wide: it is true while a fullscreen app or presentation mode
// is on. On some systems it does not report apps on secondary monitors, which
// is why Active also scans the cat's monitor in Z-order.
bool SessionFullscreen(_In_ const Session::DesktopState& desktop) noexcept
{
    return desktop.qunsValid && DesktopRules::IsFullscreenState(desktop.quns);
}

// Shell windows cover the desktop but are not fullscreen apps.
bool IsShellWindow(_In_ HWND hwnd) noexcept
{
    if (hwnd == nullptr || hwnd == GetShellWindow() || hwnd == GetDesktopWindow())
        return true;

    wchar_t name[kClassNameCapacity]{};
    if (GetClassNameW(hwnd, name, static_cast<int>(ARRAYSIZE(name))) == 0)
        return false;

    const auto isClass = [&name](const wchar_t* cls) noexcept
    {
        return wcscmp(name, cls) == 0;
    };
    return isClass(L"Progman") || isClass(L"WorkerW") || isClass(L"Shell_TrayWnd")
           || isClass(L"Shell_SecondaryTrayWnd");
}

// A cloaked window is not drawn although it may still be the foreground window.
bool IsCloaked(_In_ HWND hwnd) noexcept
{
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)))
           && cloaked != 0;
}

// The visible frame: DWM excludes the invisible resize border that makes a
// maximized window look like it covers the whole monitor.
RECT VisibleFrame(_In_ HWND hwnd) noexcept
{
    RECT frame{};
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame))))
        return frame;
    if (!GetWindowRect(hwnd, &frame))
        frame = RECT{0, 0, 0, 0};
    return frame;
}

struct CoveringSearch
{
    RECT monitorRect;
    bool found;
};

// EnumWindows walks top-level windows in Z-order. Overlays, shell windows and
// windows that are not on the monitor are skipped; the first opaque window
// that overlaps the monitor decides. Overlays are recognised by click-through,
// non-activatable or tool-window markers, so a layered fullscreen app still
// decides. This keeps an invisible overlay from hiding the cat forever and
// prevents a fullscreen app behind a normal window from being mistaken for the
// visible foreground. Overlap is tested on the visible frame: a maximized
// window's invisible resize border sticks out of its own monitor, so a window
// parked on a neighbouring display would otherwise stop the scan and let the cat
// show over a fullscreen app on this one.
// The decision itself is pure and lives in WindowRules::ClassifyWindow.
BOOL CALLBACK FindCoveringWindow(_In_ HWND hwnd, _In_ LPARAM lParam) noexcept
{
    auto& search = *reinterpret_cast<CoveringSearch*>(lParam);

    // The cat itself never decides, and neither do its own popups: the tray menu
    // is a small topmost window at the cursor that would otherwise stop the scan
    // while it is open. Nothing this process owns can be the fullscreen app.
    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    if (processId == GetCurrentProcessId())
        return TRUE;

    WindowRules::WindowProbe window;
    window.shell = IsShellWindow(hwnd);
    if (window.shell)
        return TRUE;

    window.visible = IsWindowVisible(hwnd) != FALSE;
    window.iconic = IsIconic(hwnd) != FALSE;
    if (!window.visible || window.iconic)
        return TRUE;

    window.exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
    if (WindowRules::IsOverlay(window.exStyle))
        return TRUE;

    // The rough rect is a cheap reject; it contains the visible frame, so it
    // never drops a window the precise test below would keep. Only the few
    // windows near the monitor pay for the DWM queries.
    if (!GetWindowRect(hwnd, &window.windowRect)
        || !WindowRules::IntersectsRect(window.windowRect, search.monitorRect))
    {
        return TRUE;
    }

    window.style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    window.cloaked = IsCloaked(hwnd);
    window.visibleFrame = VisibleFrame(hwnd);

    // The early returns above only save the DWM queries; ClassifyWindow decides
    // from the filled probe, so the rules stay in one testable place.
    const WindowRules::WindowVerdict verdict =
        WindowRules::ClassifyWindow(window, search.monitorRect);
    if (verdict == WindowRules::WindowVerdict::Skip)
        return TRUE;

    search.found = verdict == WindowRules::WindowVerdict::Fullscreen;
    return FALSE;
}

// A borderless fullscreen window keeps covering its monitor after the focus
// moves to another display. Check the windows on the cat's monitor so the cat
// does not reappear on top of such an app. The Z-order scan also sees through
// overlay helpers that sit above a fullscreen app.
bool AnyWindowCoversMonitor(_In_ HMONITOR monitor) noexcept
{
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info))
        return false;

    CoveringSearch search{info.rcMonitor, false};
    EnumWindows(FindCoveringWindow, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

// Foreground changes cover app launches and alt-tabs; location changes cover
// F11 and borderless fullscreen. All other events are ignored.
void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject,
                           LONG idChild, DWORD, DWORD) noexcept
{
    if (g_eventState == nullptr)
        return;

    if (event == EVENT_OBJECT_LOCATIONCHANGE)
    {
        if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF)
            return;
        if (hwnd != GetForegroundWindow())
            return;
    }

    Fullscreen::RequestCheck(*g_eventState);
}

void UnhookLocation() noexcept
{
    if (g_locationHook != nullptr)
    {
        UnhookWinEvent(g_locationHook);
        g_locationHook = nullptr;
    }
    g_locationThread = 0;
}

// Location events are only needed for the current foreground thread. A global
// EVENT_OBJECT_LOCATIONCHANGE hook would deliver every window move in the
// session to this process.
void RehookLocation() noexcept
{
    const HWND foreground = GetForegroundWindow();
    const DWORD thread = foreground != nullptr ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    if (g_locationHook != nullptr && thread == g_locationThread)
        return;

    UnhookLocation();
    g_locationThread = thread;
    if (thread != 0)
    {
        g_locationHook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE,
                                         nullptr, WinEventProc, 0, thread,
                                         WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
}

} // namespace

bool Fullscreen::Active(_In_ const AppState& state,
                        _In_ const Session::DesktopState& desktop) noexcept
{
    // A secure desktop or the lock screen covers the monitor but is not a
    // fullscreen app. Treating LockApp as one would keep `fullscreen` set after
    // the user unlocks.
    if (desktop.covered)
        return false;

    const HWND foreground = GetForegroundWindow();

    const SIZE size = Placement::WindowSize(state);
    const POINT center{state.pos.x + size.cx / 2, state.pos.y + size.cy / 2};
    const HMONITOR catMonitor = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);

    // Walk the cat's monitor in Z-order. Overlays are skipped and the first
    // opaque window decides, so a hidden NVIDIA/Steam overlay cannot suppress
    // the cat forever, and a fullscreen app on the cat's monitor is found even
    // when the focus is on another display.
    if (AnyWindowCoversMonitor(catMonitor))
        return true;

    // The tray menu makes the cat itself the foreground window, and it stays
    // that way until the user clicks somewhere else. QUNS would then describe
    // the cat instead of the app under it, so only the scan above can answer.
    if (foreground == state.hwnd)
        return false;

    if (foreground == nullptr)
        return SessionFullscreen(desktop);

    // QUNS is session-wide: a fullscreen app on another monitor must not hide
    // the cat. Only the foreground on the cat's monitor can make it relevant.
    if (MonitorFromWindow(foreground, MONITOR_DEFAULTTONEAREST) == catMonitor)
        return SessionFullscreen(desktop);

    return false;
}

void Fullscreen::Update(_Inout_ AppState& state)
{
    // Any check counts for the coalescing interval below.
    state.fullscreenCheckedAt = GetTickCount64();

    // Follow the foreground thread even while the cat is suppressed, so the
    // location hook is already correct when the cat comes back.
    RehookLocation();

    // While the lock screen owns the desktop, its window must not be taken for
    // a fullscreen app and overwrite the state of the app that was fullscreen
    // before the lock. The check is read once here and reused by Active and by
    // the visibility decision.
    const bool wasCovered = state.lockScreen;
    const Session::DesktopState desktop = Session::QueryDesktop();
    state.lockScreen = desktop.covered;
    if (state.locked || state.lockScreen)
    {
        // Hiding here catches a lock screen that appeared after the deferred
        // check had already shown the cat.
        Visibility::Reevaluate(state);
        return;
    }

    // The desktop became interactive again without a WTS event this check can
    // rely on, so visibility is re-evaluated even when the fullscreen state is
    // unchanged. The fullscreen state is recomputed first so the cat does not
    // flash over an app the user unlocked into.
    const bool fullscreen = Active(state, desktop);
    const bool changed = fullscreen != state.fullscreen;
    state.fullscreen = fullscreen;
    if (changed || wasCovered)
        Visibility::Reevaluate(state);
}

void Fullscreen::RequestCheck(_Inout_ AppState& state) noexcept
{
    if (state.hwnd == nullptr)
        return;

    // SetTimer replaces a timer with the same id, so a burst arms it once and the
    // last event of the burst still gets checked. A zero delay cannot be armed,
    // so it becomes the shortest possible timer.
    const unsigned int delay =
        CoalesceDelay(GetTickCount64() - state.fullscreenCheckedAt, kFullscreenCheckMinMs);
    SetTimer(state.hwnd, IDT_FULLSCREEN_RECHECK, delay == 0 ? 1u : delay, nullptr);
}

void Fullscreen::InstallHooks(_Inout_ AppState& state) noexcept
{
    g_eventState = &state;
    if (g_foregroundHook == nullptr)
    {
        g_foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                           nullptr, WinEventProc, 0, 0,
                                           WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
    RehookLocation();
}

void Fullscreen::UninstallHooks() noexcept
{
    // Stop callbacks before the window and the state go away.
    g_eventState = nullptr;
    if (g_foregroundHook != nullptr)
    {
        UnhookWinEvent(g_foregroundHook);
        g_foregroundHook = nullptr;
    }
    UnhookLocation();
}
