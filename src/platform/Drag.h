#pragma once

#include <sal.h>
#include <windows.h>

struct AppState;

// Dragging FSM: None -> Armed -> Dragging. Losing the capture, hiding the cat or
// exiting cancels the gesture.
namespace Drag {

// Arms the gesture on a click over a visible pixel.
void Begin(_Inout_ AppState& state) noexcept;

// Ends the gesture without moving or saving anything.
void Cancel(_Inout_ AppState& state) noexcept;

// Re-baselines an active gesture at `cursor` after the window was moved under
// it (a DPI change across monitors), so the drag continues from the new spot
// instead of jumping back to the anchor taken on mouse down. Does nothing when
// no gesture is armed.
void Reanchor(_Inout_ AppState& state, _In_ POINT cursor) noexcept;

void OnMouseMove(_Inout_ AppState& state) noexcept;
void OnLButtonUp(_Inout_ AppState& state) noexcept;

} // namespace Drag
