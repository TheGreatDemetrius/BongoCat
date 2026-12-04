#include "pch.h"

#include "app/Visibility.h"
#include "core/AppState.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(VisibilityTests)
{
public:
    TEST_METHOD(Desired_AllConditionsClear)
    {
        const AppState state;

        Assert::IsTrue(Visibility::Desired(state));
    }

    TEST_METHOD(Desired_RespectsUserWish)
    {
        AppState state;
        state.userVisible = false;

        Assert::IsFalse(Visibility::Desired(state));
    }

    TEST_METHOD(Desired_EachSuppressionHides)
    {
        const auto hides = [](const auto& set)
        {
            AppState state;
            set(state);
            return !Visibility::Desired(state);
        };

        Assert::IsTrue(hides([](AppState& state) { state.locked = true; }));
        Assert::IsTrue(hides([](AppState& state) { state.lockScreen = true; }));
        Assert::IsTrue(hides([](AppState& state) { state.displayOff = true; }));
        Assert::IsTrue(hides([](AppState& state) { state.fullscreen = true; }));
        Assert::IsTrue(hides([](AppState& state) { state.visibilityDeferred = true; }));
    }

    TEST_METHOD(Desired_IgnoresCurrentVisibility)
    {
        AppState state;
        state.visible = true;
        Assert::IsTrue(Visibility::Desired(state));

        state.userVisible = false;
        Assert::IsTrue(state.visible);
        Assert::IsFalse(Visibility::Desired(state));

        state.userVisible = true;
        state.visible = false;
        Assert::IsTrue(Visibility::Desired(state));
    }

    TEST_METHOD(Desired_MultipleSuppressions)
    {
        AppState state;
        state.locked = true;
        state.lockScreen = true;
        state.displayOff = true;

        Assert::IsFalse(Visibility::Desired(state));
    }
};

} // namespace BongoCatUnitTest
