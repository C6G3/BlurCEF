#pragma once
// What the pages get to know about the car.

#include "game/Cars.hpp"

namespace blurcef {

struct CarData {
    std::uint32_t car = 0; ///< which car it is
    float speed = 0;       ///< metres per second
    float revs = 0;        ///< per minute
    float revLimit = 0;
    int gear = 0;          ///< -1 is reverse
    float throttle = 0;    ///< 0 to 1
    float brake = 0;
    float steering = 0;
    bool isHandbrakeOn = false;
    bool isOnTheGround = true;
    bool isEngineOn = true;
    bool hasLights = false;    ///< headlights and tail lights
    bool hasHighBeam = false;
    /// How hard the car speeds up, in g: to the right, up, forward.
    Vec3 acceleration;
    Vec3 place;
    float heading = 0; ///< degrees: 0 is towards z, 90 towards x
};

/// Reads the numbers of a car, picture by picture.
class Instruments {
public:
    /// `seconds` since the last time.
    CarData read(const blur::Vehicle& vehicle, float seconds);

private:
    std::uint32_t m_car = 0;
    Vec3 m_velocity;
    Vec3 m_acceleration;
};

} // namespace blurcef
