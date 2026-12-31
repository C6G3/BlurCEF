#include "CarScreens.hpp"

#include "AddOn.hpp"
#include "Glow.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <stdexcept>

namespace blurcef {
namespace {

using namespace std::chrono_literals;

constexpr float kInside = 1.6f; ///< metres from the middle of the car: whoever looks from there sits in it
constexpr float kBeside = 4;    ///< ... and from there one can still look into it
constexpr std::uint32_t kFromBeside = 6; ///< pictures per second are enough there
constexpr std::uint16_t kPort = 20106; ///< for UDP. BlurAddOns has the one before

ScreenLook lookOf(const ScreenSetup& setup) { return {setup.texture, static_cast<std::uint16_t>(setup.width), static_cast<std::uint16_t>(setup.height), setup.brightness}; }

CarNow numbersOf(const CarData& car, double time)
{
    return {.time = time,
            .car = car.car,
            .speed = car.speed,
            .revs = car.revs,
            .revLimit = car.revLimit,
            .gear = car.gear,
            .throttle = car.throttle,
            .brake = car.brake,
            .steering = car.steering,
            .right = car.acceleration.x,
            .up = car.acceleration.y,
            .ahead = car.acceleration.z,
            .engine = car.isEngineOn,
            .lights = car.hasLights,
            .highBeam = car.hasHighBeam,
            .handbrake = car.isHandbrakeOn,
            .onGround = car.isOnTheGround,
            .x = car.place.x,
            .y = car.place.y,
            .z = car.place.z,
            .heading = car.heading};
}

/// So that Glow.cpp tells the lamps of the player's car from those of all others.
void markLamps(const blur::DrawnCar& car)
{
    for (const blur::PartsOfKind& kind : car.parts)
        for (const blur::Part& part : kind.places)
            if (part.element != nullptr && part.lamp != nullptr && part.lamp->kind == blur::Lamp::kLamp)
                part.lamp->colour[2] = kOwnLamp;
}

bool isSame(const std::string& a, const std::string& b)
{
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

} // namespace

void CarScreens::readCars()
{
    const int count = *reinterpret_cast<const int*>(blur::address::kCarCount);
    if (count == m_carCount)
        return;
    m_carCount = count;
    m_wanted.clear();
    const auto* const* cars = *reinterpret_cast<const std::uint32_t* const* const*>(blur::address::kCars);
    for (int i = 0; i < count; ++i) {
        const std::uint32_t number = cars[i][blur::address::kNumberInCar / 4];
        const std::optional<std::string> ini = fileOfAddOn(number, "BlurCef.ini");
        if (!ini)
            continue;
        for (ScreenSetup& setup : screensIn(*ini, [&](const std::string& problem) { warning("BlurCef.ini of car {}: {}.", number, problem); })) {
            info("Car {}: \"{}\" shows {}, {} x {}, {} times per second.", number, setup.texture, setup.page, setup.width, setup.height, setup.perSecond);
            m_wanted.push_back({number, std::move(setup)});
        }
    }
}

/// Every page needs some memory. Who looks at one car after the other in the garage doesn't need them all.
void CarScreens::makeRoom()
{
    constexpr std::size_t kMost = 4;
    while (m_live.size() >= kMost) {
        const auto oldest = std::ranges::min_element(m_live, {}, &Live::used);
        info("The page on \"{}\" of car {} is closed; its last picture stays.", oldest->setup.texture, oldest->car);
        m_browser.close(oldest->page);
        forgetGlow(oldest->screen.picture());
        m_live.erase(oldest);
    }
}

void CarScreens::onTexture(blur::Texture& texture)
{
    const std::lock_guard lock(m_mutex);
    readCars();
    const auto wanted = std::ranges::find(m_wanted, texture.name.get(), [](const Wanted& one) { return std::string_view(one.setup.texture); });
    if (wanted == m_wanted.end()) {
        takeOverForOthers(texture);
        return;
    }
    if (!m_browser.isInstalled())
        return;
    const ScreenSetup& setup = wanted->setup;
    auto live = std::ranges::find_if(m_live, [&](const Live& one) { return one.car == wanted->car && one.setup.texture == setup.texture; });
    if (live != m_live.end()) {
        live->used = Clock::now();
        if (live->screen.takeOver(texture))
            setGlow(live->screen.picture(), setup.brightness, live->screen.usual());
        return;
    }
    Screen screen(static_cast<int>(setup.width), static_cast<int>(setup.height), setup.isOutside);
    if (!screen.takeOver(texture)) {
        warning("\"{}\" can't be made live.", texture.name.get());
        return;
    }
    makeRoom();
    setGlow(screen.picture(), setup.brightness, screen.usual());
    std::string page = setup.page;
    std::ranges::replace(page, '\\', '/');
    const std::uint32_t number = m_browser.open(std::format("blurcef://car{}/{}", wanted->car, page), {.width = setup.width, .height = setup.height, .perSecond = setup.perSecond, .scale = 1, .isWindow = 0, .glow = setup.glow});
    if (number == 0)
        return;
    m_live.push_back({wanted->car, setup, std::move(screen), setup.perSecond, number, Clock::now()});
    m_scripts.tell(m_live.back().forScripts(), "", "null");
}

/// It may belong to the car of somebody else. From now on it shows what his PC sends, and until then it looks as it did.
void CarScreens::takeOverForOthers(blur::Texture& texture)
{
    constexpr std::size_t kMost = 8;
    for (const ShownCar& car : m_shown) {
        const auto look = std::ranges::find(car.screens, texture.name.get(), [](const ScreenLook& one) { return std::string_view(one.texture); });
        if (look == car.screens.end() || std::ranges::find(m_wanted, car.car, &Wanted::car) != m_wanted.end()) // that car is here with its own pages
            continue;
        const auto place = static_cast<std::size_t>(look - car.screens.begin());
        auto theirs = std::ranges::find_if(m_theirs, [&](const Theirs& one) { return one.car == car.car && one.place == place && one.screen.hasSize(look->width, look->height); });
        const bool isNew = theirs == m_theirs.end();
        if (isNew) {
            while (m_theirs.size() >= kMost) {
                forgetGlow(m_theirs.front().screen.picture());
                m_theirs.pop_front();
            }
            theirs = m_theirs.insert(m_theirs.end(), {car.car, place, Screen(look->width, look->height)});
        }
        if (theirs->screen.takeOver(texture)) {
            setGlow(theirs->screen.picture(), look->brightness);
            if (isNew)
                info("LAN: \"{}\" of car {} shows what the PC of its player sends, {} x {}.", look->texture, car.car, look->width, look->height);
        } else {
            m_theirs.erase(theirs);
        }
        return;
    }
}

void CarScreens::setRate(Live& live, std::uint32_t rate)
{
    live.rate = rate;
    m_browser.setRate(live.page, rate);
}

void CarScreens::update()
{
    if (!m_isGlowing && !(m_live.empty() && m_theirs.empty()))
        m_isGlowing = keepGlowing();
    for (Live& live : m_live)
        m_browser.update(live.page, [&](const std::uint32_t* pixels, const RECT& changed) { return live.screen.show(pixels, changed); });
    m_updated = Clock::now();
}

void CarScreens::onReadyCar()
{
    // Many times per picture, and in a race onCameras() does it.
    if (Clock::now() - m_updated < 30ms)
        return;
    const std::unique_lock lock(m_mutex, std::try_to_lock);
    if (!lock)
        return;
    constexpr std::uint32_t kSeldom = 2;
    if (m_pace.sinceLast() > 1) // a menu: nobody sits in a car
        for (Live& live : m_live)
            if (live.rate != kSeldom)
                setRate(live, kSeldom);
    update();
}

void CarScreens::onCameras(const blur::Cameras& cameras, float seconds, std::uint32_t windowRate)
{
    const blur::Feed* feed = cameras.playerCount > 0 && cameras.players != nullptr ? cameras.players[0].feed : nullptr;
    const blur::Vehicle* vehicle = feed != nullptr ? blur::vehicleOf(feed->vehicle) : nullptr;
    if (vehicle == nullptr || vehicle->drawn == nullptr)
        return;
    const float passed = seconds * blur::speedOfTime();
    m_time += passed;
    const CarData car = m_instruments.read(*vehicle, passed);
    const std::lock_guard lock(m_mutex);
    const auto began = Clock::now();
    m_player = car.car;
    const std::uint32_t pace = m_pace.next();
    const Vec3 eye = feed->shown != nullptr ? feed->shown->position : Vec3{};
    const bool isInside = feed->shown != nullptr && length(eye - vehicle->drawn->frame.place) < kInside;
    // Somebody else may look at the player's car while he sits in another one. Then its pages go on, with its own numbers.
    const Watched watched = watchedByOthers();
    const bool isElsewhere = watched.vehicle != nullptr && watched.vehicle != vehicle;
    const CarData other = isElsewhere ? m_watchedInstruments.read(*watched.vehicle, passed) : CarData{};
    const auto isTime = [&](Clock::time_point last, std::uint32_t perSecond) { return perSecond > 0 && began - last >= std::chrono::duration<double>(0.9 / perSecond); };
    if (std::ranges::any_of(m_live, [&](const Live& live) { return live.setup.isOutside && live.car == car.car; }))
        markLamps(*vehicle->drawn);
    bool isSeen = feed->shown != nullptr && lookAtOthers(eye);
    for (Live& live : m_live) {
        const bool isHis = live.car == car.car, isWatched = watched.vehicle != nullptr && live.car == watched.vehicle->number;
        // From outside one hardly sees a dashboard.
        const std::uint32_t forHim = isHis ? (isInside || live.setup.isOutside ? 60 : 10) : 0, forOthers = isWatched ? watched.perSecond : 0;
        const std::uint32_t wanted = std::min({live.setup.perSecond, pace, std::max(forHim, forOthers)});
        if (Pace::isWorthIt(live.rate, wanted) || (wanted == live.setup.perSecond && live.rate != wanted))
            setRate(live, wanted);
        if (wanted == 0)
            continue;
        live.used = began;
        isSeen = true;
        if (isTime(live.told, live.rate)) {
            live.told = began;
            m_browser.tell(live.page, numbersOf(isHis ? car : other, m_time));
        }
    }
    if (isTime(m_told, windowRate)) {
        m_told = began;
        m_browser.tell(kAllPages, numbersOf(car, m_time));
    }
    if (!isSeen)
        return;
    update();
}

// With others in a local network ------------------------------------------------------------------------

/// The car of a player here that somebody else looks at just now.
CarScreens::Watched CarScreens::watchedByOthers() const
{
    Watched watched;
    std::uint8_t whose = 0;
    if (m_stream != nullptr)
        for (const std::uint8_t player : m_here)
            if (const std::uint32_t perSecond = m_stream->wantedOf(player); perSecond > watched.perSecond) {
                watched.perSecond = perSecond;
                whose = player;
            }
    if (watched.perSecond > 0)
        blur::forEachPlayersCar([&](const blur::Vehicle& vehicle, std::uint8_t player) {
            if (player == whose)
                watched.vehicle = &vehicle;
        });
    return watched;
}

/// Asks for the pictures of the car next to the camera, when it is one of theirs, and shows what has come. Returns whether there is such a car.
bool CarScreens::lookAtOthers(const Vec3& eye)
{
    if (m_stream == nullptr || m_theirs.empty())
        return false;
    float nearest = kBeside;
    std::uint32_t car = 0;
    std::uint8_t owner = 0;
    blur::forEachPlayersCar([&](const blur::Vehicle& vehicle, std::uint8_t player) {
        const float away = length(eye - vehicle.drawn->frame.place);
        if (away >= nearest || std::ranges::find(m_theirs, vehicle.number, &Theirs::car) == m_theirs.end())
            return;
        nearest = away;
        car = vehicle.number;
        owner = player;
    });
    if (car == 0)
        return false;
    m_stream->watch(owner, car, nearest < kInside ? Stream::kMostPerSecond : kFromBeside);
    for (Theirs& theirs : m_theirs)
        if (theirs.car == car)
            m_stream->show(car, theirs.place, [&](const std::uint32_t* pixels, const std::vector<RECT>& changed) { return theirs.screen.show(pixels, changed); });
    return true;
}

void CarScreens::onNetwork()
{
    const auto now = Clock::now();
    if (now - m_met < 250ms)
        return;
    m_met = now;
    const std::lock_guard lock(m_mutex);
    if (const blur::NetSession* session = blur::sessionInLan())
        meetOthers(*session);
    else
        leaveOthers();
}

void CarScreens::meetOthers(const blur::NetSession& session)
{
    if (!std::exchange(m_isAsked, true) && m_isTogether()) {
        try {
            m_stream = std::make_unique<Stream>(Address{{}, kPort}, [this](std::uint32_t page, std::uint32_t& known, const auto& look) { return m_browser.look(page, known, look); });
        } catch (const std::runtime_error& error) {
            warning("LAN: {}. The screens of the players' cars stand still for each other.", error.what());
        }
    }
    if (m_stream == nullptr)
        return;
    readCars();
    m_here.clear();
    std::vector<Address> others;
    std::vector<ShownCar> ours;
    blur::forEachPlayer(session, [&](const blur::NetPlayer& player) {
        if (player.controller == blur::NetPlayer::kAway) {
            for (const blur::NetPlayer::Place& place : player.places)
                if (place.ip != decltype(place.ip){})
                    others.push_back({place.ip, kPort});
            return;
        }
        m_here.push_back(player.number);
        ShownCar& car = ours.emplace_back(ShownCar{.player = player.number, .car = player.car});
        for (const Wanted& wanted : m_wanted) {
            const ScreenLook look = lookOf(wanted.setup);
            if (wanted.car != player.car || wanted.setup.isOutside || !m_browser.isInstalled() || !Stream::canSend(look) || car.screens.size() >= Stream::kMostScreens)
                continue;
            const auto live = std::ranges::find_if(m_live, [&](const Live& one) { return one.car == wanted.car && one.setup.texture == wanted.setup.texture; });
            car.screens.push_back(look);
            car.pages.push_back(live != m_live.end() ? live->page : 0);
        }
    });
    m_stream->update(std::move(others), std::move(ours));
    m_shown = m_stream->theirs();
}

void CarScreens::leaveOthers()
{
    m_isAsked = false;
    if (m_stream == nullptr)
        return;
    m_stream.reset();
    m_here.clear();
    m_shown.clear();
    for (const Theirs& theirs : m_theirs)
        forgetGlow(theirs.screen.picture());
    m_theirs.clear();
}

std::vector<ScreenOfCar> CarScreens::all()
{
    const std::lock_guard lock(m_mutex);
    std::vector<ScreenOfCar> result;
    for (const Live& live : m_live)
        result.push_back(live.forScripts());
    return result;
}

std::optional<ScreenOfCar> CarScreens::find(std::uint32_t page)
{
    const std::lock_guard lock(m_mutex);
    const auto live = std::ranges::find(m_live, page, &Live::page);
    return live != m_live.end() ? std::optional(live->forScripts()) : std::nullopt;
}

std::uint32_t CarScreens::pageOf(const std::string& name, std::uint32_t car)
{
    const std::lock_guard lock(m_mutex);
    const auto live = std::ranges::find_if(m_live, [&](const Live& one) { return one.car == m_player && (car == 0 || car == m_player) && isSame(one.setup.name, name); });
    return live != m_live.end() ? live->page : 0;
}

} // namespace blurcef
