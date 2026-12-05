#include "platform/Settings.h"

#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <string_view>
#include <vector>

#include "core/Skins.h"

namespace {

constexpr wchar_t kKeyPath[] = L"Software\\BongoCat";
constexpr wchar_t kValueSkin[] = L"Skin";
constexpr wchar_t kValuePos[] = L"WindowPos";
constexpr wchar_t kValueClicks[] = L"ClickCount";

// The position is one 8-byte value: two little-endian int32 coordinates. A
// single RegSetValueExW replaces it as a whole, so a crash cannot leave X and Y
// from different saves.
constexpr DWORD kPosSize = 2 * sizeof(std::int32_t);

constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kApprovedKeyPath[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr wchar_t kAutostartValue[] = L"BongoCat";

// The installer records the folder it owns under HKLM\Software\BongoCat; the
// application only reads it.
constexpr wchar_t kInstallLocation[] = L"InstallLocation";

// StartupApproved is a 12-byte blob: a state byte followed by 11 zero bytes.
constexpr DWORD kApprovedSize = 12;
// Anything longer is not a StartupApproved value this code understands. The size
// is queried before the blob is read, so a different length is handled instead
// of failing the read.
constexpr DWORD kApprovedMaxSize = 1024;
constexpr BYTE kApprovedEnabled = 0x02;
constexpr BYTE kApprovedDisabled = 0x03;

// Owns a registry key handle.
struct Key
{
    HKEY handle = nullptr;

    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;

    ~Key()
    {
        if (handle != nullptr)
            RegCloseKey(handle);
    }

    // Opens an existing key: reading must not create it.
    bool Open(_In_ HKEY root, _In_ const wchar_t* path, _In_ REGSAM access = KEY_QUERY_VALUE) noexcept
    {
        return RegOpenKeyExW(root, path, 0, access, &handle) == ERROR_SUCCESS;
    }

    bool Open(_In_ const wchar_t* path, _In_ REGSAM access = KEY_QUERY_VALUE) noexcept
    {
        return Open(HKEY_CURRENT_USER, path, access);
    }

    // Creates the key under `root` when it is missing so the first write succeeds.
    bool Create(_In_ HKEY root, _In_ const wchar_t* path,
                _In_ REGSAM access = KEY_SET_VALUE) noexcept
    {
        return RegCreateKeyExW(root, path, 0, nullptr, REG_OPTION_NON_VOLATILE,
                               access, nullptr, &handle, nullptr) == ERROR_SUCCESS;
    }

    bool Create(_In_ const wchar_t* path, _In_ REGSAM access = KEY_SET_VALUE) noexcept
    {
        return Create(HKEY_CURRENT_USER, path, access);
    }
};

// Returns true only for a REG_DWORD of exactly four bytes.
bool ReadDword(_In_ HKEY key, _In_ const wchar_t* name, _Out_ DWORD& value) noexcept
{
    DWORD type = 0;
    DWORD size = sizeof(DWORD);
    DWORD data = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(&data), &size) != ERROR_SUCCESS)
        return false;
    if (type != REG_DWORD || size != sizeof(DWORD))
        return false;
    value = data;
    return true;
}

