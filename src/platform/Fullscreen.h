#pragma once

#include <sal.h>

struct AppState;
namespace Session { struct DesktopState; }

// Fullscreen detector. It is the `fullscreen` input of the visibility FSM and
// runs for the whole process, including while the cat is hidden.
namespace Fullscreen {

// True when a fullscreen app (or Presentation Settings) covers the monitor the
// cat sits on. Top-level windows on that monitor are walked in Z-order: overlay
// helpers (layered, transparent or tool windows) are skipped, and the first
// opaque window decides. QUNS is session-wide, so it only applies when the
// foreground is on the cat's monitor; a fullscreen app on another monitor does
// not hide the cat. A missing foreground window falls back to QUNS, and while
// the cat itself is the foreground (the open tray menu) only the window scan
// answers, because QUNS then describes the cat.
// `desktop` is the caller's live desktop snapshot: the caller reads it once per
// update and reuses the same QUNS value for the lock-screen check and this one,
// so the two cannot disagree.
bool Active(_In_ const AppState& state, _In_ const Session::DesktopState& desktop) noexcept;

// Re-reads the fullscreen state and refreshes visibility. The lock screen and
// display power are handled by Session, so the check is skipped while locked.
void Update(_Inout_ AppState& state);

// Requests a check for a bursty WinEvent notification: at most one check per
// kFullscreenCheckMinMs, with one trailing check for the last event of a burst.
void RequestCheck(_Inout_ AppState& state) noexcept;

// Installs the process-wide WinEvent hooks. A failure only disables auto-hide.
void InstallHooks(_Inout_ AppState& state) noexcept;

// Stops callbacks before the window and the state go away.
void UninstallHooks() noexcept;

} // namespace Fullscreen
