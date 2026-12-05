#include "pch.h"

#include "core/DesktopRules.h"
#include "core/WindowRules.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

constexpr RECT kMonitor{0, 0, 1920, 1080};

// A visible borderless window filling the monitor, as F11 and borderless
// fullscreen report themselves.
WindowRules::WindowProbe FullscreenProbe()
{
    WindowRules::WindowProbe window;
    window.visible = true;
    window.style = WS_POPUP;
    window.windowRect = kMonitor;
    window.visibleFrame = kMonitor;
    return window;
}

void AssertVerdict(WindowRules::WindowVerdict expected, const WindowRules::WindowProbe& window)
{
    Assert::AreEqual(static_cast<int>(expected),
                     static_cast<int>(WindowRules::ClassifyWindow(window, kMonitor)));
}

} // namespace

TEST_CLASS(WindowRulesTests)
{
public:
    TEST_METHOD(Overlay_SkipsClickThroughInactiveAndToolWindows)
    {
        Assert::IsTrue(WindowRules::IsOverlay(WS_EX_TRANSPARENT));
        Assert::IsTrue(WindowRules::IsOverlay(WS_EX_NOACTIVATE));
        Assert::IsTrue(WindowRules::IsOverlay(WS_EX_TOOLWINDOW));
        Assert::IsTrue(WindowRules::IsOverlay(WS_EX_LAYERED | WS_EX_TRANSPARENT));
        Assert::IsTrue(WindowRules::IsOverlay(WS_EX_LAYERED | WS_EX_TOOLWINDOW));
    }

    TEST_METHOD(Overlay_KeepsLayeredAndNormalWindows)
    {
        Assert::IsFalse(WindowRules::IsOverlay(0));
        Assert::IsFalse(WindowRules::IsOverlay(WS_EX_LAYERED));
        Assert::IsFalse(WindowRules::IsOverlay(WS_EX_LAYERED | WS_EX_TOPMOST));
        Assert::IsFalse(WindowRules::IsOverlay(WS_EX_TOPMOST));
        Assert::IsFalse(WindowRules::IsOverlay(WS_EX_APPWINDOW));
    }

    TEST_METHOD(MaximizedWithCaption_OnlyOrdinaryMaximizedWindows)
    {
        Assert::IsTrue(WindowRules::IsMaximizedWithCaption(WS_MAXIMIZE | WS_CAPTION));
        Assert::IsFalse(WindowRules::IsMaximizedWithCaption(WS_MAXIMIZE));
        Assert::IsFalse(WindowRules::IsMaximizedWithCaption(WS_CAPTION));
        Assert::IsFalse(WindowRules::IsMaximizedWithCaption(0));
    }

    TEST_METHOD(FillsRect_AcceptsExactCoverAndRounding)
    {
        const RECT monitor{0, 0, 1920, 1080};
        Assert::IsTrue(WindowRules::FillsRect(monitor, monitor, 0));

        const RECT rounded{-2, -1, 1918, 1079};
        Assert::IsTrue(WindowRules::FillsRect(rounded, monitor, 2));
        Assert::IsFalse(WindowRules::FillsRect(rounded, monitor, 1));
    }

    TEST_METHOD(FillsRect_RejectsSmallerOrOffsetFrames)
    {
        const RECT monitor{0, 0, 1920, 1080};
        Assert::IsFalse(WindowRules::FillsRect(RECT{0, 0, 1919, 1080}, monitor, 0));
        Assert::IsFalse(WindowRules::FillsRect(RECT{0, 0, 1920, 1000}, monitor, 0));
        Assert::IsFalse(WindowRules::FillsRect(RECT{10, 0, 1920, 1080}, monitor, 0));
    }

    TEST_METHOD(IntersectsRect_RequiresSharedArea)
    {
        const RECT monitor{0, 0, 1920, 1080};
        Assert::IsTrue(WindowRules::IntersectsRect(RECT{100, 100, 200, 200}, monitor));
        Assert::IsTrue(WindowRules::IntersectsRect(RECT{-50, -50, 50, 50}, monitor));
        Assert::IsTrue(WindowRules::IntersectsRect(monitor, monitor));

        Assert::IsFalse(WindowRules::IntersectsRect(RECT{1920, 0, 2000, 100}, monitor));
        Assert::IsFalse(WindowRules::IntersectsRect(RECT{0, 1080, 100, 1200}, monitor));
        Assert::IsFalse(WindowRules::IntersectsRect(RECT{-100, -100, 0, 0}, monitor));
    }

    TEST_METHOD(IntersectsRect_MaximizedBorderDoesNotReachTheNeighbourMonitor)
    {
        const RECT left{0, 0, 1920, 1080};
        const RECT right{1920, 0, 3840, 1080};

        // GetWindowRect of a window maximized on the right monitor includes the
        // invisible resize border, which sticks about 8 px into the left one.
        const RECT windowRect{1912, 0, 3848, 1080};
        Assert::IsTrue(WindowRules::IntersectsRect(windowRect, left));

        // DWMWA_EXTENDED_FRAME_BOUNDS drops that border, so the window is not on
        // the left monitor and must not stop the fullscreen scan there.
        const RECT visibleFrame{1920, 0, 3840, 1080};
        Assert::IsFalse(WindowRules::IntersectsRect(visibleFrame, left));
        Assert::IsTrue(WindowRules::IntersectsRect(visibleFrame, right));
    }

    TEST_METHOD(ClassifyWindow_ReportsABorderlessCoverAsFullscreen)
    {
        AssertVerdict(WindowRules::WindowVerdict::Fullscreen, FullscreenProbe());
    }

    TEST_METHOD(ClassifyWindow_AcceptsRoundingWithinTheFrameTolerance)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{-2, -1, 1918, 1079};
        window.visibleFrame = window.windowRect;

        AssertVerdict(WindowRules::WindowVerdict::Fullscreen, window);
    }

    TEST_METHOD(ClassifyWindow_RejectsACoverOutsideTheFrameTolerance)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{0, 0, 1920, 1000};
        window.visibleFrame = window.windowRect;

        AssertVerdict(WindowRules::WindowVerdict::Overlaps, window);
    }

    TEST_METHOD(ClassifyWindow_RejectsAWindowSizedToTheWorkArea)
    {
        // A window sized to the work area never hides the taskbar, so it is not
        // fullscreen even though it looks like one.
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{0, 0, 1920, 1040};
        window.visibleFrame = window.windowRect;

        AssertVerdict(WindowRules::WindowVerdict::Overlaps, window);
    }

    TEST_METHOD(ClassifyWindow_IgnoresTheInvisibleResizeBorder)
    {
        // A maximized window's rough rect sticks out of its own monitor; the
        // visible frame is what counts, which is why the pre-filter is looser.
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{-8, -8, 1928, 1088};
        window.visibleFrame = kMonitor;

        AssertVerdict(WindowRules::WindowVerdict::Fullscreen, window);
    }

    TEST_METHOD(ClassifyWindow_RejectsAMaximizedWindowWithCaption)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.style = WS_MAXIMIZE | WS_CAPTION;

        AssertVerdict(WindowRules::WindowVerdict::Overlaps, window);
    }

    TEST_METHOD(ClassifyWindow_SkipsOverlayHelpers)
    {
        WindowRules::WindowProbe transparent = FullscreenProbe();
        transparent.exStyle = WS_EX_TRANSPARENT;
        AssertVerdict(WindowRules::WindowVerdict::Skip, transparent);

        WindowRules::WindowProbe inactive = FullscreenProbe();
        inactive.exStyle = WS_EX_NOACTIVATE;
        AssertVerdict(WindowRules::WindowVerdict::Skip, inactive);

        WindowRules::WindowProbe tool = FullscreenProbe();
        tool.exStyle = WS_EX_TOOLWINDOW;
        AssertVerdict(WindowRules::WindowVerdict::Skip, tool);
    }

    TEST_METHOD(ClassifyWindow_DetectsALayeredFullscreenApp)
    {
        // WPF, Electron and some video players draw a borderless fullscreen
        // window with WS_EX_LAYERED; that alone must not hide it from the scan.
        WindowRules::WindowProbe window = FullscreenProbe();
        window.exStyle = WS_EX_LAYERED;

        AssertVerdict(WindowRules::WindowVerdict::Fullscreen, window);
    }

    TEST_METHOD(ClassifyWindow_StillSkipsALayeredTransparentOverlay)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT;

        AssertVerdict(WindowRules::WindowVerdict::Skip, window);
    }

    TEST_METHOD(ClassifyWindow_SkipsWindowsTheUserCannotSee)
    {
        WindowRules::WindowProbe hidden = FullscreenProbe();
        hidden.visible = false;
        AssertVerdict(WindowRules::WindowVerdict::Skip, hidden);

        WindowRules::WindowProbe minimized = FullscreenProbe();
        minimized.iconic = true;
        AssertVerdict(WindowRules::WindowVerdict::Skip, minimized);

        WindowRules::WindowProbe shell = FullscreenProbe();
        shell.shell = true;
        AssertVerdict(WindowRules::WindowVerdict::Skip, shell);
    }

    TEST_METHOD(ClassifyWindow_SkipsACloakedWindowInsteadOfStoppingAtIt)
    {
        // A cloaked window is invisible although it covers the monitor and may
        // even be the foreground: skipping it keeps the app underneath in play.
        WindowRules::WindowProbe window = FullscreenProbe();
        window.cloaked = true;

        AssertVerdict(WindowRules::WindowVerdict::Skip, window);
    }

    TEST_METHOD(ClassifyWindow_SkipsAWindowOnAnotherMonitor)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{1920, 0, 3840, 1080};
        window.visibleFrame = window.windowRect;

        AssertVerdict(WindowRules::WindowVerdict::Skip, window);
    }

    TEST_METHOD(ClassifyWindow_ReportsAPartialWindowAsOverlapping)
    {
        WindowRules::WindowProbe window = FullscreenProbe();
        window.windowRect = RECT{100, 100, 900, 700};
        window.visibleFrame = window.windowRect;

        AssertVerdict(WindowRules::WindowVerdict::Overlaps, window);
    }
};

