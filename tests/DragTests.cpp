#include "pch.h"

#include "core/AppState.h"
#include "platform/Drag.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{

TEST_CLASS(DragTests)
{
public:
    TEST_METHOD(Reanchor_IgnoresIdleGesture)
    {
        AppState state;
        state.pos = POINT{100, 200};
        state.dragOrigin = POINT{5, 6};
        state.dragWindowPos = POINT{90, 190};

        Drag::Reanchor(state, POINT{300, 400});

        Assert::AreEqual(5, static_cast<int>(state.dragOrigin.x));
        Assert::AreEqual(6, static_cast<int>(state.dragOrigin.y));
        Assert::AreEqual(90, static_cast<int>(state.dragWindowPos.x));
        Assert::AreEqual(190, static_cast<int>(state.dragWindowPos.y));
    }

    TEST_METHOD(Reanchor_MovesAnchorToCursorAndWindow)
    {
        AppState state;
        state.dragArmed = true;
        state.dragging = true;
        state.pos = POINT{100, 200};
        state.dragOrigin = POINT{5, 6};
        state.dragWindowPos = POINT{90, 190};

        Drag::Reanchor(state, POINT{300, 400});

        // The gesture stays alive; only the reference point changes.
        Assert::IsTrue(state.dragArmed);
        Assert::IsTrue(state.dragging);
        Assert::AreEqual(300, static_cast<int>(state.dragOrigin.x));
        Assert::AreEqual(400, static_cast<int>(state.dragOrigin.y));
        Assert::AreEqual(100, static_cast<int>(state.dragWindowPos.x));
        Assert::AreEqual(200, static_cast<int>(state.dragWindowPos.y));
    }

    TEST_METHOD(Reanchor_DoesNotJumpWithoutCursorMovement)
    {
        AppState state;
        state.dragArmed = true;
        state.dragging = true;
        state.pos = POINT{100, 200};
        state.dragOrigin = POINT{5, 6};
        state.dragWindowPos = POINT{90, 190};

        const POINT cursor{50, 60};
        Drag::Reanchor(state, cursor);

        // A WM_MOUSEMOVE with the cursor still where the re-anchor happened
        // must not move the cat: the anchor is the window's new position.
        const POINT moved{state.dragWindowPos.x + cursor.x - state.dragOrigin.x,
                          state.dragWindowPos.y + cursor.y - state.dragOrigin.y};
        Assert::AreEqual(static_cast<int>(state.pos.x), static_cast<int>(moved.x));
        Assert::AreEqual(static_cast<int>(state.pos.y), static_cast<int>(moved.y));
    }

    TEST_METHOD(Reanchor_HandlesArmedGestureBeforeDragging)
    {
        AppState state;
        state.dragArmed = true;
        state.dragging = false;
        state.pos = POINT{10, 20};

        Drag::Reanchor(state, POINT{15, 25});

        // A press that has not passed the drag rectangle yet keeps its threshold
        // relative to the new anchor, so a DPI change does not start a drag.
        Assert::IsFalse(state.dragging);
        Assert::AreEqual(15, static_cast<int>(state.dragOrigin.x));
        Assert::AreEqual(25, static_cast<int>(state.dragOrigin.y));
        Assert::AreEqual(10, static_cast<int>(state.dragWindowPos.x));
        Assert::AreEqual(20, static_cast<int>(state.dragWindowPos.y));
    }
};

} // namespace BongoCatUnitTest
