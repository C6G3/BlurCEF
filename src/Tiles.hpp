#pragma once
// A picture on its way to another PC. It is cut into tiles of 16 x 16 pixels, and only those that have changed have to go: most of a
// screen stays as it was. They are packed without losing anything.
//
// The packing is that of the picture format QOI (https://qoiformat.org), with one kind of step more, for long runs. One step after the
// other says what the next pixels are:
//
//   00 number           one of the 64 pixels that both sides remember
//   01 red green blue   the last pixel with each of its colours changed a bit, by -2 to 1
//   10 green, red blue  ... by -32 to 31 for green, and for the others by as much and -8 to 7
//   11 count            the last pixel again, 1 to 61 times
//   FD count            ... or 62 to 317 times
//   FE blue green red   another colour, which glows as the last pixel does
//   FF blue green red glow

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace blurcef {

/// How a picture is cut.
struct Cut {
    static constexpr int kTile = 16;

    int width = 0, height = 0; ///< pixels

    int across() const { return (width + kTile - 1) / kTile; }
    int count() const { return across() * ((height + kTile - 1) / kTile); }
    /// Where a tile is. The last ones of a row and those at the bottom can be smaller.
    RECT place(int number) const
    {
        const LONG left = number % across() * kTile, top = number / across() * kTile;
        return {left, top, std::min<LONG>(left + kTile, width), std::min<LONG>(top + kTile, height)};
    }

    bool operator==(const Cut&) const = default;
};

/// What both sides know after every pixel.
struct Packing {
    std::array<std::uint32_t, 64> seen{};
    std::uint32_t last = 0xFF000000;

    static std::size_t placeOf(std::uint32_t pixel) { return ((pixel >> 16 & 0xFF) * 3 + (pixel >> 8 & 0xFF) * 5 + (pixel & 0xFF) * 7 + (pixel >> 24) * 11) % 64; }
    void remember(std::uint32_t pixel) { seen[placeOf(pixel)] = last = pixel; }
};

/// Packs tiles, one after the other.
class TileWriter {
public:
    static constexpr std::size_t kLargest = 2 + 16 * 16 * 5; ///< bytes that a single tile can take

    /// Writes behind what is there already, until all of it together has so many bytes.
    TileWriter(std::vector<char>& bytes, std::size_t most) : m_bytes(bytes), m_most(most) {}

    /// Adds a tile of this picture. False: it has no room any more, and nothing was written.
    bool add(int number, const std::uint32_t* picture, const Cut& cut);

private:
    void put(std::uint32_t pixel);
    void repeat(int count);

    std::vector<char>& m_bytes;
    std::size_t m_most;
    Packing m_packing;
};

/// Unpacks them. What comes from another PC is never trusted: whatever it says, only tiles of this picture are written to.
class TileReader {
public:
    TileReader(std::span<const char> bytes, const Cut& cut) : m_rest(bytes), m_cut(cut) {}

    /// Puts the next tile into its place in the picture, and returns its number; -1 when there is none any more, or no sense in it.
    int next(std::uint32_t* picture);

private:
    bool take(unsigned char* bytes, std::size_t count);
    /// The next pixel, and how many times it comes. 0: this makes no sense.
    int step();

    std::span<const char> m_rest;
    Cut m_cut;
    Packing m_packing;
};

} // namespace blurcef
