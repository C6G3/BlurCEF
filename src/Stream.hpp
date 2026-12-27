#pragma once
// What the screens of a car show, for the other players in a local network.
//
// Others see an add-on car without having it. The plugin BlurAddOns gives them its 3D model, its data and its sounds, but no page and no
// script: nothing that runs goes from one PC to another. So its dashboard would stand still there. They get the pictures of it instead:
//
//   - Once a second a PC tells the others which screens its players' cars have: the texture that each of them replaces, its size, and how
//     much it glows. So the other PC can put a picture of its own there when it loads the car.
//   - A PC whose player sits in such a car, or stands beside it, asks for the pictures, a few times per second.
//   - As long as somebody asks, and no longer, the owner's PC sends what has changed since the last time, in tiles (Tiles.hpp). A few of the
//     others go along, one after the other, so that what gets lost on the way is there some seconds later.
//
// All of it goes through one UDP port, on a thread of its own. This part knows nothing of the game: CarScreens says who plays with what.

#include <windows.h>

#include <array>
#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace blurcef {

/// A PC in the network.
struct Address {
    std::array<std::uint8_t, 4> ip{};
    std::uint16_t port = 0;

    auto operator<=>(const Address&) const = default;
};

/// What it takes to have a screen of somebody else's car.
struct ScreenLook {
    std::string texture;
    std::uint16_t width = 0, height = 0;
    float brightness = 1;
};

/// A car that somebody plays with.
struct ShownCar {
    std::uint8_t player = 0; ///< his number in the session, the same on every PC
    std::uint32_t car = 0;   ///< which car it is
    std::vector<ScreenLook> screens;
    std::vector<std::uint32_t> pages = {}; ///< only for ours: the page on each of them, 0 while there is none
};

class Stream {
public:
    static constexpr std::uint32_t kMostPerSecond = 20; ///< pictures. More would hardly be seen on a dashboard, but cost more
    static constexpr std::size_t kMostScreens = 4;      ///< of a car. The others stand still elsewhere

    /// Whether such a screen can be sent at all: 16 to 2048 pixels wide and high, and a name that makes sense.
    static bool canSend(const ScreenLook& screen);

    /// Gives the whole newest picture of a page to `look`, unless it is the one with the number `known`: Browser::look(). It is called on the
    /// thread of the stream.
    using ReadPage = std::function<bool(std::uint32_t page, std::uint32_t& known, const std::function<void(const std::uint32_t* pixels)>& look)>;

    /// `here`: the port, and 0.0.0.0 for all networks of this PC. Throws std::runtime_error when the port can't be used.
    Stream(Address here, ReadPage readPage);
    ~Stream();

    // All of these from any thread. None of them waits for the network.

    /// Where the PCs of the others may be, and which cars with screens are played with here.
    void update(std::vector<Address> others, std::vector<ShownCar> ours);
    /// What the others have told lately.
    std::vector<ShownCar> theirs() const;

    /// How many pictures per second others want to have of the car of this player of ours. 0: nobody looks at it.
    std::uint32_t wantedOf(std::uint8_t player) const;

    /// The player here looks at the car of another one, and wants so many pictures per second. To be said for every picture of the game;
    /// soon after the last time, nothing comes any more.
    void watch(std::uint8_t player, std::uint32_t car, std::uint32_t perSecond);
    /// Gives what is new on a screen of that car to `show`: the whole picture, and which parts of it have changed. When that returns
    /// false, the same comes again. Returns whether there was something.
    bool show(std::uint32_t car, std::size_t screen, const std::function<bool(const std::uint32_t* pixels, const std::vector<RECT>& changed)>& show);

    /// For the tests: loses this share of all packets that come in.
    void loseSome(double share);
    /// ... and how many bytes have gone out until now, for all pictures.
    std::uint64_t sent() const;

private:
    class Worker;
    std::unique_ptr<Worker> m_worker;
};

} // namespace blurcef
