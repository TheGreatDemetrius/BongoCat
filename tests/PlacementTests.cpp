#include "pch.h"

#include "core/AppState.h"
#include "core/Metrics.h"
#include "platform/Placement.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

constexpr SIZE kSize{160, 100};
constexpr int kOverlap = 30;
constexpr RECT kWork{0, 0, 1920, 1040};
constexpr RECT kMonitor{0, 0, 1920, 1080};

} // namespace

TEST_CLASS(PlacementTests)
{
public:
    TEST_METHOD(WindowSize_UsesDecodedFrames)
    {
        AppState state;
        state.dpi = 120;
        state.frames.width = 300;
        state.frames.height = 200;

        const SIZE size = Placement::WindowSize(state);

        Assert::AreEqual(300, static_cast<int>(size.cx));
        Assert::AreEqual(200, static_cast<int>(size.cy));
    }

    TEST_METHOD(WindowSize_FallsBackToDpiFormula)
    {
        AppState state;
        state.dpi = 120;

        const SIZE size = Placement::WindowSize(state);

        Assert::AreEqual(FrameWidth(state.dpi), static_cast<int>(size.cx));
        Assert::AreEqual(FrameHeight(state.dpi), static_cast<int>(size.cy));
    }

    TEST_METHOD(WindowSize_IgnoresPartiallyDecodedFrames)
    {
        AppState state;
        state.dpi = 120;

        state.frames.width = 300;
        state.frames.height = 0;
        SIZE size = Placement::WindowSize(state);
        Assert::AreEqual(FrameWidth(state.dpi), static_cast<int>(size.cx));
        Assert::AreEqual(FrameHeight(state.dpi), static_cast<int>(size.cy));

        state.frames.width = 0;
        state.frames.height = 200;
        size = Placement::WindowSize(state);
        Assert::AreEqual(FrameWidth(state.dpi), static_cast<int>(size.cx));
        Assert::AreEqual(FrameHeight(state.dpi), static_cast<int>(size.cy));
    }

    TEST_METHOD(WindowSize_ScalesWithDpi)
    {
        AppState state;
        state.dpi = 192;

        const SIZE size = Placement::WindowSize(state);

        Assert::AreEqual(FrameWidth(192), static_cast<int>(size.cx));
        Assert::AreEqual(FrameHeight(192), static_cast<int>(size.cy));
        Assert::IsTrue(size.cx > FrameWidth(96));
        Assert::IsTrue(size.cy > FrameHeight(96));
    }

    TEST_METHOD(Clamp_KeepsPositionInsideWorkArea)
    {
        POINT pos{100, 100};

        Assert::IsFalse(Placement::Clamp(pos, kSize, kOverlap, kWork, kMonitor));
        Assert::AreEqual(100, static_cast<int>(pos.x));
        Assert::AreEqual(100, static_cast<int>(pos.y));
    }

    TEST_METHOD(Clamp_MovesLeftAndTopInside)
    {
        POINT pos{-50, -40};

        Assert::IsTrue(Placement::Clamp(pos, kSize, kOverlap, kWork, kMonitor));
        Assert::AreEqual(0, static_cast<int>(pos.x));
        Assert::AreEqual(0, static_cast<int>(pos.y));
    }

    TEST_METHOD(Clamp_MovesRightAndBottomInside)
    {
        POINT pos{1900, 1000};

        Assert::IsTrue(Placement::Clamp(pos, kSize, kOverlap, kWork, kMonitor));
        Assert::AreEqual(static_cast<int>(kWork.right - kSize.cx), static_cast<int>(pos.x));
        // The visible bottom stops at the work area, not at the monitor edge.
        Assert::AreEqual(static_cast<int>(kWork.bottom - kSize.cy + kOverlap),
                         static_cast<int>(pos.y));
    }

    TEST_METHOD(Clamp_AllowsTransparentStripOverTaskbar)
    {
        POINT inside{100, 960};
        // visible.bottom = 960 + 100 - 30 = 1030, inside the 1040 work area.
        Assert::IsFalse(Placement::Clamp(inside, kSize, kOverlap, kWork, kMonitor));
        Assert::AreEqual(960, static_cast<int>(inside.y));

        POINT over{100, 971};
        // visible.bottom = 1041, so the window moves up by one pixel.
        Assert::IsTrue(Placement::Clamp(over, kSize, kOverlap, kWork, kMonitor));
        Assert::AreEqual(static_cast<int>(kWork.bottom - kSize.cy + kOverlap),
                         static_cast<int>(over.y));
    }

    TEST_METHOD(Clamp_RespectsMonitorBottomWithVerticalTaskbar)
    {
        const RECT fullWork{0, 0, 1920, 1080};
        POINT pos{100, 1081};

        Assert::IsTrue(Placement::Clamp(pos, kSize, kOverlap, fullWork, kMonitor));
        Assert::AreEqual(100, static_cast<int>(pos.x));
        // The work area would allow 1010, but the monitor edge wins at 980.
        Assert::AreEqual(static_cast<int>(kMonitor.bottom - kSize.cy), static_cast<int>(pos.y));
    }

    TEST_METHOD(Clamp_HandlesWorkAreaSmallerThanWindow)
    {
        const RECT tinyWork{0, 0, 100, 50};
        const RECT tinyMonitor{0, 0, 100, 50};

        POINT pos{10, 10};
        Assert::IsTrue(Placement::Clamp(pos, kSize, kOverlap, tinyWork, tinyMonitor));
        Assert::AreEqual(0, static_cast<int>(pos.x));
        Assert::AreEqual(0, static_cast<int>(pos.y));

        // A window that cannot fit is left where it is.
        POINT origin{0, 0};
        Assert::IsFalse(Placement::Clamp(origin, kSize, kOverlap, tinyWork, tinyMonitor));
    }

    TEST_METHOD(Clamp_HandlesNegativeMonitorCoordinates)
    {
        const RECT work{-1920, 0, 0, 1040};
        const RECT monitor{-1920, 0, 0, 1080};
        POINT pos{-2000, 100};

        Assert::IsTrue(Placement::Clamp(pos, kSize, kOverlap, work, monitor));
        Assert::AreEqual(static_cast<int>(work.left), static_cast<int>(pos.x));
        Assert::AreEqual(100, static_cast<int>(pos.y));
    }

    TEST_METHOD(Clamp_TreatsExactEdgesAsInside)
    {
        POINT right{1760, 940};
        // visible.right = 1920, exactly the work area's right edge.
        Assert::IsFalse(Placement::Clamp(right, kSize, kOverlap, kWork, kMonitor));

        POINT bottom{100, 970};
        // visible.bottom = 1040, exactly the work area's bottom edge.
        Assert::IsFalse(Placement::Clamp(bottom, kSize, kOverlap, kWork, kMonitor));
    }

    TEST_METHOD(AdoptSuggested_MovesTheWindowButKeepsTheWish)
    {
        AppState state;
        state.pos = POINT{100, 100};
        state.desiredPos = POINT{1600, 900};

        // Windows moved the cat itself, for example after a monitor went away.
        Placement::AdoptSuggested(state, POINT{40, 40});

        Assert::AreEqual(40, static_cast<int>(state.pos.x));
        Assert::AreEqual(40, static_cast<int>(state.pos.y));
        Assert::AreEqual(1600, static_cast<int>(state.desiredPos.x));
        Assert::AreEqual(900, static_cast<int>(state.desiredPos.y));
    }

    TEST_METHOD(AdoptSuggested_KeepsTheWishForAnArmedClick)
    {
        AppState state;
        state.pos = POINT{100, 100};
        state.desiredPos = POINT{1600, 900};
        // The button is down but the window has not been dragged yet.
        state.dragArmed = true;

        Placement::AdoptSuggested(state, POINT{40, 40});

        Assert::AreEqual(40, static_cast<int>(state.pos.x));
        Assert::AreEqual(1600, static_cast<int>(state.desiredPos.x));
    }

    TEST_METHOD(AdoptSuggested_FollowsARunningDrag)
    {
        AppState state;
        state.pos = POINT{100, 100};
        state.desiredPos = POINT{100, 100};
        state.dragArmed = true;
        state.dragging = true;

        Placement::AdoptSuggested(state, POINT{-1920, 120});

        Assert::AreEqual(-1920, static_cast<int>(state.pos.x));
        Assert::AreEqual(120, static_cast<int>(state.pos.y));
        Assert::AreEqual(-1920, static_cast<int>(state.desiredPos.x));
        Assert::AreEqual(120, static_cast<int>(state.desiredPos.y));
    }
};

} // namespace BongoCatUnitTest
