#pragma once

#include <windows.h>

// Pure window predicates shared by the fullscreen detector and its tests.
namespace WindowRules {

// Overlay helpers (NVIDIA, Steam, Discord) span the monitor without being the
// app the user is looking at. Treating them as fullscreen would keep the cat
// hidden for as long as the overlay exists, so they are skipped. The markers are
// click-through, non-activatable and tool windows; WS_EX_LAYERED alone is only a
// rendering technique (WPF, Electron, some video players), so it must not decide
// that a window is an overlay.
inline constexpr DWORD kOverlayExStyles =
    WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

constexpr bool IsOverlay(_In_ DWORD exStyle) noexcept
{
    return (exStyle & kOverlayExStyles) != 0;
}

// A borderless fullscreen app drops its caption; a normal maximized window
// keeps it even though its frame covers the whole monitor.
constexpr bool IsMaximizedWithCaption(_In_ DWORD style) noexcept
{
    return (style & WS_MAXIMIZE) != 0 && (style & WS_CAPTION) == WS_CAPTION;
}

// True when `frame` covers `target` up to the given rounding tolerance.
constexpr bool FillsRect(_In_ const RECT& frame, _In_ const RECT& target, _In_ int tolerance) noexcept
{
    return frame.left <= target.left + tolerance && frame.top <= target.top + tolerance
           && frame.right >= target.right - tolerance && frame.bottom >= target.bottom - tolerance;
}

// True when the two rectangles share a non-empty area. Touching edges do not
// count, so a window parked exactly next to the monitor is not on it.
constexpr bool IntersectsRect(_In_ const RECT& a, _In_ const RECT& b) noexcept
{
    return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

// The final coverage check allows a few pixels of DPI rounding. The pre-filter
// before it can be much looser because it only decides whether the DWM query is
// worth paying for; the final check stays tight.
inline constexpr int kPrefilterTolerancePx = 16;
inline constexpr int kFrameTolerancePx = 2;

// What the fullscreen scan needs to know about one top-level window. The cheap
// fields come from direct queries; `cloaked` and `visibleFrame` cost a DWM call
// each, so the scan fills them only for windows that still can decide.
struct WindowProbe
{
    bool visible = false;
    bool iconic = false;
    // A shell or desktop window covers the monitor without being an app.
    bool shell = false;
    // A cloaked window is not drawn although it may still be the foreground.
    bool cloaked = false;
    DWORD exStyle = 0;
    DWORD style = 0;
    // GetWindowRect: a maximized window includes its invisible resize border.
    RECT windowRect{};
    // DWMWA_EXTENDED_FRAME_BOUNDS: the part of the window the user can see.
    RECT visibleFrame{};
};

// The verdict for one window of the Z-order walk.
enum class WindowVerdict
{
    // Not a window that can be the app the user sees: the walk keeps going.
    Skip,
    // The first window the user sees, covering only part of the monitor.
    Overlaps,
    // The first window the user sees, filling the monitor: the fullscreen app.
    Fullscreen,
};

// Decides one window of the walk. `monitor` is the whole monitor rectangle, not
// the work area: a fullscreen app hides the taskbar. The walk stops at the first
// verdict that is not Skip, so a normal window in front of a fullscreen app is
// what the user sees: the app behind it must not be mistaken for the foreground.
constexpr WindowVerdict ClassifyWindow(_In_ const WindowProbe& window,
                                       _In_ const RECT& monitor) noexcept
{
    // A cloaked window is skipped rather than stopped at: it is invisible even
    // when it covers the monitor, so the app underneath is what the user sees.
    if (!window.visible || window.iconic || window.shell || window.cloaked)
        return WindowVerdict::Skip;
    if (IsOverlay(window.exStyle))
        return WindowVerdict::Skip;
    if (!IntersectsRect(window.visibleFrame, monitor))
        return WindowVerdict::Skip;

    // The window decides the answer from here on. A borderless app fills the
    // monitor; a maximized window with a caption fills it too but is still a
    // normal window the user is looking at.
    if (FillsRect(window.windowRect, monitor, kPrefilterTolerancePx)
        && !IsMaximizedWithCaption(window.style)
        && FillsRect(window.visibleFrame, monitor, kFrameTolerancePx))
    {
        return WindowVerdict::Fullscreen;
    }

    return WindowVerdict::Overlaps;
}

} // namespace WindowRules
