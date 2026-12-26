#include "CarScreens.hpp"

#include "AddOn.hpp"
#include "Glow.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <cctype>
#include <format>

namespace blurcef {
namespace {

using namespace std::chrono_literals;

constexpr float kInside = 1.6f; ///< metres from the middle of the car: whoever looks from there sits in it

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
            .onGround = car.isOnTheGround};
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
    if (wanted == m_wanted.end() || !m_browser.isInstalled())
        return;
    const ScreenSetup& setup = wanted->setup;
    auto live = std::ranges::find_if(m_live, [&](const Live& one) { return one.car == wanted->car && one.setup.texture == setup.texture; });
    if (live != m_live.end()) {
        live->used = Clock::now();
        if (live->screen.takeOver(texture))
            setGlow(live->screen.picture(), setup.brightness);
        return;
    }
    Screen screen(static_cast<int>(setup.width), static_cast<int>(setup.height));
    if (!screen.takeOver(texture)) {
        warning("\"{}\" can't be made live.", texture.name.get());
        return;
    }
    makeRoom();
    setGlow(screen.picture(), setup.brightness);
    std::string page = setup.page;
    std::ranges::replace(page, '\\', '/');
    const std::uint32_t number = m_browser.open(std::format("blurcef://car{}/{}", wanted->car, page), {.width = setup.width, .height = setup.height, .perSecond = setup.perSecond, .scale = 1, .isWindow = 0, .glow = setup.glow});
    if (number == 0)
        return;
    m_live.push_back({wanted->car, setup, std::move(screen), setup.perSecond, number, Clock::now()});
    m_scripts.tell(m_live.back().forScripts(), "", "null");
}

void CarScreens::setRate(Live& live, std::uint32_t rate)
{
    live.rate = rate;
    m_browser.setRate(live.page, rate);
}

void CarScreens::update()
{
    if (!m_isGlowing && !m_live.empty())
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
    const bool isInside = feed->shown != nullptr && length(feed->shown->position - vehicle->drawn->frame.place) < kInside;
    bool isSeen = false;
    std::uint32_t fastest = windowRate;
    for (Live& live : m_live) {
        const bool isHis = live.car == car.car;
        // From outside one hardly sees a dashboard.
        const std::uint32_t wanted = isHis ? std::min({live.setup.perSecond, pace, isInside ? 60u : 10u}) : 0;
        if (Pace::isWorthIt(live.rate, wanted) || (wanted == live.setup.perSecond && live.rate != wanted))
            setRate(live, wanted);
        if (isHis)
            live.used = began;
        isSeen = isSeen || isHis;
        fastest = std::max(fastest, live.rate);
    }
    if (fastest > 0 && began - m_told >= std::chrono::duration<double>(0.9 / fastest)) {
        m_told = began;
        m_browser.tell(numbersOf(car, m_time));
    }
    if (!isSeen)
        return;
    update();
    ++m_pictures;
    m_spent += std::chrono::duration<float, std::milli>(m_updated - began).count();
    if (m_updated - m_traced > 5s) {
        info("{:.0f} km/h, {:.0f} revs, gear {}, seen from {}; {:.1f} pictures per second, {:.2f} ms of each for the screens", car.speed * 3.6f, car.revs, car.gear, isInside ? "inside" : "outside",
             m_pictures / std::chrono::duration<float>(m_updated - m_traced).count(), m_spent / static_cast<float>(m_pictures));
        m_traced = m_updated;
        m_pictures = 0;
        m_spent = 0;
    }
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
