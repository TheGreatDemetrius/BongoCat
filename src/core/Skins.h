#pragma once

#include "Resource.h"
#include "core/Types.h"

// Frame order must match enum Frame (core\Types.h): Rest, Left, Right, Blink.
constexpr int kFrameCount = 4;

struct SkinInfo
{
    const wchar_t* name;
    unsigned int threshold;
};

// Skin names and unlock thresholds live here and nowhere else.
inline constexpr SkinInfo kSkins[] = {
    { L"Marshmallow", 0 },
    { L"Mochi", 50 },
    { L"Toffee", 250 },
    { L"Honey", 1000 },
    { L"Latte", 5000 },
    { L"Treacle", 25000 },
};

inline constexpr int kSkinCount = static_cast<int>(sizeof(kSkins) / sizeof(kSkins[0]));

// Checks whether the unsigned interval (seen, now] contains a skin threshold.
// A counter wrap (0xFFFFFFFF -> 0) and a repeated message are not crossings.
inline bool CrossedThreshold(unsigned int seen, unsigned int now) noexcept
{
    if (now <= seen)
        return false;

    for (const SkinInfo& skin : kSkins)
    {
        if (skin.threshold > seen && skin.threshold <= now)
            return true;
    }
    return false;
}

// FrameResourceId = 101 + skin * 4 + frame; frame follows enum Frame order.
constexpr int FrameResourceId(int skin, int frame) noexcept
{
    return 101 + skin * kFrameCount + frame;
}

static_assert(kSkinCount == 6);
static_assert(kFrameCount == 4);

// enum Frame indexes kSkins' resource IDs and FrameSet::frames, so the order is
// part of the layout: a new frame or a reorder must not compile silently.
static_assert(static_cast<int>(Frame::Rest) == 0);
static_assert(static_cast<int>(Frame::Left) == 1);
static_assert(static_cast<int>(Frame::Right) == 2);
static_assert(static_cast<int>(Frame::Blink) + 1 == kFrameCount);

static_assert(FrameResourceId(0, 0) == IDR_FRAME_MARSHMALLOW_REST);
static_assert(FrameResourceId(0, 1) == IDR_FRAME_MARSHMALLOW_LEFT);
static_assert(FrameResourceId(0, 2) == IDR_FRAME_MARSHMALLOW_RIGHT);
static_assert(FrameResourceId(0, 3) == IDR_FRAME_MARSHMALLOW_BLINK);
static_assert(FrameResourceId(1, 0) == IDR_FRAME_MOCHI_REST);
static_assert(FrameResourceId(2, 0) == IDR_FRAME_TOFFEE_REST);
static_assert(FrameResourceId(3, 0) == IDR_FRAME_HONEY_REST);
static_assert(FrameResourceId(4, 0) == IDR_FRAME_LATTE_REST);
static_assert(FrameResourceId(5, 0) == IDR_FRAME_TREACLE_REST);
static_assert(FrameResourceId(5, 3) == IDR_FRAME_TREACLE_BLINK);

// The frame identifiers occupy exactly 101...124.
static_assert(FrameResourceId(0, 0) == 101);
static_assert(FrameResourceId(kSkinCount - 1, kFrameCount - 1) == 124);
