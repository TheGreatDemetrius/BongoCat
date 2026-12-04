#pragma once

#include <windows.h>

struct AppState;

// DPI, resolution and work-area changes that move or rescale the cat.
namespace Display {

// WM_DPICHANGED.
void OnDpiChanged(_Inout_ AppState& state, _In_ WPARAM wParam, _In_ LPARAM lParam);

// WM_DISPLAYCHANGE / WM_SETTINGCHANGE (work area).
void OnDisplayChanged(_Inout_ AppState& state, _In_ UINT message, _In_ WPARAM wParam);

} // namespace Display