void WriteDword(_In_ const wchar_t* name, _In_ DWORD value) noexcept
{
    Key key;
    if (!key.Create(kKeyPath))
        return;
    RegSetValueExW(key.handle, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

// Packs the two coordinates into the 8-byte representation of kValuePos.
void PackPosition(_In_ POINT pos, _Out_writes_bytes_(kPosSize) BYTE* data) noexcept
{
    const std::int32_t x = static_cast<std::int32_t>(pos.x);
    const std::int32_t y = static_cast<std::int32_t>(pos.y);
    std::memcpy(data, &x, sizeof(x));
    std::memcpy(data + sizeof(x), &y, sizeof(y));
}

// Reads the packed position. A missing value, another type or another size is
// rejected, so a damaged value never yields a position.
bool ReadPosition(_In_ HKEY key, _Out_ POINT& pos) noexcept
{
    DWORD type = 0;
    DWORD size = kPosSize;
    BYTE data[kPosSize]{};
    if (RegQueryValueExW(key, kValuePos, nullptr, &type, data, &size) != ERROR_SUCCESS)
        return false;
    if (type != REG_BINARY || size != kPosSize)
        return false;

    std::int32_t x = 0;
    std::int32_t y = 0;
    std::memcpy(&x, data, sizeof(x));
    std::memcpy(&y, data + sizeof(x), sizeof(y));
    pos = POINT{static_cast<LONG>(x), static_cast<LONG>(y)};
    return true;
}

bool WriteString(_In_ HKEY root, _In_ const wchar_t* path, _In_ const wchar_t* name,
                 _In_ const std::wstring& value) noexcept
{
    Key key;
    if (!key.Create(root, path))
        return false;

    const DWORD size = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    return RegSetValueExW(key.handle, name, 0, REG_SZ,
                          reinterpret_cast<const BYTE*>(value.c_str()), size) == ERROR_SUCCESS;
}

bool WriteBinary(_In_ HKEY root, _In_ const wchar_t* path, _In_ const wchar_t* name,
                 _In_ const BYTE* data, _In_ DWORD size) noexcept
{
    Key key;
    if (!key.Create(root, path))
        return false;
    return RegSetValueExW(key.handle, name, 0, REG_BINARY, data, size) == ERROR_SUCCESS;
}

void DeleteValue(_In_ HKEY root, _In_ const wchar_t* path, _In_ const wchar_t* name) noexcept
{
    Key key;
    if (key.Open(root, path, KEY_SET_VALUE))
        RegDeleteValueW(key.handle, name);
}

// Full path of the running executable.
bool ModulePath(_Out_ std::wstring& path)
{
    DWORD capacity = MAX_PATH;
    for (;;)
    {
        path.resize(capacity);
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), capacity);
        if (length == 0)
            return false;
        if (length < capacity)
        {
            path.resize(length);
            return true;
        }
        if (capacity >= 32768)
            return false;
        capacity *= 2;
    }
}

// StartupApproved blob for the given state byte.
void ApprovedBlob(_Out_ BYTE (&data)[kApprovedSize], _In_ BYTE state) noexcept
{
    for (BYTE& byte : data)
        byte = 0;
    data[0] = state;
}

// StartupApproved disables an entry when the first byte is odd; 0x02 is the
// enabled state written by EnableAutostart. A missing or empty blob leaves the
// decision to the Run value.
bool AutostartEnabledDecision(_In_ bool runPresent, _In_opt_ const BYTE* approved,
                              _In_ DWORD size) noexcept
{
    if (approved != nullptr && size >= 1 && (approved[0] & 1) != 0)
        return false;
    return runPresent;
}

Settings::Data LoadKey(_In_ HKEY root, _In_ const wchar_t* path) noexcept
{
    Settings::Data data;

    Key key;
    if (!key.Open(root, path))
        return data;

    DWORD clicks = 0;
    if (ReadDword(key.handle, kValueClicks, clicks))
        data.clicks = clicks;

    // A skin outside the table, locked by the counter or not a REG_DWORD falls
    // back to the default skin.
    DWORD skin = 0;
    if (ReadDword(key.handle, kValueSkin, skin)
        && skin < static_cast<DWORD>(kSkinCount)
        && kSkins[skin].threshold <= data.clicks)
    {
        data.skin = static_cast<int>(skin);
    }

    // The position is one atomic value: both coordinates or neither.
    POINT pos{};
    if (ReadPosition(key.handle, pos))
    {
        data.pos = pos;
        data.hasPosition = true;
    }

    return data;
}

