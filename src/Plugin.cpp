// BlurCef.asi: a plugin for Blur (2010, PC) that shows web pages in the game: on the screens and dials of a car, and in windows over
// the picture. An .asi file is an ordinary DLL; the ASI loader (dinput8.dll) loads it into the game and calls InitializeASI().

#include "AddOn.hpp"
#include "CarScreens.hpp"
#include "GameCheck.hpp"
#include "GameWindow.hpp"
#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "RaceMap.hpp"
#include "Scripts.hpp"
#include "Settings.hpp"
#include "Windows.hpp"
#include "resource.h"
#include "version.h"

#include <windows.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace {

HMODULE g_module = nullptr;

/// A file in a folder, but none beside it, whatever the name says.
std::optional<std::string> fileIn(const std::filesystem::path& folder, const std::string& name)
{
    const std::filesystem::path file(std::u8string(name.begin(), name.end()));
    if (name.empty() || name.find(':') != std::string::npos || !file.is_relative() || file.has_root_directory())
        return std::nullopt;
    for (const std::filesystem::path& part : file)
        if (part.wstring().find_first_not_of(L". ") == std::wstring::npos) // "..", and what Windows takes for that
            return std::nullopt;
    std::ifstream stream(folder / file, std::ios::binary);
    if (!stream)
        return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(stream), {});
}

/// The player's settings. They are inside the plugin and not beside it in its zip, because then an update would take back what he has
/// changed.
void createSettings(const std::filesystem::path& file)
{
    std::error_code missing;
    const HRSRC place = FindResourceW(g_module, MAKEINTRESOURCEW(ID_SETTINGS), RT_RCDATA);
    const HGLOBAL data = place != nullptr ? LoadResource(g_module, place) : nullptr;
    if (data != nullptr && !std::filesystem::exists(file, missing))
        std::ofstream(file, std::ios::binary).write(static_cast<const char*>(LockResource(data)), static_cast<std::streamsize>(SizeofResource(g_module, place)));
}

/// Everything the plugin consists of. Never deleted: the game calls into it until the very end.
class Plugin final : public blurcef::BrowserListener {
public:
    /// `folder` is the one the plugin lies in: the game's folder "scripts".
    explicit Plugin(const std::filesystem::path& folder)
        : m_ofScripts(folder / L"BlurScriptHook"), browser(*new blurcef::Browser(folder / L"BlurCef", *this)),
          windows(browser, [this](std::uint32_t window, bool isShown) { scripts.tell({.page = window}, " shown", isShown ? "true" : "false"); }), gameWindow(windows),
          screens(browser, scripts, [folder] {
              return blurcef::isTogetherIn(fileIn(folder, "BlurCef.ini").value_or(""), [](const std::string& problem) { blurcef::warning("BlurCef.ini: {}.", problem); });
          }),
          map(browser)
    {
    }

    std::optional<std::string> onFile(std::uint32_t owner, const std::string& file) override
    {
        return owner == blurcef::kOfScripts ? fileIn(m_ofScripts, file) : blurcef::fileOfAddOn(owner, "BlurCef\\" + file); // a page gets nothing else of the add-on
    }
    void onSay(std::uint32_t page, const std::string& name, const std::string& value) override
    {
        if (!name.empty()) // that would mean that a screen has come to life
            scripts.tell(screens.find(page).value_or(blurcef::ScreenOfCar{.page = page}), name, value);
    }
    void onPointer(std::uint32_t page, blurcef::PointerShape shape) override { windows.onPointer(page, shape); }
    void onTyping(std::uint32_t page, bool isTyping) override { windows.onTyping(page, isTyping); }
    void onLeave(std::uint32_t page, bool isWish) override { windows.onLeave(page, isWish); }

private:
    std::filesystem::path m_ofScripts;

public:
    blurcef::Scripts scripts;
    blurcef::Browser& browser;
    blurcef::Windows windows;
    blurcef::GameWindow gameWindow;
    blurcef::CarScreens screens;
    blurcef::RaceMap map;
};
Plugin* g_plugin = nullptr;

void(__cdecl* g_readTexture)(void*, blur::Texture*) = nullptr;
void(__fastcall* g_showCameras)(blur::Cameras*, void*, float) = nullptr;
void(__fastcall* g_readyCar)(blur::DrawnCar*, void*) = nullptr;
void(__fastcall* g_netStep)(void*, void*, float) = nullptr;

/// After a mistake the plugin does nothing more, and the game goes on without it.
template <class Callable>
void carefully(const char* what, Callable&& callable)
{
    blurcef::Crash crash;
    if (g_plugin == nullptr || blurcef::runGuarded(callable, crash))
        return;
    g_plugin = nullptr;
    blurcef::failure("{} went wrong ({}). The plugin is switched off until the next start.", what, crash.describe());
}

void __cdecl onReadTexture(void* stream, blur::Texture* texture)
{
    g_readTexture(stream, texture);
    carefully("A texture", [&] { g_plugin->screens.onTexture(*texture); });
}

void __fastcall onShowCameras(blur::Cameras* cameras, void* unused, float seconds)
{
    g_showCameras(cameras, unused, seconds);
    carefully("The map", [&] { g_plugin->map.update(); });
    carefully("The picture", [&] { g_plugin->screens.onCameras(*cameras, seconds, g_plugin->windows.rate()); });
}

void __fastcall onReadyCar(blur::DrawnCar* car, void* unused)
{
    carefully("A car", [&] { g_plugin->screens.onReadyCar(); });
    g_readyCar(car, unused);
}

void __fastcall onNetStep(void* race, void* unused, float seconds)
{
    g_netStep(race, unused, seconds);
    carefully("The network", [&] { g_plugin->screens.onNetwork(); });
}

