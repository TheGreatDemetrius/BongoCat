#include "pch.h"

#include "core/Skins.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(SkinsTests)
{
public:
    TEST_METHOD(SkinThresholds_AreStrictlyIncreasing)
    {
        Assert::AreEqual(0u, kSkins[0].threshold);

        for (int skin = 1; skin < kSkinCount; ++skin)
        {
            Assert::IsTrue(kSkins[skin - 1].threshold < kSkins[skin].threshold);
        }
    }

    TEST_METHOD(SkinNames_AreNonEmpty)
    {
        for (const SkinInfo& skin : kSkins)
        {
            Assert::IsTrue(skin.name != nullptr);
            Assert::IsTrue(skin.name[0] != L'\0');
        }
    }

    TEST_METHOD(FrameResourceId_CoversTheResourceRangeUniquely)
    {
        constexpr int kFirstId = 101;
        constexpr int kLastId = 124;
        bool seen[kLastId - kFirstId + 1]{};

        for (int skin = 0; skin < kSkinCount; ++skin)
        {
            for (int frame = 0; frame < kFrameCount; ++frame)
            {
                const int id = FrameResourceId(skin, frame);
                Assert::IsTrue(id >= kFirstId);
                Assert::IsTrue(id <= kLastId);
                Assert::IsFalse(seen[id - kFirstId]);
                seen[id - kFirstId] = true;
            }
        }

        for (const bool value : seen)
        {
            Assert::IsTrue(value);
        }
    }

    TEST_METHOD(FrameResourceId_MatchesNamedResources)
    {
        Assert::AreEqual(static_cast<int>(IDR_FRAME_MARSHMALLOW_REST), FrameResourceId(0, 0));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_MARSHMALLOW_BLINK), FrameResourceId(0, 3));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_MOCHI_REST), FrameResourceId(1, 0));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_TOFFEE_RIGHT), FrameResourceId(2, 2));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_HONEY_LEFT), FrameResourceId(3, 1));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_LATTE_BLINK), FrameResourceId(4, 3));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_TREACLE_REST), FrameResourceId(5, 0));
        Assert::AreEqual(static_cast<int>(IDR_FRAME_TREACLE_BLINK), FrameResourceId(5, 3));
    }

    TEST_METHOD(CrossedThreshold_RejectsNonIncreasingIntervals)
    {
        Assert::IsFalse(CrossedThreshold(0, 0));
        Assert::IsFalse(CrossedThreshold(50, 50));
        Assert::IsFalse(CrossedThreshold(100, 99));
        Assert::IsFalse(CrossedThreshold(0xFFFFFFFFu, 0));
        Assert::IsFalse(CrossedThreshold(0xFFFFFFFEu, 5));
    }

    TEST_METHOD(CrossedThreshold_DetectsEachThreshold)
    {
        Assert::IsTrue(CrossedThreshold(49, 50));
        Assert::IsTrue(CrossedThreshold(249, 250));
        Assert::IsTrue(CrossedThreshold(999, 1000));
        Assert::IsTrue(CrossedThreshold(4999, 5000));
        Assert::IsTrue(CrossedThreshold(24999, 25000));
    }

    TEST_METHOD(CrossedThreshold_DetectsMultipleThresholds)
    {
        Assert::IsTrue(CrossedThreshold(0, 250));
        Assert::IsTrue(CrossedThreshold(0, 1000));
        Assert::IsTrue(CrossedThreshold(0, 5000));
        Assert::IsTrue(CrossedThreshold(0, 25000));
    }

    TEST_METHOD(CrossedThreshold_IgnoresIntervalsWithoutThreshold)
    {
        Assert::IsFalse(CrossedThreshold(0, 49));
        Assert::IsFalse(CrossedThreshold(50, 249));
        Assert::IsFalse(CrossedThreshold(250, 999));
        Assert::IsFalse(CrossedThreshold(1000, 4999));
        Assert::IsFalse(CrossedThreshold(5000, 24999));
        Assert::IsFalse(CrossedThreshold(25000, 25001));
    }

    TEST_METHOD(CrossedThreshold_IgnoresThresholdAtSeen)
    {
        // The threshold equal to `seen` is not crossed, but a later one still is.
        Assert::IsFalse(CrossedThreshold(50, 249));
        Assert::IsTrue(CrossedThreshold(50, 250));
        Assert::IsFalse(CrossedThreshold(250, 999));
        Assert::IsTrue(CrossedThreshold(250, 1000));
        Assert::IsFalse(CrossedThreshold(1000, 4999));
        Assert::IsTrue(CrossedThreshold(1000, 5000));
    }
};

} // namespace BongoCatUnitTest
