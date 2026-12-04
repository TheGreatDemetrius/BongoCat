#include "app/Commands.h"

#include "core/AppState.h"
#include "Resource.h"
#include "platform/Settings.h"
#include "app/Shutdown.h"
#include "core/Skins.h"
#include "ui/Ui.h"
#include "app/View.h"
#include "app/Visibility.h"

namespace {

// Reloads the frames first; the skin that is actually displayed is saved only
// after a successful switch.
void ChangeSkin(_Inout_ AppState& state, _In_ int skin)
{
    if (skin < 0 || skin >= kSkinCount || skin == state.skin)
        return;
    if (kSkins[skin].threshold > state.clicks)
        return;

    const int previous = state.skin;
    state.skin = skin;
    if (!View::EnsureFrames(state))
    {
        state.skin = previous;
        return;
    }

    // Persist what the cat displays, not what the menu asked for: a DPI change
    // that Relayout has not handled yet can make EnsureFrames fall back to the
    // default skin, and state.skin follows the frames on screen.
    Settings::SaveSkin(state.skin);
    View::PresentFrame(state);
}

} // namespace

void Commands::OpenTrayMenu(_Inout_ AppState& state)
{
    Ui::MenuState menu{};
    menu.userVisible = state.userVisible;
    menu.fullscreen = state.fullscreen;
    menu.clicks = state.clicks;
    menu.skin = state.skin;
    // The autostart state is read on every open; only a command writes.
    menu.autostart = Settings::AutostartEnabled();

    const UINT command = Ui::ShowMenu(state.hwnd, menu);
    switch (command)
    {
    case 0:
        break;
    case IDM_TOGGLE:
        Visibility::Toggle(state);
        break;
    case IDM_AUTOSTART:
        if (menu.autostart)
            Settings::DisableAutostart();
        else
            Settings::EnableAutostart();
        break;
    case IDM_EXIT:
        Shutdown::Exit(state);
        break;
    default:
        if (command >= IDM_SKIN_FIRST && command <= IDM_SKIN_LAST)
            ChangeSkin(state, static_cast<int>(command - IDM_SKIN_FIRST));
        break;
    }
}
