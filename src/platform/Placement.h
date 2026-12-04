#pragma once

#include <windows.h>

struct AppState;

// Window size and position relative to the monitor work area.
namespace Placement {

// Current window size: the decoded frames once available, the DPI formula before.
SIZE WindowSize(_In_ const AppState& state) noexcept;

// Clamps `pos` so the visible part of the window stays inside `work` while the
// transparent bottom strip may overlap the taskbar. The whole window never goes
// below the monitor edge, which matters when a vertical taskbar leaves no room
// for the strip. Returns true only when `pos` changed.
bool Clamp(_Inout_ POINT& pos, _In_ SIZE size, _In_ int overlap,
           _In_ const RECT& work, _In_ const RECT& monitor) noexcept;

// Pins the window into the work area of the monitor under its visible rect and
// moves it to the clamped state.pos. The transparent bottom strip may overlap
// the taskbar but never the monitor edge. The move is unconditional, so after a
// successful call the window and state.pos always match. Returns false only when
// the monitor cannot be resolved.
bool Pin(_Inout_ AppState& state) noexcept;

// Applies the window rectangle Windows suggests on WM_DPICHANGED. The displayed
// position always follows it, but it becomes the user's wish only while a real
// drag is in progress: Windows also sends this message when it moved the window
// itself (a monitor with another scaling was unplugged), and that forced spot
// must not replace the saved position.
void AdoptSuggested(_Inout_ AppState& state, _In_ POINT suggested) noexcept;

// First-run position: left of the Windows notification banner in the bottom-right
// corner (so the first-run balloon stays visible), sitting on the taskbar.
POINT DefaultPosition(_In_ int dpi) noexcept;

} // namespace Placement
