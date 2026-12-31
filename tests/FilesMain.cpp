// files_test: which files a page gets. Without the browser, and without the game. BlurAddOns is only an imitation (FakeAddOns.cpp).

#include "PageFiles.hpp"
#include "Protocol.hpp"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace blurcef;

namespace {

int g_failed = 0;

void check(bool isGood, const char* what)
{
    std::printf("%s  %s\n", isGood ? "ok  " : "FAIL", what);
    g_failed += isGood ? 0 : 1;
}

std::uint32_t hudOf(PageFiles& files) { return files.ownerFor("hud"); }

} // namespace

int main()
{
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
