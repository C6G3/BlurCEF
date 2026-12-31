#include "Settings.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <optional>

namespace blurcef {
namespace {

std::string_view trimmed(std::string_view text)
{
    constexpr std::string_view kBlank = " \t\r\n";
    const std::size_t first = text.find_first_not_of(kBlank);
    return first == std::string_view::npos ? std::string_view() : text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

std::string lowered(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

/// Some editors begin a file with that.
void skipMark(std::string_view& ini)
{
    if (ini.starts_with("\xEF\xBB\xBF"))
        ini.remove_prefix(3);
}

/// Takes everything up to `separator` off the front.
std::string_view takeUntil(std::string_view& text, char separator)
{
    const std::size_t end = std::min(text.find(separator), text.size());
    const std::string_view taken = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    return trimmed(taken);
}

std::optional<std::uint32_t> numberFrom(std::string_view text, std::uint32_t least, std::uint32_t most)
{
    std::uint32_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && value >= least && value <= most ? std::optional(value) : std::nullopt;
}

} // namespace

bool isTogetherIn(std::string_view ini, const std::function<void(const std::string&)>& complain)
{
    skipMark(ini);
    bool isTogether = true;
    while (!ini.empty()) {
        const std::string_view line = takeUntil(ini, '\n');
        if (line.empty() || line.front() == ';' || line.front() == '#' || line.front() == '[')
            continue;
        std::string_view value = line;
        const std::string key = lowered(takeUntil(value, '='));
        const std::optional<std::uint32_t> number = numberFrom(trimmed(value), 0, 1);
        if (key == "together" && number)
            isTogether = *number == 1;
        else
            complain(std::format("{} makes no sense", line));
    }
    return isTogether;
}

std::vector<ScreenSetup> screensIn(std::string_view ini, const std::function<void(const std::string&)>& complain)
{
    constexpr std::uint32_t kSmallest = 16, kLargest = 4096;
    skipMark(ini);
    std::vector<ScreenSetup> screens;
    bool isInScreen = false;
    while (!ini.empty()) {
        const std::string_view line = takeUntil(ini, '\n');
        if (line.empty() || line.front() == ';' || line.front() == '#')
            continue;
        std::string_view value = line;
        if (line.front() == '[') {
            value.remove_prefix(1);
            const std::string_view title = takeUntil(value, ']');
            isInScreen = lowered(title).starts_with("screen");
            if (isInScreen)
                screens.push_back({.name = std::string(trimmed(title.substr(6)))});
            else
                complain(std::format("[{}] is no section the plugin knows", title));
            continue;
        }
        if (!isInScreen)
            continue;
        ScreenSetup& screen = screens.back();
        const std::string key = lowered(takeUntil(value, '='));
        value = trimmed(value);
        bool isGood = !value.empty();
        if (key == "texture")
            screen.texture = value;
        else if (key == "page")
            screen.page = value;
        else if (key == "script")
            screen.script = value;
        else if (key == "size") {
            std::string_view rest = value;
            const auto width = numberFrom(takeUntil(rest, ' '), kSmallest, kLargest), height = numberFrom(trimmed(rest), kSmallest, kLargest);
            isGood = width && height;
            if (isGood) {
                screen.width = *width;
                screen.height = *height;
            }
        } else if (key == "rate") {
            const auto rate = numberFrom(value, 1, 60);
            isGood = rate.has_value();
            screen.perSecond = rate.value_or(screen.perSecond);
        } else if (key == "glow") {
            const std::string glow = lowered(value);
            isGood = glow == "engine" || glow == "lights" || glow == "always";
            if (isGood)
                screen.glow = glow == "engine" ? Glow::Engine : glow == "lights" ? Glow::Lights : Glow::Always;
        } else if (key == "brightness") {
            float brightness = 0;
            const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), brightness);
            isGood = error == std::errc() && end == value.data() + value.size() && brightness >= 0 && brightness <= 10;
            screen.brightness = isGood ? brightness : screen.brightness;
        } else if (key == "place") {
            const std::string place = lowered(value);
            isGood = place == "inside" || place == "outside";
            screen.isOutside = place == "outside";
        } else
            isGood = false;
        if (!isGood)
            complain(std::format("[Screen {}] {} makes no sense", screen.name, line));
    }
    std::erase_if(screens, [&](const ScreenSetup& screen) {
        const bool isUseless = screen.texture.empty() || screen.page.empty();
        if (isUseless)
            complain(std::format("[Screen {}] needs the lines Texture= and Page=", screen.name));
        return isUseless;
    });
    return screens;
}

} // namespace blurcef
