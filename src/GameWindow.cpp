#include "GameWindow.hpp"

#include "Guard.hpp"
#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <optional>
#include <thread>

namespace blurcef {
namespace {

GameWindow* g_window = nullptr; ///< null after a mistake: then the game goes on without the windows of the pages

HRESULT(WINAPI* g_present)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*) = nullptr;
HRESULT(WINAPI* g_presentChain)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD) = nullptr;
LRESULT(__fastcall* g_windowMessage)(void*, void*, HWND, UINT, WPARAM, LPARAM) = nullptr;
void(__fastcall* g_pollKeyboard)(char*, void*) = nullptr;

template <class Callable>
void carefully(const char* what, Callable&& callable)
{
    Crash crash;
    if (g_window == nullptr || runGuarded(callable, crash))
        return;
    g_window = nullptr;
    failure("{} went wrong ({}). There will be no windows until the next start.", what, crash.describe());
}

/// The place of a function in the table every COM object starts with.
void* virtualFunction(void* object, int index) { return (*static_cast<void***>(object))[index]; }

constexpr int kPresent = 17, kPresentChain = 3, kAcquire = 7, kGetDeviceState = 9;

/// While a picture is being shown. Of the two functions for that one calls the other, and only the first one draws.
struct Showing {
    static inline std::atomic<bool> s_isGoing = false;
    const bool isFirst = !s_isGoing.exchange(true);
    ~Showing()
    {
        if (isFirst)
            s_isGoing = false;
    }
};

/// Stands in the place of the game's keyboard (IDirectInputDevice8) while the game looks at it. It uses only two of its functions then.
struct FilteredKeyboard {
    void** functions;
    void* real;
};

} // namespace

GameWindow::GameWindow(Windows& windows) : m_windows(windows) { g_window = this; }

void GameWindow::begin()
{
    std::call_once(m_begun, [this] {
        const bool hears = hook(blur::address::kWindowMessage, &onWindowMessage, g_windowMessage) && hook(blur::address::kPollKeyboard, &onPollKeyboard, g_pollKeyboard);
        if (!hears)
            warning("The plugin can't step into the game's mouse and keyboard. Windows can be seen, but not used.");
        if (IDirect3DDevice9* const graphics = device()) {
            hookPicture(*graphics);
            return;
        }
        std::thread([this] {
            using namespace std::chrono_literals;
            while (device() == nullptr)
                std::this_thread::sleep_for(100ms);
            hookPicture(*device());
        }).detach();
    });
}

void GameWindow::hookPicture(IDirect3DDevice9& graphics)
{
    if (const ComPtr<IDirect3DSurface9> finished = finishedPicture(graphics)) {
        D3DSURFACE_DESC size{};
        finished->GetDesc(&size);
        m_windows.setPicture(static_cast<int>(size.Width), static_cast<int>(size.Height));
        info("Windows lie over a picture of {} x {}.", size.Width, size.Height);
    }
    const auto place = [](void* object, int index) { return reinterpret_cast<std::uintptr_t>(virtualFunction(object, index)); };
    ComPtr<IDirect3DSwapChain9> chain;
    bool draws = hook(place(&graphics, kPresent), &onPresent, g_present);
    if (SUCCEEDED(graphics.GetSwapChain(0, &chain)))
        draws = hook(place(chain.Get(), kPresentChain), &onPresentChain, g_presentChain) || draws;
    if (!draws)
        failure("The plugin can't draw on the game's picture. There will be no windows.");
}

HRESULT WINAPI GameWindow::onPresent(IDirect3DDevice9* graphics, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty)
{
    const Showing showing;
    if (showing.isFirst)
        carefully("The picture of the windows", [&] { g_window->draw(*graphics); });
    return g_present(graphics, source, target, window, dirty);
}

HRESULT WINAPI GameWindow::onPresentChain(IDirect3DSwapChain9* chain, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty, DWORD flags)
{
    const Showing showing;
    ComPtr<IDirect3DDevice9> graphics;
    if (showing.isFirst && SUCCEEDED(chain->GetDevice(&graphics)))
        carefully("The picture of the windows", [&] { g_window->draw(*graphics.Get()); });
    return g_presentChain(chain, source, target, window, dirty, flags);
}

void GameWindow::draw(IDirect3DDevice9& graphics)
{
    if (const ComPtr<IDirect3DSurface9> finished = finishedPicture(graphics))
        m_windows.draw(graphics, *finished.Get());
}

LRESULT __fastcall GameWindow::onWindowMessage(void* window, void* unused, HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    std::optional<LRESULT> answer;
    carefully("The mouse", [&] { answer = g_window->m_windows.hear(handle, message, wParam, lParam); });
    return answer ? *answer : g_windowMessage(window, unused, handle, message, wParam, lParam);
}

void __fastcall GameWindow::onPollKeyboard(char* keyboard, void* unused)
{
    static void* s_functions[32] = {};
    s_functions[kAcquire] = reinterpret_cast<void*>(&acquireKeyboard);
    s_functions[kGetDeviceState] = reinterpret_cast<void*>(&readKeyboard);
    void*& device = *reinterpret_cast<void**>(keyboard + blur::address::kDeviceInKeyboard);
    static std::recursive_mutex s_reading; // the loading screen has a thread of its own, and mustn't find the other one's keyboard here
    const std::lock_guard lock(s_reading);
    FilteredKeyboard filtered{s_functions, device};
    if (g_window == nullptr || device == nullptr) {
        g_pollKeyboard(keyboard, unused);
        return;
    }
    device = &filtered;
    g_pollKeyboard(keyboard, unused);
    device = filtered.real;
}

HRESULT __stdcall GameWindow::acquireKeyboard(void* self)
{
    void* const real = static_cast<FilteredKeyboard*>(self)->real;
    return reinterpret_cast<HRESULT(__stdcall*)(void*)>(virtualFunction(real, kAcquire))(real);
}

HRESULT __stdcall GameWindow::readKeyboard(void* self, DWORD size, void* keys)
{
    void* const real = static_cast<FilteredKeyboard*>(self)->real;
    const HRESULT result = reinterpret_cast<HRESULT(__stdcall*)(void*, DWORD, void*)>(virtualFunction(real, kGetDeviceState))(real, size, keys);
    if (SUCCEEDED(result))
        carefully("The keyboard", [&] { g_window->hideKeys(static_cast<unsigned char*>(keys), size); });
    return result;
}

/// One byte for each key. While a page has them, the game finds them all up. A key that is still down after that stays hidden until it
/// comes up: the Escape that has closed a menu mustn't open the one of the game.
void GameWindow::hideKeys(unsigned char* keys, std::size_t count)
{
    constexpr unsigned char kDown = 0x80;
    const bool isForPage = m_windows.hasKeys();
    for (std::size_t i = 0; i < std::min(count, m_hidden.size()); ++i) {
        const bool isDown = (keys[i] & kDown) != 0;
        m_hidden[i] = isDown && (isForPage || m_hidden[i]);
        if (m_hidden[i])
            keys[i] = 0;
    }
}

} // namespace blurcef
