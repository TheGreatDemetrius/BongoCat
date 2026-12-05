#include "platform/Session.h"

#include <shellapi.h>
#include <shlwapi.h>
#include <wtsapi32.h>

#include <cstring>

#include "Resource.h"
#include "core/AppState.h"
#include "core/DesktopRules.h"
#include "core/InputRules.h"
#include "core/Timing.h"
#include "platform/Drag.h"
#include "platform/Fullscreen.h"
#include "platform/Input.h"
#include "platform/Placement.h"
#include "app/View.h"
#include "app/Visibility.h"

namespace {

// The notifications live for the whole process. Install retries the ones that
// failed, so a transient failure cannot disable the lock-screen suppression.
HPOWERNOTIFY g_displayNotify = nullptr;
HPOWERNOTIFY g_presenceNotify = nullptr;
bool g_sessionNotify = false;

void RegisterNotifications(_In_ HWND hwnd) noexcept
{
    if (hwnd == nullptr)
        return;

    if (!g_sessionNotify)
        g_sessionNotify = WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION) != FALSE;

    if (g_displayNotify == nullptr)
    {
        g_displayNotify = RegisterPowerSettingNotification(
            hwnd, &GUID_SESSION_DISPLAY_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
    }
    if (g_presenceNotify == nullptr)
    {
        g_presenceNotify = RegisterPowerSettingNotification(
            hwnd, &GUID_SESSION_USER_PRESENCE, DEVICE_NOTIFY_WINDOW_HANDLE);
    }
}

// A secure desktop (logon, UAC prompt, Ctrl+Alt+Del) denies access to the input
// desktop for as long as it is shown. The name check catches a desktop that can
// still be opened, e.g. because of UIAccess.
bool SecureDesktopActive() noexcept
{
    const HDESK desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (desktop == nullptr)
        return GetLastError() == ERROR_ACCESS_DENIED;

    wchar_t name[64]{};
    DWORD needed = 0;
    const bool named =
        GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name), &needed) != FALSE;
    CloseDesktop(desktop);
    return named && _wcsicmp(name, L"Default") != 0;
}

// True when `hwnd` belongs to a process whose executable file is `executable`.
bool WindowBelongsTo(_In_ HWND hwnd, _In_ const wchar_t* executable) noexcept
{
    if (hwnd == nullptr)
        return false;

    DWORD pid = 0;
    if (GetWindowThreadProcessId(hwnd, &pid) == 0 || pid == 0)
        return false;

    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == nullptr)
        return false;

    wchar_t path[MAX_PATH]{};
    DWORD length = static_cast<DWORD>(ARRAYSIZE(path));
    const bool resolved = QueryFullProcessImageNameW(process, 0, path, &length) != FALSE;
    CloseHandle(process);
    return resolved && _wcsicmp(PathFindFileNameW(path), executable) == 0;
}

// The lock notification can be missed across sleep or a fast user switch, so
// the real session state is read whenever the cat may become visible again.
// `fallback` is used when the query itself fails.
bool QueryLocked(_In_ bool fallback) noexcept
{
    LPWSTR buffer = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION,
                                     WTSSessionInfoEx, &buffer, &bytes))
    {
        return fallback;
    }

    bool locked = fallback;
    if (buffer != nullptr && bytes >= sizeof(WTSINFOEXW))
    {
        const auto* info = reinterpret_cast<const WTSINFOEXW*>(buffer);
        if (info->Level == 1)
            locked = info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
    }
    WTSFreeMemory(buffer);
    return locked;
}

// The lock screen, logoff and a disconnected session all make the desktop
// non-interactive, so they share one suppression state.
void ApplySessionState(_Inout_ AppState& state, _In_ bool locked, _In_ bool checkFullscreen)
{
    Drag::Cancel(state);
    state.locked = locked;

    // One live check per transition: the fullscreen detector must not treat a
    // secure desktop as a fullscreen app, and the visibility decision has to see
    // the same answer, so the value is read here and reused.
    const Session::DesktopState desktop = Session::QueryDesktop();
    state.lockScreen = desktop.covered;
    if (checkFullscreen)
        state.fullscreen = Fullscreen::Active(state, desktop);

    // Raw Input registration can be lost across a session transition. Retry it
    // before the cat can be shown again.
    if (!locked)
        Input::Install(state);

    Visibility::Reevaluate(state);
}

void ApplyDisplayState(_Inout_ AppState& state, _In_ bool on)
{
    if (!on)
    {
        if (state.displayOff)
            return;

        state.displayOff = true;
        // Hiding before the display goes dark covers the lid-close path even
        // when the session lock notification arrives late or not at all.
        Drag::Cancel(state);
        Visibility::Refresh(state);
        return;
    }

    // No early return when the display-off notification was missed: the lock
    // state still has to be re-read.
    const bool wasOff = state.displayOff;
    state.displayOff = false;
    // A key or button released while the display was dark never reports it, so
    // the mask would swallow the next real press. Start from nothing, exactly as
    // the unlock path does.
    InputRules::ResetMask(state.inputMask);
    RegisterNotifications(state.hwnd);
    state.locked = QueryLocked(state.locked);

    if (wasOff)
    {
        // The lock screen image is painted before WTS reports the session as
        // locked, so showing now could put the cat over it. The deferred check
        // decides once the desktop has settled; Refresh hides the cat at once.
        Session::ScheduleRecheck(state);
    }
    Visibility::Refresh(state);
}

} // namespace

