#pragma once
// Makes out of a page's picture what the car shows of it.
//
// The game's shader for things that glow looks at the fourth number of a pixel: 255 glows with all its might, 0 is only seen by the
// light that falls on it, like print. So there are two materials for a page, and an element says which one it is:
//
//   data-glow="engine"    a display: it glows as long as the engine runs, and is dark glass without it
//   data-glow="lights"    a printed dial with lamps behind it: it glows while the car's lights are on; otherwise one reads it by daylight
//   data-glow="always"    glows whatever happens
//
// For what says nothing, the car's BlurCef.ini has the line Glow=; without that it is "engine".
//
// It also makes up for what the game does to the colours, so that a page looks in the car as it does in a browser.

#include "Protocol.hpp"

#include "include/internal/cef_types_wrappers.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace blurcef {

/// What a part of the page glows with. Later ones lie on top.
struct Zone {
    CefRect area;
    Glow glow;
    friend bool operator==(const Zone& a, const Zone& b) { return a.area == b.area && a.glow == b.glow; }
};

/// Out of lines such as "lights 0 514 512 1024": how it glows, left, top, right and bottom. What makes no sense is left out.
std::vector<Zone> zonesFrom(std::string_view text);

class Shade {
public:
    /// `usual`: the material of what is in no zone.
    Shade(int width, int height, Glow usual);

    /// Returns whether anything is different now.
    bool setZones(std::vector<Zone> zones);

    /// How far the engine runs and the lights burn, 0 to 1. Returns whether anything looks different now.
    bool setPower(float engine, float lights);

    /// `from` and `to` are whole pictures: blue, green, red, and how much of it there is.
    void apply(const std::uint32_t* from, std::uint32_t* to, const CefRect& part) const;

private:
    int m_width, m_height;
    Glow m_usual;
    std::vector<Zone> m_zones;
    std::vector<Glow> m_glows; ///< of every pixel
    float m_engine = 1, m_lights = 1;
};

} // namespace blurcef
