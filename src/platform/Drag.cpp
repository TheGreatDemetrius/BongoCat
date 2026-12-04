#include "platform/Drag.h"

#include <cstdlib>

#include "core/AppState.h"
#include "platform/Fullscreen.h"
#include "platform/Placement.h"
#include "app/View.h"

namespace {

// Ends a drag gesture. The position becomes the user's wish: a real drag writes
// it right away, an interrupted gesture keeps it in memory and the next exit or
// suspend persists it.
void EndDrag(_Inout_ AppState& state, _In_ bool persist) noexcept
{
    state.dragging = false;
    state.dragArmed = false;
    // The flags are already clear, so the WM_CAPTURECHANGED caused by this call
    // does not end the gesture a second time.
    ReleaseCapture();
    Placement::Pin(state);
    state.desiredPos = state.pos;
    if (persist)
        View::SavePosition(state);
    // The cat may have moved to another monitor.
    Fullscreen::RequestCheck(state);
}

// Moves the window by the cursor delta; the frame itself is not redrawn.
void MoveDrag(_Inout_ AppState& state) noexcept
{
    POINT cursor{};
    GetCursorPos(&cursor);
    const POINT pos{state.dragWindowPos.x + cursor.x - state.dragOrigin.x,
                    state.dragWindowPos.y + cursor.y - state.dragOrigin.y};
    if (pos.x == state.pos.x && pos.y == state.pos.y)
        return;

    state.pos = pos;
    SetWindowPos(state.hwnd, nullptr, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

} // namespace

void Drag::Begin(_Inout_ AppState& state) noexcept
{
    // The OS routes clicks through the layered window's alpha, so this message
    // only arrives for a visible pixel; no GetPixel check is needed.
    state.dragArmed = true;
    state.dragging = false;
    GetCursorPos(&state.dragOrigin);
    state.dragWindowPos = state.pos;
    SetCapture(state.hwnd);
}

void Drag::Cancel(_Inout_ AppState& state) noexcept
{
    // Any interruption of the gesture is equivalent to releasing the button;
    // the dragged position is kept, but not written to the registry.
    if (state.dragging)
    {
        EndDrag(state, false);
    }
    else if (state.dragArmed)
    {
        state.dragArmed = false;
        ReleaseCapture();
    }
}

void Drag::Reanchor(_Inout_ AppState& state, _In_ POINT cursor) noexcept
{
    if (!state.dragArmed)
        return;

    // The button is still down and Windows keeps the capture across the DPI
    // change, so the gesture must survive too: the anchor is simply moved to
    // where the cat now sits, which is what the next mouse move compares to.
    state.dragOrigin = cursor;
    state.dragWindowPos = state.pos;
}

void Drag::OnMouseMove(_Inout_ AppState& state) noexcept
{
    if (!state.dragArmed)
        return;

    if (!state.dragging)
    {
        POINT cursor{};
        GetCursorPos(&cursor);
        const int dx = cursor.x - state.dragOrigin.x;
        const int dy = cursor.y - state.dragOrigin.y;
        // Armed becomes Dragging only beyond the system drag rectangle, scaled
        // for the monitor the cat is on rather than the primary display.
        const UINT dpi = static_cast<UINT>(state.dpi);
        if (std::abs(dx) < GetSystemMetricsForDpi(SM_CXDRAG, dpi)
            && std::abs(dy) < GetSystemMetricsForDpi(SM_CYDRAG, dpi))
        {
            return;
        }
        state.dragging = true;
    }

    MoveDrag(state);
}

void Drag::OnLButtonUp(_Inout_ AppState& state) noexcept
{
    if (state.dragging)
    {
        EndDrag(state, true);
    }
    else if (state.dragArmed)
    {
        // A click without movement neither moves the window nor writes.
        state.dragArmed = false;
        ReleaseCapture();
    }
}