void Session::Install(_In_ HWND hwnd) noexcept
{
    RegisterNotifications(hwnd);
}

void Session::Uninstall(_In_ HWND hwnd) noexcept
{
    if (g_displayNotify != nullptr)
    {
        UnregisterPowerSettingNotification(g_displayNotify);
        g_displayNotify = nullptr;
    }
    if (g_presenceNotify != nullptr)
    {
        UnregisterPowerSettingNotification(g_presenceNotify);
        g_presenceNotify = nullptr;
    }
    if (g_sessionNotify)
    {
        WTSUnRegisterSessionNotification(hwnd);
        g_sessionNotify = false;
    }
}

void Session::OnChange(_Inout_ AppState& state, _In_ WPARAM event)
{
    // A topmost window would otherwise stay on top of the lock screen, so every
    // event that makes the desktop non-interactive hides the cat, and the
    // matching reverse event re-evaluates fullscreen before showing.
    switch (event)
    {
    case WTS_SESSION_LOCK:
    case WTS_SESSION_LOGOFF:
    case WTS_CONSOLE_DISCONNECT:
    case WTS_REMOTE_DISCONNECT:
        ApplySessionState(state, true, false);
        break;
    case WTS_SESSION_UNLOCK:
    case WTS_SESSION_LOGON:
    case WTS_CONSOLE_CONNECT:
    case WTS_REMOTE_CONNECT:
        // A key or button pressed before the secure desktop appeared never
        // reports its release, so the mask would keep it down and swallow the
        // next real press. A fresh interactive desktop starts from nothing.
        InputRules::ResetMask(state.inputMask);
        ApplySessionState(state, false, true);
        // The secure desktop can still be tearing down when the event arrives.
        // Check again shortly: no later WTS event would show the cat.
        if (!state.visible && !state.locked && state.lockScreen)
            ScheduleRecheck(state);
        break;
    default:
        break;
    }
}

bool Session::OnPowerBroadcast(_Inout_ AppState& state, _In_ WPARAM event, _In_ LPARAM lParam)
{
    if (event == PBT_POWERSETTINGCHANGE)
    {
        const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
        if (setting == nullptr || setting->DataLength < sizeof(DWORD))
            return false;

        DWORD value = 0;
        std::memcpy(&value, setting->Data, sizeof(value));

        if (IsEqualGUID(setting->PowerSetting, GUID_SESSION_DISPLAY_STATUS))
        {
            ApplyDisplayState(state, value != PowerMonitorOff);
            return true;
        }
        if (IsEqualGUID(setting->PowerSetting, GUID_SESSION_USER_PRESENCE))
        {
            // Fallback for a missed unlock notification: the first input after
            // unlock proves that the desktop is interactive again.
            if (value == PowerUserPresent && state.locked)
                ApplySessionState(state, QueryLocked(state.locked), true);
            return true;
        }
        return false;
    }

    if (event == PBT_APMSUSPEND)
    {
        // Suspend may be the last chance to persist anything before power loss.
        Drag::Cancel(state);
        View::SaveCounter(state);
        View::SavePosition(state);
        return true;
    }
    if (event == PBT_APMRESUMEAUTOMATIC || event == PBT_APMRESUMESUSPEND)
    {
        // Resume can lose the Raw Input registration, and a lock that happened
        // during sleep may not have produced a notification. Re-read the state,
        // but let the deferred check decide about visibility: the lock screen
        // is painted before the session is reported as locked.
        RegisterNotifications(state.hwnd);
        state.locked = QueryLocked(state.locked);
        Session::ScheduleRecheck(state);
        Visibility::Refresh(state);
        Fullscreen::RequestCheck(state);
        return true;
    }
    return false;
}

Session::DesktopState Session::QueryDesktop() noexcept
{
    Session::DesktopState desktop;

    // Ordered from the cheapest and most reliable check to the fallbacks. The
    // WTS lock state is deliberately not part of this: it flips only when the
    // credential prompt appears, which is later than the lock screen image.
    // A secure desktop or the lock-screen process makes the QUNS read
    // unnecessary, and the name check also catches a desktop QUNS reports as
    // interactive because of UIAccess.
    if (SecureDesktopActive() || WindowBelongsTo(GetForegroundWindow(), L"LockApp.exe"))
    {
        desktop.covered = true;
        return desktop;
    }

    QUERY_USER_NOTIFICATION_STATE quns{};
    if (SUCCEEDED(SHQueryUserNotificationState(&quns)))
    {
        desktop.quns = quns;
        desktop.qunsValid = true;
        desktop.covered = DesktopRules::IsNotPresentState(quns);
    }
    return desktop;
}

bool Session::Covered() noexcept
{
    return QueryDesktop().covered;
}

void Session::Recheck(_Inout_ AppState& state)
{
    // The deferred window is over; visibility may be decided again.
    state.visibilityDeferred = false;
    ApplySessionState(state, QueryLocked(state.locked), true);
    if (state.visible)
        Placement::Pin(state);
}

void Session::ScheduleRecheck(_Inout_ AppState& state) noexcept
{
    if (state.hwnd == nullptr)
        return;

    // SetTimer replaces a pending timer with the same id, so a burst of power
    // notifications results in one check.
    state.visibilityDeferred = true;
    if (SetTimer(state.hwnd, IDT_SESSION_RECHECK, kSessionRecheckMs, nullptr) == 0)
        state.visibilityDeferred = false;
}
