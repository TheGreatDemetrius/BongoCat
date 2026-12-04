#pragma once

#include <windows.h>

// At 96 DPI the frame is 160x100; the bottom 30 px are transparent so a paw can sink onto the taskbar.
// The scale is set for a small taskbar (in the future, the cat can be resized to fit a larger taskbar).
inline constexpr int kBaseDpi = 96;
inline constexpr int kFrameWidthAt96 = 160;
inline constexpr int kFrameHeightAt96 = 100;
inline constexpr int kTaskbarOverlapAt96 = 30;

// Frame and window size share one formula to avoid size drift.
inline int ScaleForDpi(int value, int dpi) noexcept
{
    return MulDiv(value, dpi, kBaseDpi);
}

inline int FrameWidth(int dpi) noexcept
{
    return ScaleForDpi(kFrameWidthAt96, dpi);
}

inline int FrameHeight(int dpi) noexcept
{
    return ScaleForDpi(kFrameHeightAt96, dpi);
}

inline int TaskbarOverlap(int dpi) noexcept
{
    return ScaleForDpi(kTaskbarOverlapAt96, dpi);
}
