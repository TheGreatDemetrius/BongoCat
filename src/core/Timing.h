#pragma once

#include <windows.h>

inline constexpr UINT kTickIntervalMs = 10000;
inline constexpr UINT kFrameDurationMs = 300;
// Only a changed counter is written, so an idle cat performs no registry work.
inline constexpr UINT kSaveIntervalMs = 60000;
inline constexpr UINT kTrayRetryIntervalMs = 2000;
// After the display turns on or the machine resumes, the lock screen is painted
// before the session is reported as locked. The visibility decision waits.
inline constexpr UINT kSessionRecheckMs = 1200;
// A dragged or resized foreground window reports a location change for every
// move, and each fullscreen check walks every top-level window. Requests are
// therefore coalesced to one check per interval, with a trailing check for the
// last event of the burst.
inline constexpr UINT kFullscreenCheckMinMs = 500;

// How long a coalesced fullscreen check still has to wait; zero means it may run
// now. Elapsed time can already exceed the interval, including the first request
// of a process, where there is no previous check.
constexpr unsigned int CoalesceDelay(ULONGLONG elapsed, ULONGLONG interval) noexcept
{
    return elapsed < interval ? static_cast<unsigned int>(interval - elapsed) : 0u;
}
