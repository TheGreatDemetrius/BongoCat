#pragma once

#include <sal.h>

struct AppState;

// App-side animation host: decodes and presents frames, keeps the window timers
// equal to Animation::AnimRequiredTimers and handles input messages.
namespace View {

using Transition = void (*)(AppState&) noexcept;

// Loads the active skin at the current DPI. Keeps the previous frames on
// failure; when no usable frames exist at this size, the default skin is shown
// and state.skin follows it without being persisted.
bool EnsureFrames(_Inout_ AppState& state);

bool PresentFrame(_In_ AppState& state);

// Writes the counter only when it changed since the last save. Write failures
// stay silent and are not retried.
void SaveCounter(_Inout_ AppState& state) noexcept;

// Writes the wished position only when it changed since the last save, so an
// idle run does no registry work. Write failures stay silent and are not retried.
void SavePosition(_Inout_ AppState& state) noexcept;

// Brings the armed timers to Animation::AnimRequiredTimers.
void SyncTimers(_Inout_ AppState& state) noexcept;

// Runs one FSM transition, then syncs timers and the layered window. The frame
// is redrawn only when `anim` (and therefore the visible frame) changed.
void ApplyTransition(_Inout_ AppState& state, _In_ Transition transition);

// Input starts the next paw. Unlike a tick, a new paw always interrupts the
// current frame and restarts IDT_PAW.
void StartPaw(_Inout_ AppState& state);

// Re-applies the frame size for the current DPI, moves to state.pos and pins the
// window. Never writes the persisted position: only a drag or exit does.
void Relayout(_Inout_ AppState& state);

// Handles WM_APP_INPUT: announces newly unlocked skins and plays a paw.
void HandleInput(_Inout_ AppState& state);

} // namespace View
