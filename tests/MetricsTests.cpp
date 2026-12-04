#include "pch.h"

#include "core/Metrics.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(MetricsTests)
{
public:
    TEST_METHOD(ScaleForDpi_BaseDpiIsIdentity)
    {
        Assert::AreEqual(160, ScaleForDpi(160, kBaseDpi));
        Assert::AreEqual(100, ScaleForDpi(100, kBaseDpi));
        Assert::AreEqual(0, ScaleForDpi(0, kBaseDpi));
        Assert::AreEqual(-30, ScaleForDpi(-30, kBaseDpi));
    }

    TEST_METHOD(ScaleForDpi_ScalesCommonDpis)
    {
        Assert::AreEqual(200, ScaleForDpi(160, 120));
        Assert::AreEqual(240, ScaleForDpi(160, 144));
        Assert::AreEqual(320, ScaleForDpi(160, 192));
    }

    TEST_METHOD(FrameMetrics_KnownValues)
    {
        Assert::AreEqual(160, FrameWidth(96));
        Assert::AreEqual(100, FrameHeight(96));
        Assert::AreEqual(30, TaskbarOverlap(96));

        Assert::AreEqual(200, FrameWidth(120));
        Assert::AreEqual(125, FrameHeight(120));
        Assert::AreEqual(38, TaskbarOverlap(120));

        Assert::AreEqual(240, FrameWidth(144));
        Assert::AreEqual(150, FrameHeight(144));
        Assert::AreEqual(45, TaskbarOverlap(144));

        Assert::AreEqual(320, FrameWidth(192));
        Assert::AreEqual(200, FrameHeight(192));
        Assert::AreEqual(60, TaskbarOverlap(192));
    }

    TEST_METHOD(FrameMetrics_UseOneFormula)
    {
        const int dpis[] = {96, 120, 144, 168, 192};
        for (const int dpi : dpis)
        {
            Assert::AreEqual(ScaleForDpi(kFrameWidthAt96, dpi), FrameWidth(dpi));
            Assert::AreEqual(ScaleForDpi(kFrameHeightAt96, dpi), FrameHeight(dpi));
            Assert::AreEqual(ScaleForDpi(kTaskbarOverlapAt96, dpi), TaskbarOverlap(dpi));
        }
    }

    TEST_METHOD(FrameMetrics_AreMonotonic)
    {
        Assert::IsTrue(FrameWidth(96) < FrameWidth(120));
        Assert::IsTrue(FrameWidth(120) < FrameWidth(144));
        Assert::IsTrue(FrameWidth(144) < FrameWidth(192));

        Assert::IsTrue(FrameHeight(96) < FrameHeight(120));
        Assert::IsTrue(FrameHeight(120) < FrameHeight(144));
        Assert::IsTrue(FrameHeight(144) < FrameHeight(192));
    }

    TEST_METHOD(TaskbarOverlap_LeavesVisiblePixels)
    {
        const int dpis[] = {96, 120, 144, 168, 192};
        for (const int dpi : dpis)
        {
            Assert::IsTrue(TaskbarOverlap(dpi) > 0);
            Assert::IsTrue(TaskbarOverlap(dpi) < FrameHeight(dpi));
        }
    }
};

} // namespace BongoCatUnitTest
