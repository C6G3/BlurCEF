// files_test: which files a page gets, and what the settings say. Without the browser, and without the game. BlurAddOns is only an imitation
// (FakeAddOns.cpp).

#include "PageFiles.hpp"
#include "Protocol.hpp"
#include "Settings.hpp"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace blurcef;

namespace {

int g_failed = 0;

void check(bool isGood, const char* what)
{
    std::printf("%s  %s\n", isGood ? "ok  " : "FAIL", what);
    g_failed += isGood ? 0 : 1;
}

std::uint32_t hudOf(PageFiles& files) { return files.ownerFor("hud"); }

/// What a car says about its screens, and the player about other PCs. `folder` is for this alone.
void readingSettings(const std::filesystem::path& folder)
{
    std::vector<std::string> complaints;
    const settings::Complain complain = [&](const std::string& complaint) { complaints.push_back(complaint); };
    const std::vector<ScreenSetup> screens = screensIn(R"({ "screens": {
        "Dashboard": { "texture": "glow", "page": "dash.html", "size": [1024, 512], "rate": 60, "glow": "lights", "brightness": 2.5, "place": "outside", "script": "dash.lua" },
        "Lamps": { "texture": "lamps", "page": "lamps.html" } } })", complain);
    check(complaints.empty() && screens.size() == 2, "a car can have several screens");
    const ScreenSetup &dash = screens.at(0), &lamps = screens.at(1);
    check(dash.name == "Dashboard" && dash.texture == "glow" && dash.page == "dash.html" && dash.width == 1024 && dash.height == 512 && dash.perSecond == 60 && dash.glow == Glow::Lights
              && dash.brightness == 2.5f && dash.isOutside && dash.script == "dash.lua", "... and says everything about them");
    check(lamps.width == 1024 && lamps.height == 1024 && lamps.perSecond == 30 && lamps.glow == Glow::Engine && lamps.brightness == 1 && !lamps.isOutside && lamps.script.empty(), "... or only what it has to");
    for (const char* bad : {R"("place": "roof")", R"("size": [8, 8])", R"("size": 1024)", R"("rate": 100)", R"("glow": "never")", R"("colour": "FF0000")"}) {
        complaints.clear();
        const bool isThere = screensIn(std::string(R"({ "screens": { "A": { "texture": "a", "page": "a.html", )") + bad + " } } }", complain).size() == 1;
        check(isThere && complaints.size() == 1, complaints.empty() ? bad : complaints.front().c_str());
    }
    complaints.clear();
    check(screensIn(R"({ "screens": { "A": { "texture": "a" } } })", complain).empty() && complaints.size() == 1, "a screen without a page is none");
    complaints.clear();
    check(screensIn("{ \"screens\": ", complain).empty() && complaints.size() == 1, "what nobody can read has no screens");
    complaints.clear();
    check(screensIn(std::nullopt, complain).empty() && complaints.empty(), "... nor has a car without such a file");

    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::filesystem::path own = folder / kSettingsFile;
    const std::string first = settings::contentOf(FIRST_SETTINGS).value_or("");
    createSettings(own, first, complain);
    check(complaints.empty() && settings::contentOf(own) == first && isTogetherIn(own, complain) && complaints.empty(), "the player's settings are written once");
    std::ofstream(own) << R"({ "lan": { "together": false } })";
    createSettings(own, first, complain);
    check(!isTogetherIn(own, complain) && complaints.empty(), "... and then they are his");
    std::filesystem::remove_all(folder);
}

} // namespace

int main()
{
    readingSettings(std::filesystem::current_path() / "files_test settings");
    const std::filesystem::path folder = std::filesystem::current_path() / "files_test";
    std::filesystem::remove_all(folder);
    const auto write = [&](const char* file, const char* text) {
        std::filesystem::create_directories((folder / file).parent_path());
        std::ofstream(folder / file, std::ios::binary) << text;
    };
    write("scripts\\panel\\panel.html", "panel");
    write("scripts\\secret.lua", "secret");
    write("addons\\chiron\\BlurCef\\dash.html", "dash");
    write("addons\\chiron\\chiron.bin", "model");
    write("addons\\chiron\\lua\\dash.lua", "script");
    write("addons\\hud\\BlurCef\\clock.html", "clock");
    write("addons\\hud\\BlurCef\\lib\\clock.js", "script of the clock");
    write("addons\\hud\\notes.html", "beside the pages");

    PageFiles files(folder / "scripts");
    constexpr std::uint32_t kChiron = 7, kOther = 8;
    check(files.read(kOfScripts, "panel\\panel.html") == "panel" && !files.read(kOfScripts, "hud\\clock.html"), "without BlurAddOns there are the player's own pages");
    const auto open = reinterpret_cast<void(__cdecl*)(const wchar_t*)>(GetProcAddress(LoadLibraryA(ADDONS), "Open"));
    open((folder / "addons").c_str());
    check(files.read(kChiron, "dash.html") == "dash" && !files.read(kOther, "dash.html"), "a car has its pages");
    check(files.read(kChiron, "BlurCef\\dash.html") == "dash" && files.read(hudOf(files), "BlurCef\\lib\\clock.js") == "script of the clock",
          "a name can begin with the folder of the pages");
    check(files.read(kChiron, "hud\\clock.html") == "clock" && files.read(kChiron, "hud\\lib\\clock.js") == "script of the clock" && files.read(kOther, "hud\\clock.html") == "clock",
          "it can also show one of another add-on, with all that belongs to that");
    check(files.read(kOfScripts, "hud\\clock.html") == "clock" && files.read(kOfScripts, "panel\\panel.html") == "panel", "so can the player");
    const std::uint32_t hud = hudOf(files);
    check(hud != kOfScripts && files.ownerFor("HUD") == hud && files.ownerFor("other") != hud && files.read(hud, "clock.html") == "clock" && files.read(hud, "chiron\\dash.html") == "dash",
          "an add-on without a car has its pages, too");
    bool isShut = true;
    for (const std::uint32_t owner : {kOfScripts, kChiron, hud})
        for (const char* name : {"chiron\\chiron.bin", "addons\\chiron\\chiron.bin", "chiron.bin", "lua\\dash.lua", "chiron\\dash.lua", "hud\\notes.html", "notes.html", "..\\secret.lua",
                                 "hud\\..\\..\\scripts\\secret.lua", "C:\\Windows\\win.ini", ""})
            isShut = isShut && !files.read(owner, name);
    check(isShut && !files.read(kChiron, "secret.lua") && !files.read(hud, "secret.lua"), "a page gets nothing but pages out of the add-ons");
    open(nullptr);
    check(!files.read(kChiron, "hud\\clock.html") && !files.read(kOfScripts, "hud\\clock.html") && files.read(kOfScripts, "panel\\panel.html") == "panel", "in an online session nothing is shared");
    std::filesystem::remove_all(folder);
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
