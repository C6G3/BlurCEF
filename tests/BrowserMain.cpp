// Plays the game's part: starts the browser, shows it a page, feeds it a made-up drive, and looks at the pictures that come back.
// A second page tries to get what it mustn't have.
//
//   browser_test <folder with BlurCef.exe> <folder with gauges.html and hostile.html> <file for the last picture>
//   ... start                                   only says how long the first picture takes. Has to come first

#include "Electrics.hpp"
#include "Help.hpp"
#include "Settings.hpp"

#include <algorithm>
#include <cmath>

namespace {

using Clock = std::chrono::steady_clock;

struct Copy {
    std::uint32_t width, height;
    std::vector<std::uint32_t> pixels = std::vector<std::uint32_t>(std::size_t{width} * height);
    int pictures = 0;
    double changed = 0;

    bool take(const std::uint32_t* from, const RECT& part)
    {
        for (LONG y = part.top; y < part.bottom; ++y)
            std::copy_n(from + static_cast<std::size_t>(y) * width + part.left, part.right - part.left, pixels.data() + static_cast<std::size_t>(y) * width + part.left);
        ++pictures;
        changed += static_cast<double>(part.right - part.left) * (part.bottom - part.top) / width / height;
        return true;
    }
};

} // namespace

int wmain(int count, wchar_t** words)
{
    if (count < 4)
        return 1;
    timeBeginPeriod(1); // otherwise "sleep for 15 ms" takes 23
    const bool onlyStart = count > 4;
    blurcef::openLog(std::filesystem::path(words[3]).replace_extension(L".log"));
    Listener listener({words[2]});
    auto& browser = *new blurcef::Browser(words[1], listener);
    check(browser.isInstalled(), "the browser is there");

    // A drive of twelve seconds, with a picture of the game every 16 ms.
    constexpr std::uint32_t kSize = 1024;
    Copy dash{kSize, kSize};
    const auto began = Clock::now();
    const std::uint32_t page = browser.open("blurcef://car1/gauges.html", {.width = kSize, .height = kSize, .perSecond = 30, .scale = 1});
    std::vector<std::uint32_t> pages{page};
    const auto tellAll = [&](const blurcef::CarNow& now) {
        for (const std::uint32_t one : pages)
            browser.tell(one, now);
    };
    double firstPicture = 0, spent = 0, worst = 0;
    int rounds = 0, late = 0;
    blurcef::CarNow car{};
    car.car = 1;
    car.revLimit = 7000;
    car.onGround = car.engine = car.lights = car.highBeam = 1;
    while (Clock::now() - began < std::chrono::seconds(onlyStart ? 90 : 12)) {
        const double time = std::chrono::duration<double>(Clock::now() - began).count();
        const double kmh = std::max(0.0, 400 * (1 - std::exp(-(time - 3) / 5)));
        car.time = time;
        car.speed = static_cast<float>(kmh / 3.6);
        car.gear = 1 + static_cast<int>(kmh / 70);
        car.revs = static_cast<float>(1000 + 5900 * std::fmod(kmh, 70) / 70);
        car.throttle = 1;
        car.ahead = static_cast<float>(400 / 5 * std::exp(-(time - 3) / 5) / 3.6 / 9.81);
        const auto before = Clock::now();
        if (rounds % 2 == 0)
            tellAll(car);
        const bool isNew = browser.update(page, [&](const std::uint32_t* pixels, const RECT& part) { return dash.take(pixels, part); });
        const double took = std::chrono::duration<double, std::milli>(Clock::now() - before).count();
        spent += took;
        worst = std::max(worst, took);
        if (isNew && firstPicture == 0)
            firstPicture = time;
        if (onlyStart && firstPicture > 0) {
            std::printf("       the first picture after %.2f s\n", firstPicture);
            std::fflush(stdout);
            browser.tell(page, "remember", "\"until next time\"");
            for (int i = 0; i < 100 && listener.last("noted") == "(nothing)"; ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            ExitProcess(0); // the game ends right after that
        }
        late += isNew && time > 6;
        ++rounds;
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    std::printf("       the first picture after %.1f s; then %.1f per second, %.0f %% of each new; the game draws %.0f, and spends %.2f ms on it, at most %.1f\n", firstPicture, late / 6.0,
                100 * dash.changed / std::max(dash.pictures, 1), rounds / 12.0, spent / rounds, worst);
    check(firstPicture > 0 && firstPicture < 8, "a page comes to the game");
    check(listener.last("remembered") == "\"until next time\"", "it still knows what it was told right before the last game ended");
    const bool isBorrowed = GetEnvironmentVariableA("CI", nullptr, 0) > 0; // a PC of GitHub's has little time for this
    check(late / 6.0 > (isBorrowed ? 5 : 24), "thirty pictures per second");
    check(std::ranges::count_if(dash.pixels, [](std::uint32_t pixel) { return pixel >> 24 != 0; }) > kSize * kSize / 50, "something is on it");
    std::ofstream(words[3], std::ios::binary).write(reinterpret_cast<const char*>(dash.pixels.data()), static_cast<std::streamsize>(dash.pixels.size() * 4));

    // The two materials. A mark at 100 km/h on the big dial is print with lamps behind it, a number on the left is a display.
    const auto brightest = [&](int left, int top, int right, int bottom) {
        std::uint32_t colour = 0, glow = 0;
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x) {
                const std::uint32_t pixel = dash.pixels[static_cast<std::size_t>(y) * kSize + static_cast<std::size_t>(x)];
                colour = std::max({colour, pixel & 0xFF, pixel >> 8 & 0xFF, pixel >> 16 & 0xFF});
                glow = std::max(glow, pixel >> 24);
            }
        return std::pair(colour, glow);
    };
    const auto letPass = [&](double seconds) {
        for (int i = 0; i < seconds * 60; ++i) {
            car.time += 1 / 60.0;
            tellAll(car);
            browser.update(page, [&](const std::uint32_t* pixels, const RECT& part) { return dash.take(pixels, part); });
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    };
    const auto dial = [&] { return brightest(12, 730, 60, 760); };
    const auto display = [&] { return brightest(640, 810, 850, 890); };
    check(dial() == std::pair(255u, 255u) && display() == std::pair(255u, 255u), "with engine and lights on both glow");
    car.lights = 0;
    letPass(0.2);
    check(dial().second > 20 && dial().second < 235, "the lamps go out softly");
    letPass(0.8);
    constexpr auto kPrint = std::pair(255u, 26u); // white, with just enough light to be read in the shade
    check(dial() == kPrint, "without lights the dial doesn't glow, but it can still be read");
    check(display() == std::pair(255u, 255u), "... and the display doesn't mind");
    car.engine = 0;
    letPass(1);
    check(display() == std::pair(0u, 255u), "without the engine the display is dark glass");
    check(dial() == kPrint, "... and the dial doesn't mind");
    car.engine = car.lights = 1;
    letPass(1);
    check(dial() == std::pair(255u, 255u) && display() == std::pair(255u, 255u), "both come back");

    // Nobody looks: nothing is drawn.
    browser.setRate(page, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    browser.update(page, [&](const std::uint32_t* pixels, const RECT& part) { return dash.take(pixels, part); });
    int unseen = 0;
    for (int i = 0; i < 60; ++i) {
        car.speed += 1;
        tellAll(car);
        unseen += browser.update(page, [&](const std::uint32_t* pixels, const RECT& part) { return dash.take(pixels, part); });
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    check(unseen <= 1, "a screen that nobody sees costs nothing");

    // The hostile page.
    Copy other{64, 64};
    const std::uint32_t enemy = browser.open("blurcef://car1/hostile.html", {.width = 64, .height = 64, .perSecond = 10, .scale = 1, .isWindow = 0, .glow = blurcef::Glow::Lights});
    pages.push_back(enemy);
    const auto isDone = [&] { return listener.last("done") != "(nothing)"; };
    for (int i = 0; i < 400 && !isDone(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    check(isDone(), "the second page has tried everything");
    std::this_thread::sleep_for(std::chrono::seconds(1)); // it also tries to leave
    browser.tell(enemy, "question", R"({"text": "Größe \u00e4", "number": 42})");
    std::this_thread::sleep_for(std::chrono::milliseconds(800));
    browser.update(enemy, [&](const std::uint32_t* pixels, const RECT& part) { return other.take(pixels, part); });
    check(other.pixels[0] == 0xFF0B2137, "it is still on its screen, in its own colour, #123456, as the game needs it (Shade.cpp)");
    car.lights = 0;
    letPass(1);
    browser.update(enemy, [&](const std::uint32_t* pixels, const RECT& part) { return other.take(pixels, part); });
    check(other.pixels[0] >> 24 == 26, "a whole screen can be print, with one line in the car's ini");
    for (const auto& [from, name, value] : listener.said()) {
        if (name == "got")
            check(value == R"(["a file of its own","read"])", "it got " + value);
        else if (name == "refused")
            check(value.find("a file of its own") == std::string::npos, "it was refused " + value);
    }
    check(listener.last("answer").find("42") != std::string::npos, "a script asks, the page answers");

    // The values that pages share with scripts and other plugins. Here the test says what is in there.
    const std::uint32_t sharing = browser.open("blurcef://car1/electrics.html", {.width = 64, .height = 64, .perSecond = 10, .scale = 1});
    const auto hears = [&](const std::string& name) {
        for (int i = 0; i < 100 && listener.last(name) == "(nothing)"; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return listener.last(name);
    };
    check(hears(blurcef::Electrics::kName) == "null", "a new page asks for the values that all share");
    listener.forget();
    browser.tell(sharing, blurcef::Electrics::kName, R"({"gear":3,"hazard":false,"old":1,"roof":{"open":true}})");
    browser.tell(sharing, blurcef::Electrics::kName, R"({"gear":4})");
    browser.tell(sharing, blurcef::Electrics::kName, R"({"done":true})");
    check(hears("heard") == "[3,4]", "it hears of every change");
    check(hears("read") == R"([true,"none","gone",true,2])", "it reads what is there, also in tables, and what it has written itself");
    std::string written;
    for (const auto& [from, name, value] : listener.said())
        if (name == blurcef::Electrics::kName)
            written += value;
    check(written.find(R"("twice":8)") != std::string::npos && written.find(R"("menu":{"colour":"00A8FF","list":[1,2]})") != std::string::npos
              && written.find(R"("hazard":true)") != std::string::npos && written.find(R"("old":null)") != std::string::npos,
          "the others hear what it has written, and what it has taken out: " + written);

    int complaints = 0;
    const auto screens = blurcef::screensIn("[Screen A]\nTexture=a\nPage=a.html\nPlace=outside\n[Screen B]\nTexture=b\nPage=b.html\nPlace=roof\n", [&](const std::string&) { ++complaints; });
    check(screens.size() == 2 && screens[0].isOutside && !screens[1].isOutside && complaints == 1, "a page can be on a lamp outside");
    std::printf("       files asked for:");
    for (const std::string& file : listener.asked())
        std::printf(" %s;", file.c_str());
    std::printf("\n");
    finish();
}
