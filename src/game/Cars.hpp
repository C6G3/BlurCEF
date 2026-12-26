#pragma once
// What a car looks like in the game's memory: only what the pages get to know. The comments say where each thing is.

#include "Math.hpp"
#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

using blurcef::Frame;
using blurcef::Vec3;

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
};
static_assert(offsetof(DrawnCar, frame) == 0x50 && offsetof(DrawnCar, velocity) == 0x98 && offsetof(DrawnCar, gear) == 0xC8);
static_assert(offsetof(DrawnCar, revs) == 0xCC && offsetof(DrawnCar, steering) == 0xE4 && offsetof(DrawnCar, isOnTheGround) == 0xF3);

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
