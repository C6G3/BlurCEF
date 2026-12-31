#pragma once
// What an add-on car says about its screens, in its BlurCef.ini:
//
//   [Screen Dashboard]
//   Texture=chiron_glow      the picture of the 3D model that comes to life, by its name in there
//   Page=dash.html           what it shows: a page in the folder BlurCef of the add-on, with all that belongs to it
//   Size=1024 1024           how many pixels the page has. The picture of the 3D model shows all of it
//   Rate=30                  pictures per second, at most 60
//   Glow=engine              its material: engine glows as long as the engine runs, lights as long as the car's lights are on, and
//                            always whatever happens. Parts of the page can have another one: <div data-glow="lights">
//   Brightness=1             how much it glows. 2 is twice as bright
//   Place=inside             outside: it is on the outside of the car, such as a lamp. Then only the player's own car shows the page, all others of
//                            its kind keep the picture of the 3D model, and it goes on at its full rate while one looks from outside
//   Script=dash.lua          a script of the add-on that talks with the page. It needs the plugin BlurScriptHook

#include "Protocol.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace blurcef {

struct ScreenSetup {
    std::string name;    ///< Dashboard
    std::string texture; ///< chiron_glow
    std::string page;    ///< dash.html
    std::uint32_t width = 1024, height = 1024;
    std::uint32_t perSecond = 30;
    Glow glow = Glow::Engine;
    float brightness = 1;
    bool isOutside = false;
    std::string script; ///< dash.lua; empty: none
};

/// The player's own BlurCef.ini, next to the plugin: whether others in his network see the screens of his car, and he theirs (Together=1).
bool isTogetherIn(std::string_view ini, const std::function<void(const std::string&)>& complain);

/// `complain` hears about every line that makes no sense.
std::vector<ScreenSetup> screensIn(std::string_view ini, const std::function<void(const std::string&)>& complain);

} // namespace blurcef
