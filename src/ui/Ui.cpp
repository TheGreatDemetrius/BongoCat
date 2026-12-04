#include "ui/Ui.h"

#include <shellapi.h>

#include <cwchar>

#include "Resource.h"
#include "core/AppState.h"
#include "core/Messages.h"
#include "core/Skins.h"
#include "core/Text.h"

namespace {

constexpr UINT kTrayIconId = 1;
constexpr int kTextCapacity = 128;

struct UiLanguage
{
    WORD primary;
    LANGID id;
};

// One string table per primary language. Regional variants (for example
// zh-TW or pt-PT) use the same table as the primary language. English is both
// the first entry and the fallback for every unsupported language.
constexpr UiLanguage kUiLanguages[] = {
    { LANG_ENGLISH, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US) },
    { LANG_RUSSIAN, MAKELANGID(LANG_RUSSIAN, SUBLANG_RUSSIAN_RUSSIA) },
    { LANG_CHINESE, MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED) },
    { LANG_SPANISH, MAKELANGID(LANG_SPANISH, SUBLANG_SPANISH_MODERN) },
    { LANG_JAPANESE, MAKELANGID(LANG_JAPANESE, SUBLANG_JAPANESE_JAPAN) },
    { LANG_PORTUGUESE, MAKELANGID(LANG_PORTUGUESE, SUBLANG_PORTUGUESE_BRAZILIAN) },
};

LANGID SelectLanguage(_In_ LANGID userLanguage) noexcept
{
    const WORD primary = PRIMARYLANGID(userLanguage);
    for (const UiLanguage& language : kUiLanguages)
    {
        if (language.primary == primary)
            return language.id;
    }
    return kUiLanguages[0].id;
}

void FillTrayId(_Out_ NOTIFYICONDATAW& data, _In_ HWND hwnd) noexcept
{
    data = {};
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = kTrayIconId;
}

// Adds one menu item whose text is a localized string.
void AppendString(_In_ HMENU menu, _In_ UINT flags, _In_ UINT_PTR id, _In_ int stringId) noexcept
{
    wchar_t text[kTextCapacity]{};
    Ui::String(stringId, text, kTextCapacity);
    AppendMenuW(menu, flags, id, text);
}

// Unlocked skins show their name; locked ones show the threshold and are gray.
void AppendSkin(_In_ HMENU menu, _In_ int skin, _In_ unsigned int clicks, _In_ int current) noexcept
{
    const SkinInfo& info = kSkins[skin];
    const bool locked = info.threshold > clicks;

    wchar_t text[kTextCapacity]{};
    if (locked)
        swprintf_s(text, L"%ls (%u)", info.name, info.threshold);
    else
        swprintf_s(text, L"%ls", info.name);

    UINT flags = MF_STRING;
    if (locked)
        flags |= MF_GRAYED;
    if (skin == current)
        flags |= MF_CHECKED;

    AppendMenuW(menu, flags, IDM_SKIN_FIRST + static_cast<UINT>(skin), text);
}

// A tray icon click leaves the shell as the foreground process, so a plain
// SetForegroundWindow can be refused by the foreground lock. TrackPopupMenuEx
// needs a foreground owner to receive Esc and outside clicks; attaching to the
// current foreground thread for the duration of the call makes the request
// succeed without changing the cat's ordinary no-activate behavior.
void ForceForeground(_In_ HWND hwnd) noexcept
{
    const HWND foreground = GetForegroundWindow();
    if (foreground == hwnd)
        return;

    const DWORD currentThread = GetCurrentThreadId();
    const DWORD foregroundThread =
        foreground != nullptr ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    const bool attached = foregroundThread != 0 && foregroundThread != currentThread
                          && AttachThreadInput(currentThread, foregroundThread, TRUE) != FALSE;

    SetForegroundWindow(hwnd);

    if (attached)
        AttachThreadInput(currentThread, foregroundThread, FALSE);
}

// Adds the tray icon. The icon lives until RemoveTrayIcon, including while the
// cat is hidden. A repeated call after TaskbarCreated is safe: when NIM_ADD
// reports that the icon already exists, NIM_MODIFY confirms it is there.
bool AddTrayIcon(_In_ HWND hwnd) noexcept
{
    // The shell scales a small icon badly, so it is loaded at the notification
    // area's own size. That area follows the system DPI (the primary monitor),
    // not the monitor the cat sits on. LoadImage returns a private copy that must
    // be destroyed; NIM_ADD and NIM_MODIFY copy the handle first.
    const int size = GetSystemMetrics(SM_CXSMICON);
    const HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                                    MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
                                                    size, size, LR_DEFAULTCOLOR));
    if (icon == nullptr)
        return false;

    NOTIFYICONDATAW data{};
    FillTrayId(data, hwnd);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_APP_TRAY;
    data.hIcon = icon;
    wcscpy_s(data.szTip, L"BongoCat");

    const bool added = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    // NIM_ADD also fails when the icon is already present: a timed-out add may
    // still have reached the shell, and TaskbarCreated can be broadcast twice.
    // NIM_MODIFY only succeeds for an existing icon, so it confirms readiness.
    const bool ready = added || Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE;

    DestroyIcon(icon);
    return ready;
}

} // namespace

