#include "Tiles.hpp"

#include <cstring>

namespace blurcef {
namespace {

enum Step : unsigned char { kSeen = 0x00, kNear = 0x40, kByGreen = 0x80, kAgain = 0xC0, kKind = 0xC0, kLongAgain = 0xFD, kColour = 0xFE, kPixel = 0xFF };
constexpr int kMostAgain = 61, kMostLongAgain = kMostAgain + 256;

struct Colours {
    int red, green, blue;
};
Colours coloursOf(std::uint32_t pixel) { return {static_cast<int>(pixel >> 16 & 0xFF), static_cast<int>(pixel >> 8 & 0xFF), static_cast<int>(pixel & 0xFF)}; }

/// Colours go around: from 255 to 0 it is one step.
int stepsTo(int from, int to) { return static_cast<signed char>(to - from); }
bool isWithin(int value, int least, int most) { return value >= least && value <= most; }

std::uint32_t changed(std::uint32_t pixel, int red, int green, int blue)
{
    const Colours was = coloursOf(pixel);
    const auto part = [](int colour) { return static_cast<std::uint32_t>(colour) & 0xFF; };
    return (pixel & 0xFF000000) | part(was.red + red) << 16 | part(was.green + green) << 8 | part(was.blue + blue);
}

} // namespace

void TileWriter::repeat(int count)
{
    while (count > 0) {
        const int now = std::min(count, kMostLongAgain);
        if (now > kMostAgain) {
            m_bytes.push_back(static_cast<char>(kLongAgain));
            m_bytes.push_back(static_cast<char>(now - kMostAgain - 1));
        } else {
            m_bytes.push_back(static_cast<char>(kAgain | (now - 1)));
        }
        count -= now;
    }
}

void TileWriter::put(std::uint32_t pixel)
{
    const std::uint32_t last = m_packing.last;
    const std::size_t place = Packing::placeOf(pixel);
    const bool isSeen = m_packing.seen[place] == pixel;
    m_packing.remember(pixel);
    if (isSeen) {
        m_bytes.push_back(static_cast<char>(kSeen | place));
        return;
    }
    const auto* bytes = reinterpret_cast<const char*>(&pixel);
    if (pixel >> 24 != last >> 24) {
        m_bytes.push_back(static_cast<char>(kPixel));
        m_bytes.insert(m_bytes.end(), bytes, bytes + 4);
        return;
    }
    const Colours was = coloursOf(last), is = coloursOf(pixel);
    const int red = stepsTo(was.red, is.red), green = stepsTo(was.green, is.green), blue = stepsTo(was.blue, is.blue);
    if (isWithin(red, -2, 1) && isWithin(green, -2, 1) && isWithin(blue, -2, 1)) {
        m_bytes.push_back(static_cast<char>(kNear | (red + 2) << 4 | (green + 2) << 2 | (blue + 2)));
    } else if (isWithin(green, -32, 31) && isWithin(red - green, -8, 7) && isWithin(blue - green, -8, 7)) {
        m_bytes.push_back(static_cast<char>(kByGreen | (green + 32)));
        m_bytes.push_back(static_cast<char>((red - green + 8) << 4 | (blue - green + 8)));
    } else {
        m_bytes.push_back(static_cast<char>(kColour));
        m_bytes.insert(m_bytes.end(), bytes, bytes + 3);
    }
}

bool TileWriter::add(int number, const std::uint32_t* picture, const Cut& cut)
{
    const std::size_t before = m_bytes.size();
    const Packing packing = m_packing;
    m_bytes.push_back(static_cast<char>(number));
    m_bytes.push_back(static_cast<char>(number >> 8));
    const RECT place = cut.place(number);
    int again = 0;
    for (LONG y = place.top; y < place.bottom; ++y) {
        const std::uint32_t* row = picture + static_cast<std::size_t>(y) * static_cast<std::size_t>(cut.width);
        for (LONG x = place.left; x < place.right; ++x) {
            if (row[x] == m_packing.last) {
                ++again;
                continue;
            }
            repeat(again);
            again = 0;
            put(row[x]);
        }
    }
    repeat(again);
    if (m_bytes.size() <= m_most)
        return true;
    m_bytes.resize(before);
    m_packing = packing;
    return false;
}

bool TileReader::take(unsigned char* bytes, std::size_t count)
{
    if (m_rest.size() < count)
        return false;
    std::memcpy(bytes, m_rest.data(), count);
    m_rest = m_rest.subspan(count);
    return true;
}

int TileReader::step()
{
    unsigned char kind = 0, more[4] = {};
    if (!take(&kind, 1))
        return 0;
    std::uint32_t pixel = m_packing.last;
    if (kind == kLongAgain)
        return take(more, 1) ? more[0] + kMostAgain + 1 : 0;
    if (kind == kPixel || kind == kColour) {
        if (!take(more, kind == kPixel ? 4 : 3))
            return 0;
        const std::uint32_t glow = kind == kPixel ? std::uint32_t{more[3]} << 24 : pixel & 0xFF000000;
        pixel = glow | std::uint32_t{more[2]} << 16 | std::uint32_t{more[1]} << 8 | more[0];
    } else if ((kind & kKind) == kAgain) {
        return (kind & 0x3F) + 1;
    } else if ((kind & kKind) == kSeen) {
        pixel = m_packing.seen[kind & 0x3F];
    } else if ((kind & kKind) == kNear) {
        pixel = changed(pixel, (kind >> 4 & 3) - 2, (kind >> 2 & 3) - 2, (kind & 3) - 2);
    } else {
        if (!take(more, 1))
            return 0;
        const int green = (kind & 0x3F) - 32;
        pixel = changed(pixel, green + (more[0] >> 4) - 8, green, green + (more[0] & 0xF) - 8);
    }
    m_packing.remember(pixel);
    return 1;
}

int TileReader::next(std::uint32_t* picture)
{
    unsigned char bytes[2];
    if (!take(bytes, sizeof(bytes)))
        return -1;
    const int number = bytes[0] | bytes[1] << 8;
    if (number >= m_cut.count()) {
        m_rest = {};
        return -1;
    }
    const RECT place = m_cut.place(number);
    int left = 0;
    for (LONG y = place.top; y < place.bottom; ++y) {
        std::uint32_t* row = picture + static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cut.width);
        for (LONG x = place.left; x < place.right; ++x) {
            if (left == 0 && (left = step()) == 0) {
                m_rest = {};
                return -1;
            }
            row[x] = m_packing.last;
            --left;
        }
    }
    if (left == 0) // what comes several times never goes on in the next tile
        return number;
    m_rest = {};
    return -1;
}

} // namespace blurcef
