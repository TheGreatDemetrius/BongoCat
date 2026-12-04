#include "platform/Placement.h"

#include "core/AppState.h"
#include "core/Metrics.h"

namespace {

// Windows 11 shows toasts and legacy tray balloons in a 364-DIP-wide banner in
// the bottom-right corner. The gap keeps the cat clear of the banner's shadow.
constexpr int kNotificationBannerAt96 = 364;
constexpr int kNotificationGapAt96 = 20;

int ClampValue(int value, int low, int high) noexcept
{
    if (high < low)
        high = low;
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

int Min(int left, int right) noexcept
{
    return left < right ? left : right;
}

} // namespace

SIZE Placement::WindowSize(_In_ const AppState& state) noexcept
{
    if (state.frames.width > 0 && state.frames.height > 0)
        return SIZE{state.frames.width, state.frames.height};
    return SIZE{FrameWidth(state.dpi), FrameHeight(state.dpi)};
}

bool Placement::Clamp(_Inout_ POINT& pos, _In_ SIZE size, _In_ int overlap,
                      _In_ const RECT& work, _In_ const RECT& monitor) noexcept
{
    // Only the visible cat has to stay inside the work area; the transparent
    // strip below it may hang over the taskbar.
    const RECT visible{pos.x, pos.y, pos.x + size.cx, pos.y + size.cy - overlap};
    if (visible.left >= work.left && visible.top >= work.top &&
        visible.right <= work.right && visible.bottom <= work.bottom)
    {
        return false;
    }

    POINT clamped{};
    clamped.x = ClampValue(pos.x, work.left, work.right - size.cx);
    // The visible bottom stops at the work area, while the whole window never
    // goes below the monitor edge (a vertical taskbar leaves no room for it).
    clamped.y = ClampValue(pos.y, work.top,
                           Min(work.bottom - size.cy + overlap, monitor.bottom - size.cy));

    if (clamped.x == pos.x && clamped.y == pos.y)
        return false;

    pos = clamped;
    return true;
}

bool Placement::Pin(_Inout_ AppState& state) noexcept
{
    const SIZE size = WindowSize(state);
    const int overlap = TaskbarOverlap(state.dpi);

    const RECT visible{state.pos.x, state.pos.y, state.pos.x + size.cx,
                       state.pos.y + size.cy - overlap};

    // Derive the monitor from the position being pinned, not from where the
    // window currently is: callers assign state.pos first and rely on Pin to
    // honour it, even after a monitor was unplugged and plugged back in.
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    const HMONITOR monitor = MonitorFromRect(&visible, MONITOR_DEFAULTTONEAREST);
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &info))
        return false;

    POINT pos = state.pos;
    Clamp(pos, size, overlap, info.rcWork, info.rcMonitor);

    state.pos = pos;
    // Move unconditionally, even when no clamping was needed: state.pos is the
    // displayed position, and the window may still sit at an old clamped spot
    // while the wish is valid again (a monitor came back). Moving a layered
    // window that is already there carries no repaint, so callers can rely on
    // the window and state.pos matching after Pin.
    SetWindowPos(state.hwnd, nullptr, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return true;
}

void Placement::AdoptSuggested(_Inout_ AppState& state, _In_ POINT suggested) noexcept
{
    state.pos = suggested;
    // Only a gesture that actually moved the window belongs to the user. An
    // armed click that has not crossed the drag rectangle yet, and a window
    // Windows moved on its own, both keep the saved wish.
    if (state.dragging)
        state.desiredPos = suggested;
}

POINT Placement::DefaultPosition(_In_ int dpi) noexcept
{
    const int width = FrameWidth(dpi);
    const int height = FrameHeight(dpi);

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    const HMONITOR monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &info))
        return POINT{0, 0};

    const RECT& work = info.rcWork;
    // The first-run balloon appears in the Windows notification banner, so the
    // cat stops left of that banner instead of covering it.
    const int clearance = ScaleForDpi(kNotificationBannerAt96 + kNotificationGapAt96, dpi);
    POINT pos{work.right - clearance - width, work.bottom - height + TaskbarOverlap(dpi)};

    // A tray wider than the banner (many shown icons) must stay uncovered too.
    const HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    const HWND tray = taskbar != nullptr
                          ? FindWindowExW(taskbar, nullptr, L"TrayNotifyWnd", nullptr)
                          : nullptr;
    RECT trayRect{};
    if (tray != nullptr && GetWindowRect(tray, &trayRect))
        pos.x = Min(pos.x, trayRect.left - width);

    // Keep the cat on the work area even when the banner leaves no room.
    pos.x = ClampValue(pos.x, work.left, work.right - width);

    // A vertical taskbar leaves no room for the transparent strip.
    const int maxY = info.rcMonitor.bottom - height;
    if (pos.y > maxY)
        pos.y = maxY;
    return pos;
}
