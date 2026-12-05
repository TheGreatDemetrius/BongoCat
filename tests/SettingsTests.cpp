#include "pch.h"

#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>

#include "core/Skins.h"
#include "platform/Settings.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

std::wstring NewKeyPath()
{
    static unsigned int counter = 0;
    wchar_t path[128]{};
    swprintf_s(path, L"Software\\BongoCat.Tests\\%lu.%u",
               static_cast<unsigned long>(GetCurrentProcessId()), counter++);
    return path;
}

// A throwaway HKCU key that is deleted when the test ends, even on failure.
struct TempKey
{
    std::wstring path;
    bool created = false;

    explicit TempKey(bool create = true) : path(NewKeyPath())
    {
        if (create)
            Create();
        else
            RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
    }

    ~TempKey()
    {
        RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
        // The empty parent would otherwise stay behind after every test run; the
        // delete fails harmlessly while another key still uses it.
        RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\BongoCat.Tests");
    }

    TempKey(const TempKey&) = delete;
    TempKey& operator=(const TempKey&) = delete;

    bool Create()
    {
        HKEY key = nullptr;
        const LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr,
                                               REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS,
                                               nullptr, &key, nullptr);
        if (status != ERROR_SUCCESS)
            return false;
        RegCloseKey(key);
        created = true;
        return true;
    }

    bool WriteDword(const wchar_t* name, DWORD value)
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return false;
        const LSTATUS status = RegSetValueExW(key, name, 0, REG_DWORD,
                                              reinterpret_cast<const BYTE*>(&value), sizeof(value));
        RegCloseKey(key);
        return status == ERROR_SUCCESS;
    }

    bool WriteString(const wchar_t* name, const wchar_t* value)
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return false;
        const DWORD bytes = static_cast<DWORD>((std::wcslen(value) + 1) * sizeof(wchar_t));
        const LSTATUS status = RegSetValueExW(key, name, 0, REG_SZ,
                                              reinterpret_cast<const BYTE*>(value), bytes);
        RegCloseKey(key);
        return status == ERROR_SUCCESS;
    }

    bool WriteBinary(const wchar_t* name, const BYTE* data, DWORD size)
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return false;
        const LSTATUS status = RegSetValueExW(key, name, 0, REG_BINARY, data, size);
        RegCloseKey(key);
        return status == ERROR_SUCCESS;
    }

    bool ReadString(const wchar_t* name, std::wstring& value) const
    {
        DWORD size = 0;
        if (RegGetValueW(HKEY_CURRENT_USER, path.c_str(), name, RRF_RT_REG_SZ, nullptr, nullptr,
                         &size) != ERROR_SUCCESS
            || size < sizeof(wchar_t))
            return false;

        value.resize(size / sizeof(wchar_t));
        if (RegGetValueW(HKEY_CURRENT_USER, path.c_str(), name, RRF_RT_REG_SZ, nullptr,
                         value.data(), &size) != ERROR_SUCCESS)
            return false;
        value.resize(std::wcslen(value.c_str()));
        return true;
    }

    bool HasValue(const wchar_t* name) const
    {
        DWORD size = 0;
        return RegGetValueW(HKEY_CURRENT_USER, path.c_str(), name, RRF_RT_ANY, nullptr, nullptr,
                            &size) == ERROR_SUCCESS;
    }
};

Settings::Data LoadFrom(const TempKey& key)
{
    return Settings::LoadFromKey(HKEY_CURRENT_USER, key.path.c_str());
}

// Writes the packed position the same way SavePosition does: two little-endian
// int32 coordinates in one REG_BINARY value.
bool WritePackedPosition(TempKey& key, int x, int y)
{
    BYTE data[2 * sizeof(std::int32_t)]{};
    const std::int32_t xs = x;
    const std::int32_t ys = y;
    std::memcpy(data, &xs, sizeof(xs));
    std::memcpy(data + sizeof(xs), &ys, sizeof(ys));
    return key.WriteBinary(L"WindowPos", data, static_cast<DWORD>(sizeof(data)));
}

} // namespace

