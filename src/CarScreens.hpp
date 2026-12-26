#pragma once
// Connects the screens and dials of the cars with the running game and with the browser.

#include "Browser.hpp"
#include "CarData.hpp"
#include "Pace.hpp"
#include "Screen.hpp"
#include "Scripts.hpp"
#include "Settings.hpp"
#include "game/Cameras.hpp"
#include "game/Textures.hpp"

#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace blurcef {

class CarScreens {
public:
    CarScreens(Browser& browser, const Scripts& scripts) : m_browser(browser), m_scripts(scripts) {}

    /// The game has read a texture of a 3D model. That happens on a thread of its own.
    void onTexture(blur::Texture& texture);

    /// The game has moved its cameras for the next picture of a race. Tells all pages about the player's car, for the windows at least
    /// `windowRate` times per second.
    void onCameras(const blur::Cameras& cameras, float seconds, std::uint32_t windowRate);

    /// The game gets a car ready for its next picture, in a race or in a menu.
    void onReadyCar();

    /// All screens that are live now.
    std::vector<ScreenOfCar> all();
    /// The one with this number.
    std::optional<ScreenOfCar> find(std::uint32_t page);
    /// The page on the screen of this name in the player's car, or 0. `car`: only when he has this one. 0: any.
    std::uint32_t pageOf(const std::string& name, std::uint32_t car);

private:
    using Clock = std::chrono::steady_clock;

    /// A screen that is live.
    struct Live {
        std::uint32_t car;
        ScreenSetup setup;
        Screen screen;
        std::uint32_t rate;      ///< pictures per second at the moment
        std::uint32_t page = 0;
        Clock::time_point used{}; ///< when the player had this car the last time

        ScreenOfCar forScripts() const { return {page, car, setup.name, setup.script}; }
    };
    struct Wanted {
        std::uint32_t car;
        ScreenSetup setup;
    };

    void readCars();
    void makeRoom();
    void update();
    void setRate(Live& live, std::uint32_t rate);

    Browser& m_browser;
    const Scripts& m_scripts;
    std::mutex m_mutex;
    int m_carCount = 0;            ///< how many cars the game knew when the add-ons were asked
    std::vector<Wanted> m_wanted;  ///< the screens of all add-on cars
    std::list<Live> m_live;
    bool m_isGlowing = false;      ///< keepGlowing() has been called
    Instruments m_instruments;
    double m_time = 0;             ///< seconds that have passed in the game
    std::uint32_t m_player = 0;    ///< the player's car, in the last race
    Pace m_pace;
    Clock::time_point m_updated{}, m_told{}, m_traced{};
    int m_pictures = 0;            ///< of the game, since m_traced
    float m_spent = 0;             ///< milliseconds in here, since m_traced
};

} // namespace blurcef
