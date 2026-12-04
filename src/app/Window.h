#pragma once

#include <windows.h>

#include <string_view>

struct AppState;

// Main layered window: class registration, creation and message dispatch.
namespace Window {

// The GUID keeps every name this application creates unique, so FindWindow and
// CreateMutex cannot match a program that uses a similar name.
inline constexpr std::wstring_view kGuid = L"{3398CC86-A9B0-48C2-84A2-A2FDDD356F07}";
inline constexpr wchar_t kClass[] =
    L"BongoCat.MainWindow.{3398CC86-A9B0-48C2-84A2-A2FDDD356F07}";
inline constexpr wchar_t kMutex[] = L"Local\\BongoCat.{3398CC86-A9B0-48C2-84A2-A2FDDD356F07}";
inline constexpr wchar_t kTitle[] = L"BongoCat";

// The names spell the GUID out, so the shared copy is checked at compile time.
static_assert(std::wstring_view(kClass).ends_with(kGuid));
static_assert(std::wstring_view(kMutex).ends_with(kGuid));

bool Create(_In_ HINSTANCE instance, _Inout_ AppState& state);

} // namespace Window
