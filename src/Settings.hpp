#pragma once
// What an add-on car says about its screens, in its BlurCef.json:
//
//   { "screens": {
//       "Dashboard": {
//           "texture": "roadster_glow",  the picture of the 3D model that comes to life, by its name in there
//           "page": "dash.html",        what it shows: a page in the folder BlurCef of the add-on, with all that belongs to it
//           "size": [1024, 1024],       how many pixels the page has. The picture of the 3D model shows all of it
//           "rate": 30,                 pictures per second, at most 60
//           "glow": "engine",           its material: engine glows as long as the engine runs, lights as long as the car's lights are on, and
//                                       always whatever happens. Parts of the page can have another one: <div data-glow="lights">
//           "brightness": 1,            how much it glows. 2 is twice as bright
//           "place": "inside",          outside: it is on the outside of the car, such as a lamp. Then only the player's own car shows the page, all others
//                                       of its kind keep the picture of the 3D model, and it goes on at its full rate while one looks from outside
//           "script": "dash.lua" } } }  a script of the add-on that talks with the page. It needs the plugin BlurScriptHook

#include "Protocol.hpp"
#include "SettingsTree.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blurcef {

inline constexpr const char* kSettingsFile = "BlurCef.json";

struct ScreenSetup {
    std::string name;    ///< Dashboard
    std::string texture; ///< roadster_glow
    std::string page;    ///< dash.html
    std::uint32_t width = 1024, height = 1024;
    std::uint32_t perSecond = 30;
    Glow glow = Glow::Engine;
    float brightness = 1;
    bool isOutside = false;
    std::string script; ///< dash.lua; empty: none
};

/// `json`: the content of that file, nothing where there is none. `complain` hears about everything that makes no sense.
std::vector<ScreenSetup> screensIn(const std::optional<std::string>& json, const settings::Complain& complain);

/// The player's own file, next to the plugin: writes it when there is none yet, with this text.
void createSettings(const std::filesystem::path& file, std::string_view first, const settings::Complain& complain);
/// ... whether others in his network see the screens of his car, and he theirs.
bool isTogetherIn(const std::filesystem::path& file, const settings::Complain& complain);

} // namespace blurcef
