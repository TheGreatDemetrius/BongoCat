#pragma once

#include <windows.h>

#include "core/Metrics.h"
#include "core/Types.h"
#include "render/Renderer.h"

struct AppState
{
    HWND hwnd = nullptr;
    // Registered once so the window procedure can recognize TaskbarCreated
    // after an Explorer restart.
    UINT taskbarCreated = 0;

    // Derived from the user's wish and the suppression reasons below.
    bool visible = false;
    bool userVisible = true;
    // Lock screen, logoff or a disconnected session.
    bool locked = false;
    // A secure desktop or the lock screen is shown right now. Unlike `locked`
    // this is a live check (Session::Covered), read once per update and stored
    // here, because Windows paints the lock screen before it reports the session
    // as locked.
    bool lockScreen = false;
    // The display is off (lid closed, sleep or power saving). Nothing is drawn
    // while it is dark, and the lock state is re-read when it comes back.
    bool displayOff = false;
    // Set while the display-on or resume path waits for the lock screen to have
    // appeared. Refresh keeps the cat hidden until Session::Recheck runs.
    bool visibilityDeferred = false;
    bool fullscreen = false;
    // When the last fullscreen decision was computed (GetTickCount64), so a burst
    // of location changes costs one check per kFullscreenCheckMinMs.
    ULONGLONG fullscreenCheckedAt = 0;
    bool inputPending = false;
    // Guards the single teardown path.
    bool exiting = false;
    // The first-run balloon waits for the tray icon and for a visible cat.
    bool firstRunBalloonPending = false;
    // A skin unlocked while hidden must not interrupt a fullscreen app.
    bool unlockBalloonPending = false;

    AnimState anim = AnimState::Idle;
    AnimState nextPaw = AnimState::PawLeft;
    TimerSet timers{};

    bool dragging = false;
    bool dragArmed = false;
    POINT dragOrigin{};
    POINT dragWindowPos{};

    // The user's position. Pin derives the displayed position from it, so a
    // transient resolution change never overwrites the wish.
    POINT desiredPos{};
    // Displayed position; Pin may clamp it away from desiredPos.
    POINT pos{};
    // The position last written to the registry. Exit and suspend skip an
    // unchanged write, the way clicksSaved does for the counter.
    POINT posSaved{};
    bool posSavedKnown = false;
    unsigned int clicks = 0;
    unsigned int clicksSeen = 0;
    unsigned int clicksSaved = 0;

    int skin = 0;
    Renderer::FrameSet frames;
    // Reused GDI target for UpdateLayeredWindow, rebuilt only on size changes.
    Renderer::Surface surface;

    int dpi = kBaseDpi;
    InputMask inputMask{};
};