TEST_CLASS(SettingsTests)
{
public:
    TEST_METHOD(Load_MissingKeyReturnsDefaults)
    {
        TempKey key(false);
        const Settings::Data data = LoadFrom(key);

        Assert::AreEqual(0, data.skin);
        Assert::AreEqual(0u, data.clicks);
        Assert::IsFalse(data.hasPosition);
        Assert::AreEqual(0L, data.pos.x);
        Assert::AreEqual(0L, data.pos.y);
    }

    TEST_METHOD(Load_EmptyKeyReturnsDefaults)
    {
        TempKey key;
        Assert::IsTrue(key.created);
        const Settings::Data data = LoadFrom(key);

        Assert::AreEqual(0, data.skin);
        Assert::AreEqual(0u, data.clicks);
        Assert::IsFalse(data.hasPosition);
    }

    TEST_METHOD(Load_ReadsStoredValues)
    {
        TempKey key;
        Assert::IsTrue(key.WriteDword(L"ClickCount", 1234));
        Assert::IsTrue(key.WriteDword(L"Skin", 2));
        Assert::IsTrue(WritePackedPosition(key, -100, 200));

        const Settings::Data data = LoadFrom(key);

        Assert::AreEqual(1234u, data.clicks);
        Assert::AreEqual(2, data.skin);
        Assert::IsTrue(data.hasPosition);
        Assert::AreEqual(-100L, data.pos.x);
        Assert::AreEqual(200L, data.pos.y);
    }

    TEST_METHOD(Load_SkinAtThresholdIsAccepted)
    {
        TempKey key;
        Assert::IsTrue(key.WriteDword(L"ClickCount", 50));
        Assert::IsTrue(key.WriteDword(L"Skin", 1));

        Assert::AreEqual(1, LoadFrom(key).skin);
    }

    TEST_METHOD(Load_LockedSkinFallsBackToDefault)
    {
        TempKey key;
        Assert::IsTrue(key.WriteDword(L"ClickCount", 49));
        Assert::IsTrue(key.WriteDword(L"Skin", 1));

        Assert::AreEqual(0, LoadFrom(key).skin);
    }

    TEST_METHOD(Load_OutOfRangeSkinFallsBackToDefault)
    {
        TempKey atCount;
        Assert::IsTrue(atCount.WriteDword(L"ClickCount", 25000));
        Assert::IsTrue(atCount.WriteDword(L"Skin", static_cast<DWORD>(kSkinCount)));
        Assert::AreEqual(0, LoadFrom(atCount).skin);

        TempKey huge;
        Assert::IsTrue(huge.WriteDword(L"ClickCount", 25000));
        Assert::IsTrue(huge.WriteDword(L"Skin", 99));
        Assert::AreEqual(0, LoadFrom(huge).skin);
    }

    TEST_METHOD(Load_WrongValueTypesAreIgnored)
    {
        TempKey key;
        Assert::IsTrue(key.WriteString(L"ClickCount", L"1234"));
        Assert::IsTrue(key.WriteString(L"Skin", L"2"));
        Assert::IsTrue(key.WriteString(L"WindowPos", L"0"));

        const Settings::Data data = LoadFrom(key);

        Assert::AreEqual(0u, data.clicks);
        Assert::AreEqual(0, data.skin);
        Assert::IsFalse(data.hasPosition);
    }

    TEST_METHOD(Load_PackedPositionRoundTrips)
    {
        TempKey key;
        Assert::IsTrue(WritePackedPosition(key, -100, 200));

        const Settings::Data data = LoadFrom(key);

        Assert::IsTrue(data.hasPosition);
        Assert::AreEqual(-100L, data.pos.x);
        Assert::AreEqual(200L, data.pos.y);
    }

    TEST_METHOD(Load_PackedWrongSizeIsIgnored)
    {
        TempKey tooShort;
        const BYTE shortData[4]{};
        Assert::IsTrue(
            tooShort.WriteBinary(L"WindowPos", shortData, static_cast<DWORD>(sizeof(shortData))));
        Assert::IsFalse(LoadFrom(tooShort).hasPosition);

        TempKey tooLong;
        const BYTE longData[9]{};
        Assert::IsTrue(
            tooLong.WriteBinary(L"WindowPos", longData, static_cast<DWORD>(sizeof(longData))));
        Assert::IsFalse(LoadFrom(tooLong).hasPosition);
    }

    TEST_METHOD(Load_PackedWrongTypeIsIgnored)
    {
        TempKey key;
        Assert::IsTrue(key.WriteDword(L"WindowPos", 0));

        Assert::IsFalse(LoadFrom(key).hasPosition);
    }

    TEST_METHOD(Load_ClicksWithoutSkinUsesDefaultSkin)
    {
        TempKey key;
        Assert::IsTrue(key.WriteDword(L"ClickCount", 25000));

        const Settings::Data data = LoadFrom(key);

        Assert::AreEqual(25000u, data.clicks);
        Assert::AreEqual(0, data.skin);
    }

    TEST_METHOD(RefreshedCommand_LeavesValueThatPointsHere)
    {
        std::wstring command;
        const bool changed = Settings::RefreshedCommand(
            L"\"C:\\Apps\\BongoCat.exe\" --silent", L"C:\\Apps\\BongoCat.exe", L"C:\\Apps",
            command);

        // Arguments are not a reason to rewrite the value.
        Assert::IsFalse(changed);
    }

    TEST_METHOD(RefreshedCommand_KeepsArgumentsWhenTheExeMoved)
    {
        std::wstring command;
        const bool changed = Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\" --silent", L"C:\\New\\BongoCat.exe", L"C:\\New",
            command);

        Assert::IsTrue(changed);
        Assert::AreEqual(std::wstring(L"\"C:\\New\\BongoCat.exe\" --silent"), command);
    }

    TEST_METHOD(RefreshedCommand_QuotesTheNewPathWithoutArguments)
    {
        std::wstring command;
        const bool changed = Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\"", L"C:\\New\\BongoCat.exe", L"C:\\New", command);

        Assert::IsTrue(changed);
        Assert::AreEqual(std::wstring(L"\"C:\\New\\BongoCat.exe\""), command);
    }

    TEST_METHOD(RefreshedCommand_IgnoresValuesWithoutAQuotedPath)
    {
        const wchar_t* module = L"C:\\New\\BongoCat.exe";
        std::wstring command;

        // BongoCat writes "path" [arguments]; a value in any other shape belongs
        // to the user or another tool and must never be rewritten.
        Assert::IsFalse(Settings::RefreshedCommand(L"", module, L"C:\\New", command));
        Assert::IsFalse(Settings::RefreshedCommand(L"\"unterminated", module, L"C:\\New", command));
        Assert::IsFalse(Settings::RefreshedCommand(L"\"\"", module, L"C:\\New", command));
        Assert::IsFalse(Settings::RefreshedCommand(L" --flag", module, L"C:\\New", command));
        Assert::IsFalse(Settings::RefreshedCommand(
            L"C:\\Old\\BongoCat.exe", module, L"C:\\New", command));
        Assert::IsFalse(Settings::RefreshedCommand(
            L"C:\\Old\\BongoCat.exe --flag", module, L"C:\\New", command));
    }

    TEST_METHOD(RefreshedCommand_ComparesTheExeCaseInsensitively)
    {
        std::wstring command;
        const bool changed = Settings::RefreshedCommand(
            L"\"c:\\apps\\bongocat.exe\" --flag", L"C:\\Apps\\BongoCat.exe", L"C:\\Apps",
            command);

        // Windows paths are case-insensitive, so this is the same file.
        Assert::IsFalse(changed);
    }

    TEST_METHOD(RefreshedCommand_LeavesTheEntryToTheInstallation)
    {
        std::wstring command;

        // A Debug or source build must not take autostart from the installation.
        Assert::IsFalse(Settings::RefreshedCommand(
            L"\"C:\\Program Files\\BongoCat\\BongoCat.exe\"", L"C:\\Build\\Debug\\BongoCat.exe",
            L"C:\\Program Files\\BongoCat", command));

        // A folder that is only a name prefix of the running one is not it.
        Assert::IsFalse(Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\"", L"C:\\Program Files\\BongoCatOld\\BongoCat.exe",
            L"C:\\Program Files\\BongoCat", command));

        // No recorded folder: this copy was never installed.
        Assert::IsFalse(Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\"", L"C:\\Apps\\BongoCat.exe", L"", command));
    }

    TEST_METHOD(RefreshedCommand_MatchesTheInstallFolderIgnoringCaseAndSlash)
    {
        std::wstring command;
        const wchar_t* module = L"C:\\Program Files\\BongoCat\\BongoCat.exe";
        const std::wstring expected = L"\"C:\\Program Files\\BongoCat\\BongoCat.exe\"";

        // $INSTDIR carries no trailing separator, but a hand-written value may,
        // and Windows paths are case-insensitive.
        Assert::IsTrue(Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\"", module, L"c:\\program files\\bongocat", command));
        Assert::AreEqual(expected, command);

        Assert::IsTrue(Settings::RefreshedCommand(
            L"\"C:\\Old\\BongoCat.exe\"", module, L"C:\\Program Files\\BongoCat\\", command));
        Assert::AreEqual(expected, command);
    }

    TEST_METHOD(AutostartEnabledFrom_RunWithoutApprovedIsEnabled)
    {
        Assert::IsTrue(Settings::AutostartEnabledFrom(true, nullptr, 0));
    }

    TEST_METHOD(AutostartEnabledFrom_EnabledBlobKeepsRunEnabled)
    {
        const BYTE approved[] = {0x02, 0x00, 0x00};

        Assert::IsTrue(Settings::AutostartEnabledFrom(
            true, approved, static_cast<DWORD>(sizeof(approved))));
    }

    TEST_METHOD(AutostartEnabledFrom_DisabledBlobOverridesRun)
    {
        const BYTE disabled[] = {0x03, 0x00};
        const BYTE odd[] = {0x01};
        const BYTE allBits[] = {0xFF};

        Assert::IsFalse(Settings::AutostartEnabledFrom(
            true, disabled, static_cast<DWORD>(sizeof(disabled))));
        Assert::IsFalse(Settings::AutostartEnabledFrom(
            true, odd, static_cast<DWORD>(sizeof(odd))));
        Assert::IsFalse(Settings::AutostartEnabledFrom(
            true, allBits, static_cast<DWORD>(sizeof(allBits))));
    }

    TEST_METHOD(AutostartEnabledFrom_EnabledBlobDoesNotResurrectMissingRun)
    {
        const BYTE enabled[] = {0x02};

        Assert::IsFalse(Settings::AutostartEnabledFrom(
            false, enabled, static_cast<DWORD>(sizeof(enabled))));
    }

    TEST_METHOD(AutostartEnabledFrom_MissingRunAndBlobIsDisabled)
    {
        Assert::IsFalse(Settings::AutostartEnabledFrom(false, nullptr, 0));
    }

    TEST_METHOD(AutostartEnabledFrom_EmptyBlobIsTreatedAsMissing)
    {
        const BYTE disabled[] = {0x03};

        Assert::IsTrue(Settings::AutostartEnabledFrom(true, disabled, 0));
        Assert::IsTrue(Settings::AutostartEnabledFrom(true, nullptr, 1));
    }

    TEST_METHOD(AutostartEnabledFrom_AcceptsLongerBlob)
    {
        BYTE approved[16]{};
        approved[0] = 0x03;

        Assert::IsFalse(Settings::AutostartEnabledFrom(
            true, approved, static_cast<DWORD>(sizeof(approved))));
    }

    TEST_METHOD(FirstRun_MissingKeyIsFirstRunOnce)
    {
        TempKey key(false);
        Assert::IsTrue(Settings::DetectFirstRunIn(HKEY_CURRENT_USER, key.path.c_str()));

        // The key is created right away, so the next launch is not the first one.
        Assert::IsFalse(Settings::DetectFirstRunIn(HKEY_CURRENT_USER, key.path.c_str()));
    }

    TEST_METHOD(FirstRun_ExistingKeyIsNotFirstRun)
    {
        TempKey key;
        Assert::IsFalse(Settings::DetectFirstRunIn(HKEY_CURRENT_USER, key.path.c_str()));
    }

    TEST_METHOD(AutostartIn_LongerBlobIsStillRead)
    {
        // Windows may store a blob that is not the usual 12 bytes. Reading into a
        // fixed buffer would fail with ERROR_MORE_DATA and this disabled entry
        // would look enabled.
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Apps\\BongoCat.exe\""));
        BYTE blob[16]{};
        blob[0] = 0x03;
        Assert::IsTrue(approved.WriteBinary(L"BongoCat", blob, static_cast<DWORD>(sizeof(blob))));

        Assert::IsFalse(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                    approved.path.c_str()));
    }

    TEST_METHOD(AutostartIn_EnabledBlobWithRunIsEnabled)
    {
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Apps\\BongoCat.exe\""));
        const BYTE blob[] = {0x02, 0x00, 0x00};
        Assert::IsTrue(approved.WriteBinary(L"BongoCat", blob, static_cast<DWORD>(sizeof(blob))));

        Assert::IsTrue(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                   approved.path.c_str()));
    }

    TEST_METHOD(AutostartIn_MissingBlobLeavesTheRunValueToDecide)
    {
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Apps\\BongoCat.exe\""));
        Assert::IsTrue(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                   approved.path.c_str()));

        TempKey empty;
        Assert::IsFalse(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, empty.path.c_str(),
                                                    approved.path.c_str()));
    }

    TEST_METHOD(EnableAutostartIn_PreservesAppendedArguments)
    {
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Old\\BongoCat.exe\" --silent"));

        Assert::IsTrue(
            Settings::EnableAutostartIn(HKEY_CURRENT_USER, run.path.c_str(), approved.path.c_str()));

        std::wstring value;
        Assert::IsTrue(run.ReadString(L"BongoCat", value));
        Assert::AreEqual(std::wstring(L"\""), value.substr(0, 1));
        const size_t close = value.find(L'"', 1);
        Assert::IsTrue(close > 1);
        // Only the executable is replaced: the arguments after it survive.
        Assert::AreEqual(std::wstring(L" --silent"), value.substr(close + 1));

        // The entry is enabled again, so the menu shows it as on.
        Assert::IsTrue(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                   approved.path.c_str()));
    }

    TEST_METHOD(EnableAutostartIn_ReplacesAValueItCannotParse)
    {
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"C:\\Old\\BongoCat.exe --flag"));

        Assert::IsTrue(
            Settings::EnableAutostartIn(HKEY_CURRENT_USER, run.path.c_str(), approved.path.c_str()));

        std::wstring value;
        Assert::IsTrue(run.ReadString(L"BongoCat", value));
        // The user asked for the entry to be recreated, so the canonical quoting
        // wins over a value in another shape.
        Assert::AreEqual(std::wstring(L"\""), value.substr(0, 1));
        Assert::AreEqual(std::wstring(L"\""), value.substr(value.size() - 1));
        Assert::IsTrue(value.find(L"--flag") == std::wstring::npos);
    }

    TEST_METHOD(EnableAutostartIn_FailedApprovedWriteKeepsTheRunValue)
    {
        TempKey run;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Sentinel\\BongoCat.exe\" --keep"));

        // A 300-character component cannot be created, so writing the blob fails.
        // The Run value is the entry that existed, so it must not be touched.
        const std::wstring blocked =
            run.path + L"\\Blocked\\" + std::wstring(300, L'a');

        Assert::IsFalse(
            Settings::EnableAutostartIn(HKEY_CURRENT_USER, run.path.c_str(), blocked.c_str()));

        std::wstring value;
        Assert::IsTrue(run.ReadString(L"BongoCat", value));
        Assert::AreEqual(std::wstring(L"\"C:\\Sentinel\\BongoCat.exe\" --keep"), value);
    }

    TEST_METHOD(DisableAutostartIn_KeepsTheRunValueAndMarksItDisabled)
    {
        TempKey run;
        TempKey approved;
        Assert::IsTrue(run.WriteString(L"BongoCat", L"\"C:\\Apps\\BongoCat.exe\""));

        Assert::IsTrue(Settings::DisableAutostartIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                   approved.path.c_str()));

        // Task Manager still lists the entry, but as disabled.
        Assert::IsTrue(run.HasValue(L"BongoCat"));
        Assert::IsFalse(Settings::AutostartEnabledIn(HKEY_CURRENT_USER, run.path.c_str(),
                                                    approved.path.c_str()));
    }
};

} // namespace BongoCatUnitTest
