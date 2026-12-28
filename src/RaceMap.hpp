#pragma once
// Tells all pages about the roads of each race: BlurCef.on("map", map => ...).

#include "Browser.hpp"
#include "game/Race.hpp"

namespace blurcef {

class RaceMap {
public:
    explicit RaceMap(Browser& browser) : m_browser(browser) {}

    /// Once per picture of a race.
    void update();

private:
    Browser& m_browser;
    const blur::Route* m_route = nullptr; ///< the pages know this one
};

} // namespace blurcef
