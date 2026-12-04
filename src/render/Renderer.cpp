#include "render/Renderer.h"

#include <gdiplus.h>
#include <shlwapi.h>

#include <cstring>
#include <utility>

using namespace Gdiplus;

namespace {

void SwapSurface(Renderer::Surface& left, Renderer::Surface& right) noexcept
{
    std::swap(left.screen, right.screen);
    std::swap(left.memory, right.memory);
    std::swap(left.bitmap, right.bitmap);
    std::swap(left.previous, right.previous);
    std::swap(left.bits, right.bits);
    std::swap(left.width, right.width);
    std::swap(left.height, right.height);
}

// Scales a decoded PNG into premultiplied 32-bpp pixels and copies it out.
bool ScaleFrame(_In_ Bitmap& source, _In_ int width, _In_ int height, _Out_ Renderer::FramePixels& out)
{
    Bitmap scaled(width, height, PixelFormat32bppPARGB);
    if (scaled.GetLastStatus() != Ok)
        return false;

    {
        Graphics graphics(&scaled);
        if (graphics.GetLastStatus() != Ok)
            return false;

        graphics.SetCompositingMode(CompositingModeSourceCopy);
        graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        graphics.SetSmoothingMode(SmoothingModeHighQuality);
        if (graphics.Clear(Color(0, 0, 0, 0)) != Ok)
            return false;
        if (graphics.DrawImage(&source, 0, 0, width, height) != Ok)
            return false;
    }

    const Rect area(0, 0, width, height);
    BitmapData data{};
    if (scaled.LockBits(&area, ImageLockModeRead, PixelFormat32bppPARGB, &data) != Ok)
        return false;

    const size_t stride = static_cast<size_t>(width) * 4;
    out.pixels.resize(stride * static_cast<size_t>(height));
    const auto* sourceRow = static_cast<const unsigned char*>(data.Scan0);
    for (int y = 0; y < height; ++y)
    {
        std::memcpy(out.pixels.data() + stride * static_cast<size_t>(y),
                    sourceRow + static_cast<ptrdiff_t>(y) * data.Stride,
                    stride);
    }

    if (scaled.UnlockBits(&data) != Ok)
    {
        out = Renderer::FramePixels{};
        return false;
    }

    out.width = width;
    out.height = height;
    return true;
}

bool DecodeFrame(_In_ int resourceId, _In_ int width, _In_ int height, _Out_ Renderer::FramePixels& out)
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (resource == nullptr)
        return false;

    const HGLOBAL loaded = LoadResource(instance, resource);
    if (loaded == nullptr)
        return false;

    const void* data = LockResource(loaded);
    const DWORD size = SizeofResource(instance, resource);
    if (data == nullptr || size == 0)
        return false;

    IStream* stream = SHCreateMemStream(static_cast<const BYTE*>(data), size);
    if (stream == nullptr)
        return false;

    bool decoded = false;
    {
        // The stream must outlive the bitmap.
        Bitmap source(stream, FALSE);
        if (source.GetLastStatus() == Ok)
            decoded = ScaleFrame(source, width, height, out);
    }
    stream->Release();
    return decoded;
}

} // namespace

Renderer::Surface::~Surface()
{
    Reset();
}

Renderer::Surface::Surface(Surface&& other) noexcept
{
    SwapSurface(*this, other);
}

Renderer::Surface& Renderer::Surface::operator=(Surface&& other) noexcept
{
    if (this != &other)
    {
        Reset();
        SwapSurface(*this, other);
    }
    return *this;
}

void Renderer::Surface::Reset() noexcept
{
    if (memory != nullptr)
    {
        if (previous != nullptr)
            SelectObject(memory, previous);
        DeleteDC(memory);
    }
    if (bitmap != nullptr)
        DeleteObject(bitmap);
    if (screen != nullptr)
        ReleaseDC(nullptr, screen);

    screen = nullptr;
    memory = nullptr;
    bitmap = nullptr;
    previous = nullptr;
    bits = nullptr;
    width = 0;
    height = 0;
}

bool Renderer::Surface::Ensure(int targetWidth, int targetHeight) noexcept
{
    if (memory != nullptr && bitmap != nullptr && bits != nullptr
        && targetWidth == width && targetHeight == height)
    {
        return true;
    }

    // Build a complete surface first and commit it only on success, so a failed
    // rebuild never leaves half-selected GDI objects behind.
    Surface fresh;

    fresh.screen = GetDC(nullptr);
    if (fresh.screen == nullptr)
        return false;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = targetWidth;
    info.bmiHeader.biHeight = -targetHeight; // top-down, matching FramePixels
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    fresh.bitmap = CreateDIBSection(fresh.screen, &info, DIB_RGB_COLORS, &fresh.bits, nullptr, 0);
    if (fresh.bitmap == nullptr || fresh.bits == nullptr)
        return false;

    fresh.memory = CreateCompatibleDC(fresh.screen);
    if (fresh.memory == nullptr)
        return false;

    const HGDIOBJ selected = SelectObject(fresh.memory, fresh.bitmap);
    if (selected == nullptr || selected == HGDI_ERROR)
        return false;
    fresh.previous = selected;

    fresh.width = targetWidth;
    fresh.height = targetHeight;
    *this = std::move(fresh);
    return true;
}

bool Renderer::Ensure(_Inout_ FrameSet& set, int skin, int dpi, int width, int height)
{
    if (skin < 0 || skin >= kSkinCount || dpi <= 0 || width <= 0 || height <= 0)
        return false;
    if (set.skin == skin && set.dpi == dpi && set.width == width && set.height == height)
        return true;

    // Decode into a temporary set so a failure keeps the previous frames.
    FrameSet fresh;
    for (int frame = 0; frame < kFrameCount; ++frame)
    {
        if (!DecodeFrame(FrameResourceId(skin, frame), width, height, fresh.frames[frame]))
            return false;
    }

    fresh.skin = skin;
    fresh.dpi = dpi;
    fresh.width = width;
    fresh.height = height;
    set = std::move(fresh);
    return true;
}

void Renderer::Release(_Inout_ FrameSet& set) noexcept
{
    set = FrameSet{};
}

bool Renderer::Present(_In_ HWND hwnd, _In_ POINT pos, _In_ const FramePixels& frame,
                       _Inout_ Surface& surface) noexcept
{
    if (hwnd == nullptr || frame.width <= 0 || frame.height <= 0)
        return false;

    const size_t stride = static_cast<size_t>(frame.width) * 4;
    if (frame.pixels.size() != stride * static_cast<size_t>(frame.height))
        return false;

    if (!surface.Ensure(frame.width, frame.height))
        return false;

    std::memcpy(surface.bits, frame.pixels.data(), stride * static_cast<size_t>(frame.height));

    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;

    SIZE size{};
    size.cx = frame.width;
    size.cy = frame.height;
    POINT source{};

    // The size passed here is the frame size, so the window always matches the
    // frames produced by the single DPI formula.
    return UpdateLayeredWindow(hwnd, surface.screen, &pos, &size, surface.memory,
                               &source, 0, &blend, ULW_ALPHA) != FALSE;
}
