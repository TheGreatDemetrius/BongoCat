#pragma once

#include <windows.h>

// Runs the application after the single-instance check and GDI+ initialization.
// Returns the process exit code.
int Run(_In_ HINSTANCE instance);
