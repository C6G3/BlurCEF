#pragma once
// What the plugin in the game (a 32-bit program) and the browser beside it (64 bits) say to each other. Both are built with
// this file.
//
// Messages go through a pipe that the plugin has made, one after the other: a Head, and then so many bytes. Texts are UTF-8.
// The pictures are in shared memory, a block for each page: a Board, and then the pixels.

#include <cstddef>
#include <cstdint>

namespace blurcef {

/// Goes up when something in here changes, so that no new plugin works with an old browser.
inline constexpr std::uint32_t kProtocol = 4;

enum class Message : std::uint32_t {
    // The game says:
    Open = 1, ///< a page appears, or one that is there gets another size: OpenPage, its address, a zero, and the name of the shared memory
    Close,    ///< a page is gone
    Rate,     ///< a page needs so many pictures per second (uint32). 0: nobody sees it
    Car,      ///< CarNow: the numbers of its own car for a page on a screen, or those of the player's car for all windows (kAllPages)
    Tell,     ///< a page, or all of them (kAllPages), shall hear something: a name, a zero, and JSON
    File,     ///< the answer to Ask, with the same number: the content of the file
    NoFile,   ///< ... or there is none
    Reload,   ///< a file of the pages has changed: all of them are loaded again
    Mouse,    ///< MouseNow, for one page
    Key,      ///< KeyNow, for one page
    Focus,    ///< whether a page is the one that the player uses (uint32)

    // The browser says:
    Ready = 100, ///< it runs: kProtocol (uint32)
    Ask,         ///< it needs a file: whose (uint32; the number of a car, or kOfScripts), then the name of the file
    Say,         ///< a page says something: a name, a zero, and JSON
    Log,         ///< something for the log of the plugin: 0, 1 or 2 (uint32), how bad it is, and a text
    Pointer,     ///< what the pointer looks like on a page (uint32, PointerShape)
    Typing,      ///< whether the player writes into a text field of the page (uint32)
    Leave,       ///< a page has enough: its window shall go (uint32: 1), or the player has pressed Escape there, and the page didn't care (0)
};

struct Head {
    Message what;
    std::uint32_t about;  ///< the number of the page, or of the question
    std::uint32_t length; ///< how many bytes follow
};
static_assert(sizeof(Head) == 12);

inline constexpr std::uint32_t kAllPages = 0xFFFFFFFF;
inline constexpr std::uint32_t kOfScripts = 0; ///< in place of the number of a car: the folder of the player's own scripts
inline constexpr std::uint32_t kLongestMessage = 64u << 20;

/// The materials for a screen in a car: what it glows with. See browser/Shade.hpp.
enum class Glow : std::uint32_t { Engine, Lights, Always };

struct OpenPage {
    std::uint32_t width, height; ///< of its picture, in pixels
    std::uint32_t perSecond;     ///< pictures
    float scale;                 ///< so many pixels are one "px" of the page
    std::uint32_t isWindow;      ///< 1: it lies over the game's picture, has mouse and keys, and doesn't glow. 0: it is on a screen in a car
    Glow glow;                   ///< on a screen: everything in the page that doesn't say so itself
};
static_assert(sizeof(OpenPage) == 24);

/// The numbers of a car.
struct CarNow {
    double time;             ///< seconds that have passed in the game: fewer in slow motion, none while it pauses
    std::uint32_t car;       ///< which car it is
    float speed;             ///< metres per second
    float revs, revLimit;    ///< per minute
    std::int32_t gear;       ///< -1 is reverse
    float throttle, brake;   ///< 0 to 1
    float steering;          ///< -1 to 1
    float right, up, ahead;  ///< how hard it speeds up, in g
    std::uint32_t engine, lights, highBeam, handbrake, onGround; ///< 0 or 1
    float x, y, z;           ///< where it is in the world, in metres
    float heading;           ///< where its front points, in degrees: 0 is towards z, which is up on the map, and 90 towards x
};
static_assert(sizeof(CarNow) == 88 && offsetof(CarNow, car) == 8);

/// What is held while the mouse or a key is used. The same bits as in the browser (cef_event_flags_t).
enum Held : std::uint32_t {
    kCapsLock = 1 << 0,
    kShift = 1 << 1,
    kControl = 1 << 2,
    kAlt = 1 << 3,
    kLeftButton = 1 << 4,
    kMiddleButton = 1 << 5,
    kRightButton = 1 << 6,
    kNumLock = 1 << 8,
    kKeyPad = 1 << 9,    ///< the key itself is one of the number pad
    kLeftKey = 1 << 10,  ///< ... or the left one of two
    kRightKey = 1 << 11,
    kAltGr = 1 << 12,
    kRepeat = 1 << 13,   ///< the key is still down
};

struct MouseNow {
    enum class What : std::uint32_t { Move, Leave, Down, Up, Wheel };
    What what;
    float x, y;           ///< in "px" of the page, from its upper left corner
    std::uint32_t button; ///< 0 left, 1 middle, 2 right
    std::uint32_t clicks; ///< 2 is a double click
    float wheel;          ///< notches, away from the player
    std::uint32_t held;   ///< Held
};
static_assert(sizeof(MouseNow) == 28);

struct KeyNow {
    enum class What : std::uint32_t { Down, Up, Letter };
    What what;
    std::uint32_t code;     ///< of Windows: the key, or for Letter, the letter (UTF-16)
    std::uint32_t place;    ///< which one on the keyboard ("scan code"), whatever is written on it; plus 0xE000 for those that came later
    std::uint32_t held;     ///< Held
    std::uint32_t isSystem; ///< with Alt
};
static_assert(sizeof(KeyNow) == 20);

/// The pointers that Windows has as well.
enum class PointerShape : std::uint32_t { None, Arrow, Hand, Text, Cross, Wait, Busy, Help, No, Move, LeftRight, UpDown, Diagonal, OtherDiagonal };

/// Stands in front of the pixels of a page. Whoever reads or writes any of it has the mutex, which is called like the block
/// with " lock" at its end.
struct Board {
    std::uint32_t width, height;
    std::uint32_t pictures;                 ///< how many there have been
    std::int32_t left, top, right, bottom;  ///< what the game hasn't seen yet of the newest one; empty when right <= left
    std::uint32_t unused;
};
static_assert(sizeof(Board) == 32);

/// Four bytes for each pixel: blue, green, red, and how much of it there is.
inline std::size_t sizeOfBoard(std::uint32_t width, std::uint32_t height) { return sizeof(Board) + std::size_t{width} * height * 4; }

} // namespace blurcef
