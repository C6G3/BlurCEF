#pragma once
// What a car looks like in the game's memory: only what the pages get to know. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

using blurcef::Frame;
using blurcef::Vec3;

/// How a lamp is drawn.
struct Lamp {
    static constexpr int kLamp = 5;

    std::byte unknown00[0x10];
    int kind;        // 10  kLamp: it is one
    std::byte unknown14[4];
    float colour[3]; // 18  its shaders don't use it
};
static_assert(offsetof(Lamp, kind) == 0x10 && offsetof(Lamp, colour) == 0x18);

/// A part of a car that is being drawn.
struct Part {
    std::byte unknown000[0xDC];
    Lamp* lamp;             // 0DC  or how something else is drawn: see Lamp::kind
    std::byte unknown0E0[0x18];
    const void* element;    // 0F8  null: the car hasn't got this part
    std::byte unknown0FC[0x88];
};
static_assert(sizeof(Part) == 0x184 && offsetof(Part, lamp) == 0xDC && offsetof(Part, element) == 0xF8);

/// All parts of a kind (door, brake light), by their place (left, right).
struct PartsOfKind {
    Part places[16];
    std::byte unknown1840[4];
};
static_assert(sizeof(PartsOfKind) == 0x1844);

/// What is drawn of a car. The game fills in the numbers whenever its physics have moved the car (0x0044A630).
struct DrawnCar {
    std::byte unknown000[0x50];
    Frame frame;         // 050  where it is in the world
    std::byte unknown080[0x18];
    Vec3 velocity;       // 098  metres per second, in the world
    std::byte unknown0A4[0x24];
    std::int8_t gear;    // 0C8  -1 is reverse
    std::byte unknown0C9[3];
    float revs;          // 0CC  per minute
    float revLimit;      // 0D0
    float throttle;      // 0D4  0 to 1
    float brake;         // 0D8
    float milesPerHour;  // 0DC
    float speed;         // 0E0  metres per second
    float steering;      // 0E4
    bool isHandbrakeOn;  // 0E8
    std::byte unknown0E9[3];
    bool hasLowBeam;     // 0EC
    std::byte unknown0ED[3];
    bool hasTailLights;  // 0F0
    std::byte unknown0F1;
    bool hasHighBeam;    // 0F2
    bool isOnTheGround;  // 0F3  with all wheels
    std::byte unknown0F4[0xB4];
    PartsOfKind parts[37]; // 1A8
};
static_assert(offsetof(DrawnCar, frame) == 0x50 && offsetof(DrawnCar, velocity) == 0x98 && offsetof(DrawnCar, gear) == 0xC8);
static_assert(offsetof(DrawnCar, revs) == 0xCC && offsetof(DrawnCar, steering) == 0xE4 && offsetof(DrawnCar, isOnTheGround) == 0xF3);
static_assert(offsetof(DrawnCar, parts) == 0x1A8);

/// A car on the track.
struct Vehicle {
    std::byte unknown000[0x228];
    DrawnCar* drawn;      // 228
    std::byte unknown22C[0xA4];
    std::uint32_t number; // 2D0  which car it is
};
static_assert(offsetof(Vehicle, drawn) == 0x228 && offsetof(Vehicle, number) == 0x2D0);

inline const Vehicle* vehicleOf(std::uint32_t handle)
{
    return reinterpret_cast<const Vehicle*(__cdecl*)(const std::uint32_t*)>(address::kVehicle)(&handle);
}

/// How fast time goes for the cars. The cameras get real seconds.
inline float speedOfTime()
{
    const auto game = *reinterpret_cast<const std::uintptr_t*>(address::kGame);
    const float speed = game != 0 ? *reinterpret_cast<const float*>(game + address::kSpeedInGame) : 1;
    return speed > 0 && speed <= 10 ? speed : 1;
}

} // namespace blur
