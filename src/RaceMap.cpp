#include "RaceMap.hpp"

#include "Log.hpp"
#include "Map.hpp"
#include "game/Files.hpp"

#include <format>
#include <optional>
#include <string>

namespace blurcef {

void RaceMap::update()
{
    const blur::Route* const route = blur::routeNow();
    if (route == nullptr || route == m_route || !m_browser.isInstalled())
        return;
    m_route = route;
    const blur::City* const city = route->city();
    std::string map = "null";
    if (city != nullptr && city->name != nullptr && route->name != nullptr) {
        if (const std::optional<std::string> file = blur::contentOf(std::format(R"(Ui\Data\ipf\MiniMap\{}_game.ipf)", city->name)))
            map = mapForPages(*file, route->name, {city->left, city->bottom, city->right, city->top});
        if (map != "null")
            info("{}: the pages have its map, {} KB.", route->name, map.size() / 1024);
    }
    m_browser.tellAll("map", map);
}

} // namespace blurcef
