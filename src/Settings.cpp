#include "Settings.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace blurcef {
namespace {

using settings::Group;
using settings::Node;

/// One of several words, by its letters.
template <class Value, std::size_t Count>
Value oneOf(const Node& node, const std::pair<std::string_view, Value> (&words)[Count])
{
    const std::string text = settings::textIn(node);
    std::string all;
    for (const auto& [word, value] : words) {
        if (settings::lettersOf(text) == word)
            return value;
        all += std::format("{}\"{}\"", all.empty() ? "" : " or ", word);
    }
    throw std::runtime_error("it should be " + all);
}

ScreenSetup screenIn(Group& group, std::string name)
{
    constexpr int kSmallest = 16, kLargest = 4096;
    constexpr std::pair<std::string_view, Glow> kGlows[] = {{"engine", Glow::Engine}, {"lights", Glow::Lights}, {"always", Glow::Always}};
    constexpr std::pair<std::string_view, bool> kPlaces[] = {{"inside", false}, {"outside", true}};
    ScreenSetup screen{.name = std::move(name)};
    group.read("texture", screen.texture);
    group.read("page", screen.page);
    group.with("size", [&](const Node& node) {
        const auto [width, height] = settings::numbersIn<2>(node, kSmallest, kLargest);
        screen.width = static_cast<std::uint32_t>(width);
        screen.height = static_cast<std::uint32_t>(height);
    });
    int rate = static_cast<int>(screen.perSecond);
    group.read("rate", rate, 1, 60);
    screen.perSecond = static_cast<std::uint32_t>(rate);
    group.with("glow", [&](const Node& node) { screen.glow = oneOf(node, kGlows); });
    group.read("brightness", screen.brightness, 0, 10);
    group.with("place", [&](const Node& node) { screen.isOutside = oneOf(node, kPlaces); });
    group.read("script", screen.script);
    group.finish();
    return screen;
}

} // namespace

std::vector<ScreenSetup> screensIn(const std::optional<std::string>& json, const settings::Complain& complain)
{
    std::vector<ScreenSetup> screens;
    const std::optional<Node> tree = settings::read(json, complain);
    if (!tree)
        return screens;
    Group file(&*tree, "", complain);
    Group all = file.group("screens");
    file.finish();
    for (auto& [name, group] : all.groups()) {
        ScreenSetup screen = screenIn(group, name);
        if (screen.texture.empty() || screen.page.empty())
            group.complain("it needs a \"texture\" and a \"page\"");
        else
            screens.push_back(std::move(screen));
    }
    return screens;
}

void createSettings(const std::filesystem::path& file, std::string_view first, const settings::Complain& complain)
{
    if (!first.empty() && !settings::create(file, first, complain))
        complain("it can't be written");
}

bool isTogetherIn(const std::filesystem::path& file, const settings::Complain& complain)
{
    bool isTogether = true;
    if (const std::optional<Node> tree = settings::read(settings::contentOf(file), complain)) {
        Group all(&*tree, "", complain);
        Group lan = all.group("lan");
        lan.read("together", isTogether);
        lan.finish();
        all.finish();
    }
    return isTogether;
}

} // namespace blurcef
