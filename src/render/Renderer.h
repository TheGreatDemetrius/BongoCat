#pragma once

#include <windows.h>
#include <vector>

#include "core/Skins.h"

// RCDATA -> GDI+ -> premultiplied BGRA frames -> UpdateLayeredWindow.
namespace Renderer {

// Cached GDI target for UpdateLayeredWindow. The screen DC, memory DC and DIB
// section are reused between frames and rebuilt only when the size changes.
struct Surface
{
    HDC screen = nullptr;
    HDC memory = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    void* bits = nullptr;
    int width = 0;
    int height = 0;

    Surface() = default;
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
    Surface(Surface&& other) noexcept;
    Surface& operator=(Surface&& other) noexcept;
    ~Surface();

    void Reset() noexcept;
    bool Ensure(int targetWidth, int targetHeight) noexcept;
};

// One decoded frame: premultiplied 32-bpp BGRA pixels, top-down, stride = width * 4.
struct FramePixels
{
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
};

// The four frames of the active skin (indexed by enum Frame), decoded at one DPI.
struct FrameSet
{
    FramePixels frames[kFrameCount];
    int skin = -1;
    int dpi = 0;
    int width = 0;
    int height = 0;
};

// Decodes all four frames of `skin` at `width` x `height` into a temporary set
// and replaces `set` only if every frame decodes. On failure the old set is
// kept and false is returned.
bool Ensure(_Inout_ FrameSet& set, int skin, int dpi, int width, int height);

// Frees every decoded frame.
void Release(_Inout_ FrameSet& set) noexcept;

// Blits one frame at `pos` through UpdateLayeredWindow. The window is resized
// to the frame size, so frames and window share one size formula. The surface
// keeps its DC and DIB between calls.
bool Present(_In_ HWND hwnd, _In_ POINT pos, _In_ const FramePixels& frame,
             _Inout_ Surface& surface) noexcept;

} // namespace Renderer
