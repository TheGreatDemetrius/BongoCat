#pragma once

#include <windows.h>
#include <shellapi.h>

// Pure interpretations of QUERY_USER_NOTIFICATION_STATE shared by the
// lock-screen check and the fullscreen detector, so the two stay in one place
// and are covered by tests.
namespace DesktopRules {

// The session is not interactive: lock screen, screen saver or a disconnected
// session.
constexpr bool IsNotPresentState(_In_ QUERY_USER_NOTIFICATION_STATE state) noexcept
{
    return state == QUNS_NOT_PRESENT;
}

// A fullscreen app or Presentation Settings is running.
constexpr bool IsFullscreenState(_In_ QUERY_USER_NOTIFICATION_STATE state) noexcept
{
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN
           || state == QUNS_PRESENTATION_MODE;
}

} // namespace DesktopRules
