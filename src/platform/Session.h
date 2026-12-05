#pragma once

#include <windows.h>
#include <shellapi.h>

struct AppState;

// Lock screen, logoff, disconnect, display power and suspend transitions. The
// desktop is non-interactive while any of those is active. WTS events drive
// `locked`; `Covered()` answers the same question live, because the lock screen
// image can be painted before Windows reports the session as locked.
namespace Session {

// Registers for session change and power setting notifications. Failures are
// retried on resume and when the display turns on.
void Install(_In_ HWND hwnd) noexcept;
void Uninstall(_In_ HWND hwnd) noexcept;

// One live read of the desktop state, shared by the lock-screen check and the
// fullscreen detector so the two cannot disagree about QUNS.
struct DesktopState
{
    // A secure desktop (logon, UAC, Ctrl+Alt+Del) or LockApp.exe is shown.
    bool covered = false;
    // The QUNS value read when no secure desktop was found. `qunsValid` is false
    // when the query failed; `covered` is then false as well.
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    bool qunsValid = false;
};

// Reads the desktop state once: the secure-desktop and LockApp checks first
// (they avoid the QUNS call), then one SHQueryUserNotificationState.
DesktopState QueryDesktop() noexcept;

// True while a secure desktop (logon, UAC, Ctrl+Alt+Del) or the lock screen
// covers the interactive desktop. Unlike `locked`, this is a cheap live check
// that does not wait for WTS notifications: after wake the lock screen image is
// painted before the session is reported as locked. A convenience wrapper over
// QueryDesktop().
bool Covered() noexcept;

// WM_WTSSESSION_CHANGE.
void OnChange(_Inout_ AppState& state, _In_ WPARAM event);

// WM_POWERBROADCAST. Returns true when the event was handled.
bool OnPowerBroadcast(_Inout_ AppState& state, _In_ WPARAM event, _In_ LPARAM lParam);

// Re-reads the session lock state and fullscreen coverage, then refreshes
// visibility. Called by the deferred timer after the display turns on or the
// machine resumes, once the lock screen (if any) has had time to appear.
void Recheck(_Inout_ AppState& state);

// Defers the visibility decision for a moment after the display turns on or the
// machine resumes. Showing immediately would race the lock screen image, and no
// WTS event hides the cat afterwards. Refresh keeps the cat hidden until the
// timer fires.
void ScheduleRecheck(_Inout_ AppState& state) noexcept;

} // namespace Session
