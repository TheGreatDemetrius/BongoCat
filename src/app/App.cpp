#include "app/App.h"

#include <windows.h>
#include <gdiplus.h>

#include "core/AppState.h"
#include "core/Messages.h"
#include "core/Timing.h"
#include "platform/Fullscreen.h"
#include "platform/Input.h"
#include "platform/Placement.h"
#include "platform/Session.h"
#include "platform/Settings.h"
#include "ui/Ui.h"
#include "app/Visibility.h"
#include "app/Window.h"

int Run(_In_ HINSTANCE instance)
{
    // The UI language is chosen once per process, before any string is loaded.
    Ui::InitLanguage();

    // A missing settings key marks the very first launch. The key is created
    // right away, so a later launch does not count as the first one.
    const bool firstRun = Settings::DetectFirstRun();

    AppState state;

    // Restoring state never writes to the registry.
    const Settings::Data settings = Settings::Load();
    state.skin = settings.skin;
    state.clicks = settings.clicks;
    // Skins unlocked at startup must not announce themselves on the first press.
    state.clicksSeen = settings.clicks;
    state.clicksSaved = settings.clicks;
    if (settings.hasPosition)
    {
        state.pos = state.desiredPos = state.posSaved = settings.pos;
        // The restored position is already stored, so exit does not rewrite it.
        state.posSavedKnown = true;
    }

    if (!Window::Create(instance, state))
        return 1;

    // A first run has no stored position: sit left of the tray notification area.
    if (!settings.hasPosition)
        state.pos = state.desiredPos = Placement::DefaultPosition(state.dpi);

    // Raw Input is registered for the whole process; visibility only gates the
    // paw animation. The periodic save timer also runs while the cat is hidden.
    Input::Install(state);
    SetTimer(state.hwnd, IDT_SAVE, kSaveIntervalMs, nullptr);

    // The icon stays in the tray even while the cat is hidden. If the shell is
    // not ready yet, a timer retries and TaskbarCreated triggers a retry too.
    const bool trayReady = Ui::EnsureTrayIcon(state);
    if (!trayReady)
        SetTimer(state.hwnd, IDT_TRAY_RETRY, kTrayRetryIntervalMs, nullptr);

    // The first launch turns autostart on and announces it once. The balloon
    // itself waits for the tray icon and for a visible cat, so it never covers a
    // fullscreen app.
    if (firstRun && Settings::EnableAutostart())
        state.firstRunBalloonPending = true;

    // Pin before the first fullscreen check so it uses the real monitor, then
    // keep the cat hidden right away if a fullscreen app is already running. The
    // secure-desktop check is read once and shared by both.
    Placement::Pin(state);
    const Session::DesktopState desktop = Session::QueryDesktop();
    state.lockScreen = desktop.covered;
    state.fullscreen = Fullscreen::Active(state, desktop);
    Visibility::Reevaluate(state);

    // The entry belongs to the installation: update a stale path only when this
    // process is the copy the installer recorded, so a Debug or source build
    // never takes autostart over.
    Settings::RefreshAutostartPath();

    MSG message{};
    for (;;)
    {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result == 0)
            break;
        if (result == -1)
            return 1;

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return static_cast<int>(message.wParam);
}

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int)
{
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, Window::kMutex);
    if (mutex == nullptr)
        return 1;

    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        // The first instance owns the window. Ask it to show the cat, or exit
        // silently if it has not created the window yet.
        if (const HWND first = FindWindowW(Window::kClass, nullptr); first != nullptr)
            PostMessageW(first, WM_APP_SHOW, 0, 0);
        CloseHandle(mutex);
        return 0;
    }

    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
    {
        CloseHandle(mutex);
        return 1;
    }

    const int result = Run(instance);

    Gdiplus::GdiplusShutdown(token);
    CloseHandle(mutex);
    return result;
}