void Ui::InitLanguage() noexcept
{
    const LANGID selected = SelectLanguage(GetUserDefaultUILanguage());
    SetThreadUILanguage(selected);

    // A language pack that is not installed is replaced by the system default.
    // Retry with English, which every build carries a string table for.
    if (GetThreadUILanguage() != selected)
        SetThreadUILanguage(kUiLanguages[0].id);
}

int Ui::String(_In_ int id, _Out_writes_(capacity) wchar_t* buffer, _In_ int capacity) noexcept
{
    if (buffer == nullptr || capacity <= 0)
        return 0;

    buffer[0] = L'\0';
    return LoadStringW(GetModuleHandleW(nullptr), static_cast<UINT>(id), buffer, capacity);
}

bool Ui::EnsureTrayIcon(_Inout_ AppState& state)
{
    if (!AddTrayIcon(state.hwnd))
        return false;

    KillTimer(state.hwnd, IDT_TRAY_RETRY);
    // Balloons wait for the tray icon and for a visible cat: while the cat is
    // hidden they are presented by Visibility::Show instead, so they never cover
    // a fullscreen app.
    ShowPendingBalloon(state, state.firstRunBalloonPending, IDS_FIRST_RUN);
    ShowPendingBalloon(state, state.unlockBalloonPending, IDS_NEW_SKIN);
    return true;
}

void Ui::RemoveTrayIcon(_In_ HWND hwnd) noexcept
{
    NOTIFYICONDATAW data{};
    FillTrayId(data, hwnd);
    Shell_NotifyIconW(NIM_DELETE, &data);
}

bool Ui::ShowBalloon(_In_ HWND hwnd, _In_ int stringId) noexcept
{
    NOTIFYICONDATAW data{};
    FillTrayId(data, hwnd);
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_INFO;
    wcscpy_s(data.szInfoTitle, L"BongoCat");
    String(stringId, data.szInfo, static_cast<int>(ARRAYSIZE(data.szInfo)));
    // NIM_MODIFY fails while the icon is missing; the caller keeps the balloon
    // pending and retries after the icon is added.
    return Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE;
}

void Ui::ShowPendingBalloon(_Inout_ AppState& state, _Inout_ bool& pending, _In_ int stringId) noexcept
{
    if (pending && state.visible && ShowBalloon(state.hwnd, stringId))
        pending = false;
}

UINT Ui::ShowMenu(_In_ HWND hwnd, _In_ const MenuState& state) noexcept
{
    const HMENU menu = CreatePopupMenu();
    if (menu == nullptr)
        return 0;

    wchar_t counterFormat[kTextCapacity]{};
    String(IDS_COUNTER, counterFormat, kTextCapacity);
    const std::wstring counter = Text::Count(counterFormat, state.clicks);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, counter.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    // Hide/Show follows the user's wish. A fullscreen app suppresses the cat no
    // matter what the wish is, so the item names the reason and cannot be
    // clicked; a cat the user hid themselves keeps a working Show item.
    const bool fullscreenHidden = state.fullscreen && state.userVisible;
    AppendString(menu, MF_STRING | (fullscreenHidden ? MF_GRAYED : 0), IDM_TOGGLE,
                 fullscreenHidden ? IDS_FULLSCREEN : (state.userVisible ? IDS_HIDE : IDS_SHOW));

    const HMENU skins = CreatePopupMenu();
    if (skins == nullptr)
    {
        DestroyMenu(menu);
        return 0;
    }
    for (int skin = 0; skin < kSkinCount; ++skin)
        AppendSkin(skins, skin, state.clicks, state.skin);

    wchar_t skinsLabel[kTextCapacity]{};
    String(IDS_SKINS, skinsLabel, kTextCapacity);
    AppendMenuW(menu, MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(skins), skinsLabel);

    AppendString(menu, MF_STRING | (state.autostart ? MF_CHECKED : 0), IDM_AUTOSTART, IDS_AUTOSTART);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendString(menu, MF_STRING, IDM_EXIT, IDS_EXIT);

    POINT cursor{};
    GetCursorPos(&cursor);

    // The tray owner must be foreground for Esc and outside clicks to dismiss
    // the menu; the cat window itself never activates on ordinary clicks.
    ForceForeground(hwnd);
    const UINT command = TrackPopupMenuEx(menu,
                                          TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                          cursor.x, cursor.y, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
    return command;
}
