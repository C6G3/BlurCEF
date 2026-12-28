#include "CarData.hpp"

#include <algorithm>
#include <cmath>

namespace blurcef {

CarData Instruments::read(const blur::Vehicle& vehicle, float seconds)
{
    const blur::DrawnCar& drawn = *vehicle.drawn;
    if (m_car != vehicle.number) {
        m_car = vehicle.number;
        m_velocity = drawn.velocity;
        m_acceleration = {};
    }
    // The physics move in steps, so from one picture to the next the speed jumps or stands still. A fifth of a second evens
    // that out, and is as quick as a real display.
    if (seconds > 0) {
        constexpr float kGravity = 9.81f, kSettles = 0.2f;
        const Vec3 now = drawn.frame.axes.toLocal(drawn.velocity - m_velocity) * (1 / (seconds * kGravity));
        const float share = 1 - std::exp(-seconds / kSettles);
        m_acceleration = m_acceleration + (now - m_acceleration) * share;
        m_velocity = drawn.velocity;
    }
    const Vec3& forward = drawn.frame.axes.forward;
    return {.car = vehicle.number,
            .speed = drawn.speed,
            .revs = drawn.revs,
            .revLimit = drawn.revLimit,
            .gear = drawn.gear,
            .throttle = drawn.throttle,
            .brake = drawn.brake,
            .steering = drawn.steering,
            .isHandbrakeOn = drawn.isHandbrakeOn,
            .isOnTheGround = drawn.isOnTheGround,
            .isEngineOn = drawn.revs > 0,
            .hasLights = drawn.hasLowBeam,
            .hasHighBeam = drawn.hasHighBeam,
            .acceleration = m_acceleration,
            .place = drawn.frame.place,
            .heading = std::atan2(forward.x, forward.z) / kRadians};
}

} // namespace blurcef
