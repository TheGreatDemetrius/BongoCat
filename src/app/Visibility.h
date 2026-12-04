#pragma once

#include <sal.h>

struct AppState;

// Visibility FSM: visible == userVisible && !locked && !lockScreen && !displayOff
// && !fullscreen && !visibilityDeferred. `lockScreen` is refreshed live on every
// Refresh call, so a lock screen that produced no WTS event still hides the cat.
// Show and Hide assign `visible`; Refresh and Reevaluate are the only places that
// decide which of them to call from the visibility inputs.
namespace Visibility {

void Show(_Inout_ AppState& state);
void Hide(_Inout_ AppState& state);

// Pure visibility decision from the inputs above. `visible` is the result, not
// an input, so this can differ from state.visible.
bool Desired(_In_ const AppState& state) noexcept;

// Reads `lockScreen` live and applies the visibility inputs. A suppressed cat
// stays hidden even when the user wants to see it, so the window changes only
// when the result differs.
void Refresh(_Inout_ AppState& state);

// Applies the inputs without reading `lockScreen`: for a caller that has just
// stored a fresh secure-desktop check in state.lockScreen and must not repeat it.
void Reevaluate(_Inout_ AppState& state);

// Toggles the user's wish, not the actual state: a suppressed cat stays hidden.
void Toggle(_Inout_ AppState& state);

} // namespace Visibility