TEST_CLASS(DesktopRulesTests)
{
public:
    TEST_METHOD(NotPresent_OnlyQunsNotPresent)
    {
        Assert::IsTrue(DesktopRules::IsNotPresentState(QUNS_NOT_PRESENT));
        Assert::IsFalse(DesktopRules::IsNotPresentState(QUNS_ACCEPTS_NOTIFICATIONS));
        Assert::IsFalse(DesktopRules::IsNotPresentState(QUNS_BUSY));
    }

    TEST_METHOD(Fullscreen_BusyD3DAndPresentation)
    {
        Assert::IsTrue(DesktopRules::IsFullscreenState(QUNS_BUSY));
        Assert::IsTrue(DesktopRules::IsFullscreenState(QUNS_RUNNING_D3D_FULL_SCREEN));
        Assert::IsTrue(DesktopRules::IsFullscreenState(QUNS_PRESENTATION_MODE));
    }

    TEST_METHOD(Fullscreen_OtherStatesAreNotFullscreen)
    {
        Assert::IsFalse(DesktopRules::IsFullscreenState(QUNS_NOT_PRESENT));
        Assert::IsFalse(DesktopRules::IsFullscreenState(QUNS_ACCEPTS_NOTIFICATIONS));
        Assert::IsFalse(DesktopRules::IsFullscreenState(QUNS_QUIET_TIME));
        Assert::IsFalse(DesktopRules::IsFullscreenState(QUNS_APP));
    }
};

} // namespace BongoCatUnitTest
