#include "pch.h"

#include "core/Text.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(TextTests)
{
public:
    TEST_METHOD(Count_ReplacesThePlaceholder)
    {
        Assert::AreEqual(std::wstring(L"Total clicks: 42"),
                         Text::Count(L"Total clicks: %u", 42));
        Assert::AreEqual(std::wstring(L"0"), Text::Count(L"%u", 0));
        Assert::AreEqual(std::wstring(L"4294967295"), Text::Count(L"%u", 4294967295u));
    }

    TEST_METHOD(Count_KeepsTextWithoutPlaceholder)
    {
        Assert::AreEqual(std::wstring(L"No placeholder here"),
                         Text::Count(L"No placeholder here", 7));
        Assert::AreEqual(std::wstring(), Text::Count(std::wstring(), 7));
    }

    TEST_METHOD(Count_CollapsesEscapedPercent)
    {
        Assert::AreEqual(std::wstring(L"100% of 5"), Text::Count(L"100%% of %u", 5));
    }

    TEST_METHOD(Count_LeavesOtherSpecifiersAlone)
    {
        // A damaged translation must never become a printf format; only the
        // first placeholder is filled.
        Assert::AreEqual(std::wstring(L"%s 9 %u"), Text::Count(L"%s %u %u", 9));
        Assert::AreEqual(std::wstring(L"%"), Text::Count(L"%", 1));
    }
};

} // namespace BongoCatUnitTest
