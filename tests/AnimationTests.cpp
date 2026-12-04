#include "pch.h"

#include "core/Animation.h"
#include "core/AppState.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

AppState MakeState(AnimState anim = AnimState::Idle, AnimState nextPaw = AnimState::PawLeft)
{
    AppState state;
    state.anim = anim;
    state.nextPaw = nextPaw;
    return state;
}

void ExpectAnim(AnimState expected, const AppState& state)
{
    Assert::AreEqual(static_cast<int>(expected), static_cast<int>(state.anim));
}

void ExpectNextPaw(AnimState expected, const AppState& state)
{
    Assert::AreEqual(static_cast<int>(expected), static_cast<int>(state.nextPaw));
}

} // namespace

TEST_CLASS(AnimationTests)
{
public:
    TEST_METHOD(AnimFrame_MapsEachState)
    {
        Assert::AreEqual(static_cast<int>(Frame::Rest), static_cast<int>(Animation::AnimFrame(AnimState::Idle)));
        Assert::AreEqual(static_cast<int>(Frame::Left), static_cast<int>(Animation::AnimFrame(AnimState::PawLeft)));
        Assert::AreEqual(static_cast<int>(Frame::Right), static_cast<int>(Animation::AnimFrame(AnimState::PawRight)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Blink)));
    }

    TEST_METHOD(AnimFrame_InvalidStateFallsBackToRest)
    {
        Assert::AreEqual(static_cast<int>(Frame::Rest),
                         static_cast<int>(Animation::AnimFrame(static_cast<AnimState>(99))));
    }

    TEST_METHOD(AnimRequiredTimers_HiddenArmsNothing)
    {
        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight, AnimState::Blink})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(false, anim);
            Assert::IsFalse(timers.tick);
            Assert::IsFalse(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
        }
    }

    TEST_METHOD(AnimRequiredTimers_VisibleIdleArmsOnlyTick)
    {
        const TimerSet timers = Animation::AnimRequiredTimers(true, AnimState::Idle);
        Assert::IsTrue(timers.tick);
        Assert::IsFalse(timers.paw);
        Assert::IsFalse(timers.blinkFrame);
    }

    TEST_METHOD(AnimRequiredTimers_PawsArmTickAndPaw)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(true, anim);
            Assert::IsTrue(timers.tick);
            Assert::IsTrue(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
        }
    }

    TEST_METHOD(AnimRequiredTimers_BlinkArmsTickAndBlinkFrame)
    {
        const TimerSet timers = Animation::AnimRequiredTimers(true, AnimState::Blink);
        Assert::IsTrue(timers.tick);
        Assert::IsFalse(timers.paw);
        Assert::IsTrue(timers.blinkFrame);
    }

    TEST_METHOD(AnimShow_ResetsAnyStateToIdle)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink})
        {
            AppState state = MakeState(anim);
            Animation::AnimShow(state);
            ExpectAnim(AnimState::Idle, state);
        }
    }

    TEST_METHOD(AnimHide_ResetsAnyStateToIdle)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink})
        {
            AppState state = MakeState(anim);
            Animation::AnimHide(state);
            ExpectAnim(AnimState::Idle, state);
        }
    }

    TEST_METHOD(AnimStartPaw_PlaysNextPawAndFlips)
    {
        AppState state = MakeState(AnimState::Idle, AnimState::PawLeft);

        Animation::AnimStartPaw(state);

        ExpectAnim(AnimState::PawLeft, state);
        ExpectNextPaw(AnimState::PawRight, state);
    }

    TEST_METHOD(AnimStartPaw_InterruptsBlink)
    {
        AppState state = MakeState(AnimState::Blink, AnimState::PawRight);

        Animation::AnimStartPaw(state);

        ExpectAnim(AnimState::PawRight, state);
        ExpectNextPaw(AnimState::PawLeft, state);
    }

    TEST_METHOD(AnimStartPaw_AlternatesPaws)
    {
        AppState state = MakeState();

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawLeft, state);

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawRight, state);

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawLeft, state);

        ExpectNextPaw(AnimState::PawRight, state);
    }

    TEST_METHOD(AnimOnPawElapsed_ReturnsOnlyPawToIdle)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight})
        {
            AppState state = MakeState(anim);
            Animation::AnimOnPawElapsed(state);
            ExpectAnim(AnimState::Idle, state);
        }

        AppState blink = MakeState(AnimState::Blink);
        Animation::AnimOnPawElapsed(blink);
        ExpectAnim(AnimState::Blink, blink);

        AppState idle = MakeState();
        Animation::AnimOnPawElapsed(idle);
        ExpectAnim(AnimState::Idle, idle);
    }

    TEST_METHOD(AnimStartBlink_OnlyFromIdle)
    {
        AppState idle = MakeState();
        Animation::AnimStartBlink(idle);
        ExpectAnim(AnimState::Blink, idle);

        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink})
        {
            AppState state = MakeState(anim);
            Animation::AnimStartBlink(state);
            ExpectAnim(anim, state);
        }
    }

    TEST_METHOD(AnimOnBlinkElapsed_ReturnsOnlyBlinkToIdle)
    {
        AppState blink = MakeState(AnimState::Blink);
        Animation::AnimOnBlinkElapsed(blink);
        ExpectAnim(AnimState::Idle, blink);

        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Idle})
        {
            AppState state = MakeState(anim);
            Animation::AnimOnBlinkElapsed(state);
            ExpectAnim(anim, state);
        }
    }
};

} // namespace BongoCatUnitTest
