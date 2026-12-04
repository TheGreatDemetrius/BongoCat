#include "pch.h"

#include "core/Timing.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(TimingTests)
{
public:
    TEST_METHOD(CoalesceDelay_RunsOnceTheIntervalHasPassed)
    {
        Assert::AreEqual(0u, CoalesceDelay(kFullscreenCheckMinMs, kFullscreenCheckMinMs));
        Assert::AreEqual(0u, CoalesceDelay(kFullscreenCheckMinMs + 1, kFullscreenCheckMinMs));
        // The first request of a process has no previous check to compare with,
        // so the elapsed time is already far beyond the interval.
        Assert::AreEqual(0u, CoalesceDelay(60000, kFullscreenCheckMinMs));
    }

    TEST_METHOD(CoalesceDelay_WaitsForTheRestOfTheInterval)
    {
        Assert::AreEqual(kFullscreenCheckMinMs, CoalesceDelay(0, kFullscreenCheckMinMs));
        Assert::AreEqual(kFullscreenCheckMinMs - 1, CoalesceDelay(1, kFullscreenCheckMinMs));
        // Half of the interval has passed, so only the other half is left.
        Assert::AreEqual(kFullscreenCheckMinMs / 2,
                         CoalesceDelay(kFullscreenCheckMinMs / 2, kFullscreenCheckMinMs));
    }

    TEST_METHOD(CoalesceDelay_NeverWraps)
    {
        // GetTickCount64 does not wrap in a session, but the subtraction in
        // RequestCheck must still never turn a huge elapsed value into a delay.
        const ULONGLONG elapsed = static_cast<ULONGLONG>(-1);
        Assert::AreEqual(0u, CoalesceDelay(elapsed, kFullscreenCheckMinMs));
    }
};

} // namespace BongoCatUnitTest
