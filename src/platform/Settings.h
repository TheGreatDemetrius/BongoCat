#pragma once

#include <windows.h>

#include <string>

// Persistent state in HKCU\Software\BongoCat: REG_DWORD values Skin and
// ClickCount, and WindowPos (one 8-byte REG_BINARY with two int32 coordinates).
// Also owns the Windows autostart entries: the Run value and StartupApproved.
namespace Settings {

struct Data
{
    int skin = 0;
    unsigned int clicks = 0;
    POINT pos{};
    // The position is stored as one value, so both coordinates always come from
    // the same save.
    bool hasPosition = false;
};

// Reads and normalizes the stored values. Missing or damaged values fall back to
// defaults. Reading never creates the key and never writes to the registry.
Data Load() noexcept;

#ifdef BONGOCAT_TESTING
// Test seams: the same logic against arbitrary keys instead of the HKCU entries.
Data LoadFromKey(HKEY root, const wchar_t* path) noexcept;
bool DetectFirstRunIn(HKEY root, const wchar_t* path) noexcept;
bool AutostartEnabledIn(HKEY root, const wchar_t* runPath, const wchar_t* approvedPath) noexcept;
bool EnableAutostartIn(HKEY root, const wchar_t* runPath, const wchar_t* approvedPath);
bool DisableAutostartIn(HKEY root, const wchar_t* runPath, const wchar_t* approvedPath) noexcept;
#endif

// Returns true when HKCU\Software\BongoCat is missing, that is on the very first
// launch. The key is created right away so a later launch is not the first one.
bool DetectFirstRun() noexcept;

// Write failures are ignored: the application keeps running without dialogs.
void SaveSkin(int skin) noexcept;
void SaveCounter(unsigned int clicks) noexcept;
void SavePosition(POINT pos) noexcept;

// Autostart state is read whenever the menu opens; writes happen only on a
// command. Disabling keeps the Run value and records the disabled state in
// StartupApproved, so Task Manager still lists the entry as disabled. An
// enabled state requires the Run value to exist; otherwise the Run value alone
// decides.
bool AutostartEnabled() noexcept;
bool EnableAutostart();
bool DisableAutostart() noexcept;

// Updates an existing Run value when its executable sits at another path, keeping
// any arguments the user appended. Only the copy inside the folder the installer
// recorded (HKLM\Software\BongoCat\InstallLocation) may rewrite the entry, so a
// Debug or source build started first cannot make the next login start it. A
// value that already points here, or that is not written as a quoted "path"
// [arguments], is left untouched, and StartupApproved is never written.
void RefreshAutostartPath() noexcept;

#ifdef BONGOCAT_TESTING
// Test seam: fills `command` with the Run value RefreshAutostartPath would store
// for `stored` when the executable lives at `module` inside `installFolder`. False
// means the stored value must be kept as is.
bool RefreshedCommand(const std::wstring& stored, const std::wstring& module,
                      const std::wstring& installFolder, std::wstring& command) noexcept;

// Test seam: decides autostart from the Run value's presence and the
// StartupApproved blob, as AutostartEnabled does after reading the registry.
// A null blob or a zero size means StartupApproved is missing.
bool AutostartEnabledFrom(bool runPresent, const BYTE* approved, DWORD size) noexcept;
#endif

} // namespace Settings