// Reads a REG_SZ value as a whole. Missing values, other types and absurd
// sizes are ignored.
bool ReadString(_In_ HKEY root, _In_ const wchar_t* path, _In_ const wchar_t* name,
                _Out_ std::wstring& value) noexcept
{
    DWORD size = 0;
    if (RegGetValueW(root, path, name, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS
        || size < sizeof(wchar_t) || size > 32 * 1024)
        return false;

    value.resize(size / sizeof(wchar_t));
    if (RegGetValueW(root, path, name, RRF_RT_REG_SZ, nullptr, value.data(), &size)
        != ERROR_SUCCESS)
        return false;
    value.resize(std::wcslen(value.c_str()));
    return true;
}

// Splits a Run command written as "path" [arguments] into the executable and
// everything after the closing quote. BongoCat writes its value in that shape,
// so anything else was written by the user or another tool and is not ours to
// rewrite.
bool SplitCommand(_In_ const std::wstring& command, _Out_ std::wstring& exe,
                  _Out_ std::wstring& rest) noexcept
{
    if (command.size() < 2 || command.front() != L'"')
        return false;

    const size_t close = command.find(L'"', 1);
    if (close == std::wstring::npos || close == 1)
        return false;

    exe.assign(command, 1, close - 1);
    rest = close + 1 < command.size() ? command.substr(close + 1) : std::wstring{};
    return true;
}

// Fills `command` with the Run value that points at `module`. False means the
// stored value must stay as it is: it already points here, or it is not written
// as a quoted command.
bool BuildCommand(_In_ const std::wstring& stored, _In_ const std::wstring& module,
                  _Out_ std::wstring& command) noexcept
{
    std::wstring exe;
    std::wstring rest;
    if (!SplitCommand(stored, exe, rest))
        return false;

    // Only the executable is compared: arguments the user appended are not a
    // reason to rewrite the value, and they are carried over when it moves.
    if (_wcsicmp(exe.c_str(), module.c_str()) == 0)
        return false;

    command = L"\"" + module + L"\"" + rest;
    return true;
}

// True when `module` is a file inside `folder`, the folder the installer owns.
// Autostart belongs to the installation: a Debug or source build that happens to
// run first must not move the entry to itself, because the next login would then
// start that copy instead of the installed one.
bool IsInstalledCopy(std::wstring_view module, std::wstring_view folder) noexcept
{
    // $INSTDIR carries no trailing separator, but a value written by hand may.
    while (!folder.empty() && (folder.back() == L'\\' || folder.back() == L'/'))
        folder.remove_suffix(1);

    // The separator after the folder keeps "BongoCatOld" from matching
    // "BongoCat".
    if (folder.empty() || module.size() < folder.size() + 2)
        return false;

    return _wcsnicmp(module.data(), folder.data(), folder.size()) == 0
           && (module[folder.size()] == L'\\' || module[folder.size()] == L'/');
}

// The decision RefreshAutostartPath makes: only the installed copy may rewrite
// the Run value, and only when the stored value is one this application wrote.
bool UpdatedCommand(_In_ const std::wstring& stored, _In_ const std::wstring& module,
                    _In_ const std::wstring& installFolder, _Out_ std::wstring& command) noexcept
{
    if (!IsInstalledCopy(module, installFolder))
        return false;
    return BuildCommand(stored, module, command);
}

// Reads the StartupApproved blob, querying its size first. A fixed-size buffer
// would make RegGetValueW report ERROR_MORE_DATA for a longer blob, and a
// disabled entry would then look enabled.
bool ReadApproved(_In_ HKEY root, _In_ const wchar_t* path,
                  _Out_ std::vector<BYTE>& blob) noexcept
{
    blob.clear();

    DWORD size = 0;
    if (RegGetValueW(root, path, kAutostartValue, RRF_RT_REG_BINARY, nullptr, nullptr, &size)
            != ERROR_SUCCESS
        || size == 0 || size > kApprovedMaxSize)
        return false;

    blob.resize(size);
    if (RegGetValueW(root, path, kAutostartValue, RRF_RT_REG_BINARY, nullptr, blob.data(), &size)
        != ERROR_SUCCESS)
    {
        blob.clear();
        return false;
    }
    blob.resize(size);
    return true;
}

bool AutostartEnabledKey(_In_ HKEY root, _In_ const wchar_t* runPath,
                         _In_ const wchar_t* approvedPath) noexcept
{
    // The Run value is the actual autostart entry; StartupApproved only records
    // whether Task Manager enabled or disabled it.
    DWORD bytes = 0;
    const bool runPresent = RegGetValueW(root, runPath, kAutostartValue, RRF_RT_ANY,
                                         nullptr, nullptr, &bytes) == ERROR_SUCCESS;

    std::vector<BYTE> approved;
    const bool approvedPresent = ReadApproved(root, approvedPath, approved);
    return AutostartEnabledDecision(runPresent, approvedPresent ? approved.data() : nullptr,
                                    static_cast<DWORD>(approved.size()));
}

// Turns autostart on without discarding what the user may have appended to the
// Run value.
bool EnableAutostartKey(_In_ HKEY root, _In_ const wchar_t* runPath,
                        _In_ const wchar_t* approvedPath)
{
    std::wstring path;
    if (!ModulePath(path))
        return false;

    // The canonical shape is a quoted path; a value already in that shape keeps
    // its arguments. Anything else is replaced, because the user asked for this
    // entry to be (re)created.
    std::wstring command = L"\"" + path + L"\"";
    std::wstring stored;
    if (ReadString(root, runPath, kAutostartValue, stored))
    {
        std::wstring exe;
        std::wstring rest;
        if (SplitCommand(stored, exe, rest))
            command = L"\"" + path + L"\"" + rest;
    }

    // StartupApproved is written first: when the Run write then fails, the entry
    // is simply absent and reads as disabled, instead of a working entry being
    // deleted by a cleanup path.
    BYTE approved[kApprovedSize]{};
    ApprovedBlob(approved, kApprovedEnabled);
    if (!WriteBinary(root, approvedPath, kAutostartValue, approved, kApprovedSize))
        return false;

    return WriteString(root, runPath, kAutostartValue, command);
}

bool DisableAutostartKey(_In_ HKEY root, _In_ const wchar_t* runPath,
                         _In_ const wchar_t* approvedPath) noexcept
{
    BYTE approved[kApprovedSize]{};
    ApprovedBlob(approved, kApprovedDisabled);
    if (!WriteBinary(root, approvedPath, kAutostartValue, approved, kApprovedSize))
    {
        // Without the blob Task Manager would keep showing the entry as enabled,
        // so the Run value itself has to go.
        DeleteValue(root, runPath, kAutostartValue);
        return false;
    }
    return true;
}

bool DetectFirstRunKey(_In_ HKEY root, _In_ const wchar_t* path) noexcept
{
    HKEY handle = nullptr;
    const LSTATUS status = RegOpenKeyExW(root, path, 0, KEY_QUERY_VALUE, &handle);
    if (status == ERROR_SUCCESS)
    {
        RegCloseKey(handle);
        return false;
    }

    // Only a missing key means the first launch; an unreadable one does not.
    if (status != ERROR_FILE_NOT_FOUND)
        return false;

    // Create the key immediately so the next launch is no longer the first one. A
    // failed creation must not report a first run: that would repeat the
    // autostart setup and the balloon on every launch.
    Key created;
    return created.Create(root, path);
}

} // namespace

