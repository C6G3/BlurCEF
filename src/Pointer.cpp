#include "Pointer.hpp"

#include <windows.h>

#include <algorithm>
#include <cstring>

namespace blurcef {
namespace {

const wchar_t* nameOf(PointerShape shape)
{
    switch (shape) {
    case PointerShape::Hand: return IDC_HAND;
    case PointerShape::Text: return IDC_IBEAM;
    case PointerShape::Cross: return IDC_CROSS;
    case PointerShape::Wait: return IDC_WAIT;
    case PointerShape::Busy: return IDC_APPSTARTING;
    case PointerShape::Help: return IDC_HELP;
    case PointerShape::No: return IDC_NO;
    case PointerShape::Move: return IDC_SIZEALL;
    case PointerShape::LeftRight: return IDC_SIZEWE;
    case PointerShape::UpDown: return IDC_SIZENS;
    case PointerShape::Diagonal: return IDC_SIZENWSE;
    case PointerShape::OtherDiagonal: return IDC_SIZENESW;
    default: return IDC_ARROW;
    }
}

/// What the pointer looks like on a ground of one colour.
std::vector<std::uint32_t> drawnOn(COLORREF ground, HCURSOR cursor, int width, int height)
{
    const BITMAPINFO info{.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = width, .biHeight = -height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
    const HDC context = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    const HBITMAP picture = CreateDIBSection(context, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    if (picture != nullptr) {
        const HGDIOBJ before = SelectObject(context, picture);
        const RECT all{0, 0, width, height};
        const HBRUSH brush = CreateSolidBrush(ground);
        FillRect(context, &all, brush);
        DrawIconEx(context, 0, 0, cursor, width, height, 0, nullptr, DI_NORMAL);
        GdiFlush();
        std::memcpy(pixels.data(), bits, pixels.size() * 4);
        DeleteObject(brush);
        SelectObject(context, before);
        DeleteObject(picture);
    }
    DeleteDC(context);
    return pixels;
}

} // namespace

PointerPicture pictureOf(PointerShape shape)
{
    const HCURSOR cursor = shape != PointerShape::None ? LoadCursorW(nullptr, nameOf(shape)) : nullptr;
    ICONINFO about{};
    if (cursor == nullptr || !GetIconInfo(cursor, &about))
        return {};
    BITMAP mask{};
    GetObjectW(about.hbmMask, sizeof(mask), &mask);
    PointerPicture picture{.width = mask.bmWidth, .height = about.hbmColor != nullptr ? mask.bmHeight : mask.bmHeight / 2, .tipX = static_cast<int>(about.xHotspot), .tipY = static_cast<int>(about.yHotspot)};
    for (const HBITMAP bitmap : {about.hbmMask, about.hbmColor})
        if (bitmap != nullptr)
            DeleteObject(bitmap);

    // Where it is clear one sees the ground. So the difference between a black and a white one says how solid it is.
    const std::vector<std::uint32_t> onBlack = drawnOn(RGB(0, 0, 0), cursor, picture.width, picture.height), onWhite = drawnOn(RGB(255, 255, 255), cursor, picture.width, picture.height);
    picture.pixels.resize(onBlack.size());
    std::vector<bool> turnsAround(onBlack.size()); // some pointers show the opposite of what is beneath
    for (std::size_t i = 0; i < onBlack.size(); ++i) {
        const int black = static_cast<int>(onBlack[i] >> 8 & 0xFF), white = static_cast<int>(onWhite[i] >> 8 & 0xFF);
        turnsAround[i] = white < black;
        const auto solid = static_cast<std::uint32_t>(255 - std::clamp(white - black, 0, 255));
        picture.pixels[i] = solid << 24 | (onBlack[i] & 0xFFFFFF);
    }
    // That can't be drawn here. White with a black edge is seen everywhere as well.
    const auto turns = [&](int x, int y) { return x >= 0 && y >= 0 && x < picture.width && y < picture.height && turnsAround[static_cast<std::size_t>(y * picture.width + x)]; };
    for (int y = 0; y < picture.height; ++y)
        for (int x = 0; x < picture.width; ++x) {
            std::uint32_t& pixel = picture.pixels[static_cast<std::size_t>(y * picture.width + x)];
            const bool isAtEdge = turns(x - 1, y) || turns(x + 1, y) || turns(x, y - 1) || turns(x, y + 1);
            if (!turns(x, y) && isAtEdge && pixel >> 24 == 0)
                pixel = 0xFF000000;
        }
    return picture;
}

} // namespace blurcef
