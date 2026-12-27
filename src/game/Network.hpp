#pragma once
// A race over the players' own network: who is there, and which car is whose. Only what the plugin needs. The comments say where each
// thing is.

#include "game/Cars.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace blur {

/// The cars of a race, on the track. On every PC they stand here in another order.
struct Race {
    struct Entry {
        std::uint32_t vehicle; ///< the number behind which it is, see kVehicle
        std::byte unknown04[12];
    };
    std::byte unknown000[0x64];
    Entry cars[19];  // 064
    std::byte unknown194[0xC];
    int count;       // 1A0
};
static_assert(sizeof(Race::Entry) == 16 && offsetof(Race, count) == 0x1A0);

/// Who drives them, in the same order.
struct Grid {
    struct Entry {
        std::byte unknown000[0x423];
        std::uint8_t player; // 423  the number of its player, or one of its own
        std::uint8_t mover;  // 424  a computer's car: the player on whose PC it moves. 0: it is a player's own
        std::byte unknown425[0x11B];
    };
    static_assert(sizeof(Entry) == 0x540);

    std::byte unknown000[0x298];
    std::uint32_t count; // 298
    std::byte unknown29C[4];
    Entry cars[20];      // 2A0
};
static_assert(offsetof(Grid, count) == 0x298 && offsetof(Grid, cars) == 0x2A0 && offsetof(Grid::Entry, player) == 0x423 && offsetof(Grid::Entry, mover) == 0x424);

/// Calls callable(vehicle, player) for each car that belongs to a player and not to the computer.
template <class Callable>
void forEachPlayersCar(Callable&& callable)
{
    constexpr std::uintptr_t kSceneInGame = 0xC90, kWorldInScene = 0x30, kRaceInWorld = 0xA10, kGridInRules = 8;
    const auto next = [](const std::byte* from, std::uintptr_t offset) { return from != nullptr ? *reinterpret_cast<const std::byte* const*>(from + offset) : nullptr; };
    const auto* const game = *reinterpret_cast<const std::byte* const*>(address::kGame);
    const auto* const race = reinterpret_cast<const Race*>(next(next(next(game, kSceneInGame), kWorldInScene), kRaceInWorld));
    const auto* const rules = *reinterpret_cast<const std::byte* const*>(address::kRules);
    if (race == nullptr || rules == nullptr)
        return;
    const auto* const grid = reinterpret_cast<const Grid*>(rules + kGridInRules);
    const int count = std::min({race->count, static_cast<int>(grid->count), 19});
    for (int place = 0; place < count; ++place) {
        const Vehicle* const vehicle = vehicleOf(race->cars[place].vehicle);
        if (vehicle != nullptr && vehicle->drawn != nullptr && grid->cars[place].player != 0 && grid->cars[place].mover == 0)
            callable(*vehicle, grid->cars[place].player);
    }
}

/// Somebody in the session.
struct NetPlayer {
    struct Place {
        std::array<std::uint8_t, 4> ip; ///< all 0: there is none
        std::uint8_t port[2];
    };

    std::byte unknown000[4];
    NetPlayer* next;         // 004
    std::byte unknown008[4];
    Place places[3];         // 00C  his PC in its own networks
    std::byte unknown01E[0x23];
    std::uint8_t controller; // 041  which one he plays with. kAway: he is on another PC
    std::byte unknown042[0xA6];
    int state;               // 0E8  0: he has gone
    std::byte unknown0EC[0x30];
    std::uint8_t number;     // 11C  the same on every PC
    std::byte unknown11D[0x1B];
    std::uint32_t car;       // 138  which one he has chosen. For an add-on car of somebody else, another one stands here (BlurAddOns)

    static constexpr std::uint8_t kAway = 0xFF;
};
static_assert(offsetof(NetPlayer, places) == 0x0C && offsetof(NetPlayer, controller) == 0x41 && offsetof(NetPlayer, state) == 0xE8);
static_assert(offsetof(NetPlayer, number) == 0x11C && offsetof(NetPlayer, car) == 0x138);

struct NetSession {
    std::byte unknown00[8];
    bool isValid;       // 08
    std::byte unknown09[0xF];
    NetPlayer* players; // 18
};
static_assert(offsetof(NetSession, players) == 0x18);

/// The race's half of the network. That of a party begins in the same way.
struct NetRace {
    std::byte unknown000[0x410];
    bool isRunning;   // 410
    bool isOnline;    // 411  through servers, and not in the players' own network
    bool isInSession; // 412
};
static_assert(offsetof(NetRace, isRunning) == 0x410 && offsetof(NetRace, isOnline) == 0x411 && offsetof(NetRace, isInSession) == 0x412);

/// The players who have met in their own network, or null. Online it is null as well: there the plugin does nothing with others.
inline const NetSession* sessionInLan()
{
    const auto* race = *reinterpret_cast<const NetRace* const*>(address::kNetRace);
    const auto* party = *reinterpret_cast<const NetRace* const*>(address::kNetParty);
    const auto* session = *reinterpret_cast<const NetSession* const*>(address::kNetSession);
    const bool isLan = *reinterpret_cast<const bool*>(address::kNetRunning) && race != nullptr && race->isInSession && !race->isOnline && (party == nullptr || !party->isOnline);
    return isLan && session != nullptr && session->isValid ? session : nullptr;
}

template <class Callable>
void forEachPlayer(const NetSession& session, Callable&& callable)
{
    constexpr int kMost = 64; // the list is never that long
    int count = 0;
    for (const NetPlayer* player = session.players; player != nullptr && count < kMost; player = player->next, ++count)
        if (player->state != 0)
            callable(*player);
}

} // namespace blur