Settings::Data Settings::Load() noexcept
{
    return LoadKey(HKEY_CURRENT_USER, kKeyPath);
}

#ifdef BONGOCAT_TESTING
Settings::Data Settings::LoadFromKey(HKEY root, const wchar_t* path) noexcept
{
    if (root == nullptr || path == nullptr)
        return Settings::Data{};
    return LoadKey(root, path);
}
#endif

bool Settings::DetectFirstRun() noexcept
{
    return DetectFirstRunKey(HKEY_CURRENT_USER, kKeyPath);
}

#ifdef BONGOCAT_TESTING
bool Settings::DetectFirstRunIn(HKEY root, const wchar_t* path) noexcept
{
    if (root == nullptr || path == nullptr)
        return false;
    return DetectFirstRunKey(root, path);
}
#endif

void Settings::SaveSkin(_In_ int skin) noexcept
{
    WriteDword(kValueSkin, static_cast<DWORD>(skin));
}

void Settings::SaveCounter(_In_ unsigned int clicks) noexcept
{
    WriteDword(kValueClicks, static_cast<DWORD>(clicks));
}

void Settings::SavePosition(_In_ POINT pos) noexcept
{
    Key key;
    if (!key.Create(kKeyPath))
        return;

    BYTE data[kPosSize]{};
    PackPosition(pos, data);
    RegSetValueExW(key.handle, kValuePos, 0, REG_BINARY, data, kPosSize);
}

