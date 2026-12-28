#pragma once
// Which route a race is on, as it is in the game's memory: only what the map needs. The comments say where each thing is.

#include "game/Addresses.hpp"

#include <cstddef>
#include <cstdint>

namespace blur {

/// A place with some routes in it.
struct City {
    std::byte unknown000[0x10];
    const char* name;               // 010  USA_LA_LongBeachDocks
    std::byte unknown014[0xC4];
    float left, bottom, right, top; // 0D8  what its map shows: x, z, x, z
};
static_assert(offsetof(City, name) == 0x10 && offsetof(City, left) == 0xD8);

/// Where the game keeps something that it can take away at any time. Then the number is another one.
struct Shelf {
    std::uint16_t number;
    std::byte unknown02[6];
    const std::byte* things; // 08
};
static_assert(offsetof(Shelf, things) == 8);

struct Route {
    std::byte unknown00[0x10];
    const char* name;         // 10  USA_LA_LongBeachDocks_3
    std::uint32_t number;     // 14
    std::byte unknown18[8];
    const Shelf* shelf;       // 20  its city is there
    std::uint16_t onShelf;    // 24  ... as long as the shelf has this number
    std::uint16_t place;      // 26

    const City* city() const
    {
        const bool isThere = shelf != nullptr && shelf->number == onShelf && shelf->things != nullptr;
        return isThere ? reinterpret_cast<const City*>(shelf->things + place) : nullptr;
    }
};
static_assert(offsetof(Route, number) == 0x14 && offsetof(Route, shelf) == 0x20 && offsetof(Route, place) == 0x26);

/// The route that is chosen: that of the race, once there is one. Or null.
inline const Route* routeNow()
{
    const auto rules = *reinterpret_cast<const std::uintptr_t*>(address::kRules);
    const auto* const* routes = *reinterpret_cast<const Route* const* const*>(address::kRoutes);
    if (rules == 0 || routes == nullptr)
        return nullptr;
    const std::uint32_t wanted = *reinterpret_cast<const std::uint32_t*>(rules + address::kRouteInRules);
    for (int i = 0, count = *reinterpret_cast<const int*>(address::kRouteCount); i < count; ++i)
        if (routes[i] != nullptr && routes[i]->number == wanted)
            return routes[i];
    return nullptr;
}

} // namespace blur