void start()
{
    wchar_t file[MAX_PATH];
    GetModuleFileNameW(g_module, file, MAX_PATH);
    const std::filesystem::path plugin(file);
    blurcef::openLog(std::filesystem::path(plugin).replace_extension(L".log"));
    blurcef::info("BlurCef {}", BLURCEF_VERSION);
    if (!blurcef::isKnownGame())
        return;
    createSettings(std::filesystem::path(plugin).replace_extension(L".ini"));
    g_plugin = new Plugin(plugin.parent_path());
    if (!g_plugin->browser.isInstalled())
        blurcef::warning("The folder BlurCef next to BlurCef.asi has no browser in it. There will be no pages. Unpack the whole zip once more.");
    if (MH_Initialize() == MH_OK && blurcef::hook(blur::address::kReadTexture, &onReadTexture, g_readTexture)
        && blurcef::hook(blur::address::kReadyCar, &onReadyCar, g_readyCar) && blurcef::hook(blur::address::kNetStep, &onNetStep, g_netStep)
        && blurcef::hook(blur::address::kShowCameras, &onShowCameras, g_showCameras)) {
        blurcef::info("ready");
        return;
    }
    g_plugin = nullptr;
    blurcef::failure("The plugin can't step into the game's functions. It stays off.");
}

void startOnce()
{
    static std::once_flag once;
    std::call_once(once, start);
}

DWORD WINAPI startLater(void*)
{
    startOnce();
    return 0;
}

} // namespace

// For other plugins; BlurScriptHook makes Lua functions of these: cef.open() and so on. From any thread. None of them waits.

/// Opens a page in a window over the game's picture. `owner`: 0 for a file in the folder of the player's scripts, or the number of an
/// add-on car for one in its folder BlurCef. The place is counted as if the picture had 1080 lines; no width or height: up to its
/// edge. Returns the number of the window; 0 when that can't be done; -1 when there is no browser.
extern "C" __declspec(dllexport) int __cdecl BlurCefOpen(int owner, const char* page, float left, float top, float width, float height, int isShown, int wantsMouse, int wantsKeys)
{
    int window = 0;
    carefully("A window", [&] {
        if (!g_plugin->browser.isInstalled()) {
            window = -1;
            return;
        }
        g_plugin->gameWindow.begin();
        std::string file = page;
        std::ranges::replace(file, '\\', '/');
        const std::string address = owner == 0 ? "blurcef://scripts/" + file : std::format("blurcef://car{}/{}", static_cast<std::uint32_t>(owner), file);
        window = static_cast<int>(g_plugin->windows.open({address, left, top, width, height, isShown != 0, wantsMouse != 0, wantsKeys != 0}));
    });
    return window;
}

/// These return 1, or 0 when there is no such window any more.
extern "C" __declspec(dllexport) int __cdecl BlurCefClose(int window)
{
    bool isThere = false;
    carefully("A window", [&] { isThere = g_plugin->windows.close(static_cast<std::uint32_t>(window)); });
    return isThere;
}

extern "C" __declspec(dllexport) int __cdecl BlurCefShow(int window, int isShown)
{
    bool isThere = false;
    carefully("A window", [&] { isThere = g_plugin->windows.show(static_cast<std::uint32_t>(window), isShown != 0); });
    return isThere;
}

extern "C" __declspec(dllexport) int __cdecl BlurCefWants(int window, int mouse, int keys)
{
    bool isThere = false;
    carefully("A window", [&] { isThere = g_plugin->windows.setWishes(static_cast<std::uint32_t>(window), mouse != 0, keys != 0); });
    return isThere;
}

extern "C" __declspec(dllexport) int __cdecl BlurCefIsShown(int window)
{
    bool isShown = false;
    carefully("A window", [&] { isShown = g_plugin->windows.isShown(static_cast<std::uint32_t>(window)); });
    return isShown;
}

/// 1 while all keys are for a page: somebody writes into it.
extern "C" __declspec(dllexport) int __cdecl BlurCefHasKeys()
{
    bool hasKeys = false;
    carefully("A window", [&] { hasKeys = g_plugin->windows.hasKeys(); });
    return hasKeys;
}

/// The page on the screen of this name ("Dashboard") in the player's car, or 0. `car`: only when he drives this one; 0: any.
extern "C" __declspec(dllexport) int __cdecl BlurCefScreen(const char* name, int car)
{
    std::uint32_t page = 0;
    carefully("A screen", [&] { page = g_plugin->screens.pageOf(name, static_cast<std::uint32_t>(car)); });
    return static_cast<int>(page);
}

/// BlurCef.on(name, value => ...) in the page hears it. `value` is JSON.
extern "C" __declspec(dllexport) void __cdecl BlurCefTell(int page, const char* name, const char* value)
{
    carefully("A page", [&] { g_plugin->browser.tell(static_cast<std::uint32_t>(page), name, value); });
}

/// `listener` hears from now on what the pages say (Scripts.hpp), and at once about the screens that are live already.
extern "C" __declspec(dllexport) void __cdecl BlurCefListen(blurcef::PageListener listener)
{
    carefully("The scripts", [&] {
        g_plugin->scripts.setListener(listener);
        for (const blurcef::ScreenOfCar& screen : g_plugin->screens.all())
            g_plugin->scripts.tell(screen, "", "null");
    });
}

/// Ultimate ASI Loader calls this right after loading the file.
extern "C" __declspec(dllexport) void InitializeASI() { startOnce(); }

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        // Nothing big may happen in here. Other loaders only load the file, so a thread starts the
        // plugin if InitializeASI() isn't called.
        if (const HANDLE thread = CreateThread(nullptr, 0, &startLater, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