bool Settings::AutostartEnabled() noexcept
{
    return AutostartEnabledKey(HKEY_CURRENT_USER, kRunKeyPath, kApprovedKeyPath);
}

#ifdef BONGOCAT_TESTING
bool Settings::AutostartEnabledIn(HKEY root, const wchar_t* runPath,
                                  const wchar_t* approvedPath) noexcept
{
    if (root == nullptr || runPath == nullptr || approvedPath == nullptr)
        return false;
    return AutostartEnabledKey(root, runPath, approvedPath);
}
#endif

bool Settings::EnableAutostart()
{
    return EnableAutostartKey(HKEY_CURRENT_USER, kRunKeyPath, kApprovedKeyPath);
}

#ifdef BONGOCAT_TESTING
bool Settings::EnableAutostartIn(HKEY root, const wchar_t* runPath,
                                 const wchar_t* approvedPath)
{
    if (root == nullptr || runPath == nullptr || approvedPath == nullptr)
        return false;
    return EnableAutostartKey(root, runPath, approvedPath);
}
#endif

void Settings::RefreshAutostartPath() noexcept
{
    std::wstring path;
    if (!ModulePath(path))
        return;

    // A build started from anywhere but the installer's folder keeps its hands
    // off the entry, so a Debug or source copy cannot take autostart away from
    // the installation. A missing value means this copy was never installed.
    std::wstring installFolder;
    if (!ReadString(HKEY_LOCAL_MACHINE, kKeyPath, kInstallLocation, installFolder))
        return;

    std::wstring stored;
    if (!ReadString(HKEY_CURRENT_USER, kRunKeyPath, kAutostartValue, stored))
        return;

    std::wstring command;
    if (!UpdatedCommand(stored, path, installFolder, command))
        return;

    // Only the stale executable is replaced. StartupApproved holds the
    // enabled/disabled decision and is deliberately left alone, so a disabled
    // entry stays disabled.
    WriteString(HKEY_CURRENT_USER, kRunKeyPath, kAutostartValue, command);
}

#ifdef BONGOCAT_TESTING
bool Settings::RefreshedCommand(const std::wstring& stored, const std::wstring& module,
                                const std::wstring& installFolder,
                                std::wstring& command) noexcept
{
    return UpdatedCommand(stored, module, installFolder, command);
}

bool Settings::AutostartEnabledFrom(bool runPresent, const BYTE* approved, DWORD size) noexcept
{
    return AutostartEnabledDecision(runPresent, approved, size);
}
#endif

bool Settings::DisableAutostart() noexcept
{
    return DisableAutostartKey(HKEY_CURRENT_USER, kRunKeyPath, kApprovedKeyPath);
}

#ifdef BONGOCAT_TESTING
bool Settings::DisableAutostartIn(HKEY root, const wchar_t* runPath,
                                  const wchar_t* approvedPath) noexcept
{
    if (root == nullptr || runPath == nullptr || approvedPath == nullptr)
        return false;
    return DisableAutostartKey(root, runPath, approvedPath);
}
#endif
