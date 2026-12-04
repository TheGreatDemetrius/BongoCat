#include "pch.h"

#include "render/Renderer.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(RendererTests)
{
public:
    TEST_METHOD(Ensure_RejectsInvalidParameters)
    {
        Renderer::FrameSet set;

        Assert::IsFalse(Renderer::Ensure(set, -1, 96, 160, 100));
        Assert::IsFalse(Renderer::Ensure(set, kSkinCount, 96, 160, 100));
        Assert::IsFalse(Renderer::Ensure(set, 0, 0, 160, 100));
        Assert::IsFalse(Renderer::Ensure(set, 0, 96, 0, 100));
        Assert::IsFalse(Renderer::Ensure(set, 0, 96, 160, 0));
    }

    TEST_METHOD(Ensure_ReturnsTrueForMatchingCache)
    {
        Renderer::FrameSet set;
        set.skin = 1;
        set.dpi = 120;
        set.width = 200;
        set.height = 125;

        Assert::IsTrue(Renderer::Ensure(set, 1, 120, 200, 125));
    }

    TEST_METHOD(Release_ResetsFrameSet)
    {
        Renderer::FrameSet set;
        set.skin = 2;
        set.dpi = 96;
        set.width = 160;
        set.height = 100;
        set.frames[0].pixels.resize(16);
        set.frames[0].width = 2;
        set.frames[0].height = 2;

        Renderer::Release(set);

        Assert::AreEqual(-1, set.skin);
        Assert::AreEqual(0, set.dpi);
        Assert::AreEqual(0, set.width);
        Assert::AreEqual(0, set.height);
        Assert::IsTrue(set.frames[0].pixels.empty());
        Assert::AreEqual(0, set.frames[0].width);
        Assert::AreEqual(0, set.frames[0].height);
    }

    TEST_METHOD(Present_RejectsInvalidInput)
    {
        Renderer::Surface surface;
        Renderer::FramePixels frame;
        const HWND fakeHwnd = reinterpret_cast<HWND>(static_cast<INT_PTR>(1));

        Assert::IsFalse(Renderer::Present(nullptr, POINT{0, 0}, frame, surface));

        frame.width = 1;
        frame.height = 1;
        Assert::IsFalse(Renderer::Present(fakeHwnd, POINT{0, 0}, frame, surface));

        frame.width = 0;
        Assert::IsFalse(Renderer::Present(fakeHwnd, POINT{0, 0}, frame, surface));

        frame.width = 1;
        frame.height = 0;
        Assert::IsFalse(Renderer::Present(fakeHwnd, POINT{0, 0}, frame, surface));
    }
};

} // namespace BongoCatUnitTest
