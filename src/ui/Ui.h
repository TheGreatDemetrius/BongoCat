#pragma once

#include <windows.h>

struct AppState;

// Tray icon, context menu, balloon notifications and localized strings.
namespace Ui {

// Picks a resource language once per process from GetUserDefaultUILanguage:
// EN-US, RU-RU, ZH-CN, ES-ES, JA-JP or PT-BR. Unsupported languages fall back to EN-US.
// The choice is applied to the calling thread with SetThreadUILanguage.
void InitLanguage() noexcept;

// Loads a localized string from STRINGTABLE. Returns the number of characters
// copied to `buffer` (without the terminating null), or zero on failure.
int String(_In_ int id, _Out_writes_(capacity) wchar_t* buffer, _In_ int capacity) noexcept;

// Adds the tray icon, stops the retry timer on success and shows a deferred
// first-run balloon once the cat is visible.
bool EnsureTrayIcon(_Inout_ AppState& state);

// Removes the tray icon so that no ghost is left behind.
void RemoveTrayIcon(_In_ HWND hwnd) noexcept;

// Shows a balloon whose text is the localized string `stringId`. Returns false
// while the tray icon is missing, so the caller can keep the balloon pending.
bool ShowBalloon(_In_ HWND hwnd, _In_ int stringId) noexcept;

// Shows a balloon that waited for a visible cat and a working tray icon. The
// flag stays set when the balloon cannot be presented yet, so the next show or
// the tray retry tries again. Both deferred balloons go through here so the two
// can never drift apart.
void ShowPendingBalloon(_Inout_ AppState& state, _Inout_ bool& pending, _In_ int stringId) noexcept;

// Everything the context menu needs at the moment it opens.
struct MenuState
{
    // The user's wish, not the actual state: the lock screen can suppress the
    // cat while Hide/Show still says Hide.
    bool userVisible = false;
    // A fullscreen app suppresses the cat regardless of the user's wish. The
    // menu replaces Hide with a disabled Fullscreen item in that case.
    bool fullscreen = false;
    unsigned int clicks = 0;
    int skin = 0;
    bool autostart = false;
};

// Shows the tray context menu at the cursor and returns the chosen command id,
// or zero when the menu was dismissed.
UINT ShowMenu(_In_ HWND hwnd, _In_ const MenuState& state) noexcept;

} // namespace Ui
