#pragma once
// Windows over the game's picture whose content is a page: menus, instruments, whatever a script wants to show. This knows where each
// one is and which of them gets the mouse and the keys, and draws them.
//
// Where a page is clear one sees the game, and there the mouse doesn't belong to it either.

#include "Browser.hpp"
#include "Direct3d.hpp"
#include "Pace.hpp"
#include "Pointer.hpp"

#include <windows.h>

#include <bitset>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace blurcef {

class Windows {
public:
    /// Lengths are counted as if every picture had 1080 lines, so a page looks alike on all screens. One of these is a "px" of the page.
    static constexpr float kLines = 1080;

    struct Setup {
        std::string address;                            ///< of the page
        float left = 0, top = 0, width = 0, height = 0; ///< no width or height: up to the edge of the picture
        bool isShown = true;
        bool wantsMouse = false; ///< the player gets a pointer for it while it is shown
        bool wantsKeys = false;  ///< all keys are for it while it is shown. Otherwise only while he writes into one of its text fields
    };

    /// `onShown` hears when a window appears or goes, whoever wanted that. From any thread.
    using ShownListener = std::function<void(std::uint32_t window, bool isShown)>;
    explicit Windows(Browser& browser, ShownListener onShown = {}) : m_browser(browser), m_onShown(std::move(onShown)) {}

    // For scripts, from any thread. A window has the number of its page. They return false when there is no such window.

    /// Returns 0 when that can't be done.
    std::uint32_t open(const Setup& setup);
    bool close(std::uint32_t window);
    bool show(std::uint32_t window, bool isShown);
    bool setWishes(std::uint32_t window, bool wantsMouse, bool wantsKeys);
    bool isShown(std::uint32_t window);

    // What the browser says about its pages (BrowserListener).

    void onPointer(std::uint32_t window, PointerShape shape);
    void onTyping(std::uint32_t window, bool isTyping);
    void onLeave(std::uint32_t window, bool isWish);

    // What the game does.

    /// Windows tells the game's window something. Returns the answer when it isn't for the game.
    std::optional<LRESULT> hear(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);
    /// Whether all keys are for a page at the moment.
    bool hasKeys();
    /// How many pictures per second the windows draw at the moment. 0: none is shown.
    std::uint32_t rate();
    /// The game's next picture will have this size.
    void setPicture(int width, int height);
    /// Puts the windows on the game's finished picture.
    void draw(IDirect3DDevice9& graphics, IDirect3DSurface9& finished);

private:
    struct Window {
        std::uint32_t page = 0;
        Setup setup;
        OpenPage about{};      ///< the picture of the page
        RECT place{};          ///< in the game's picture, in pixels
        ComPtr<IDirect3DTexture9> picture;
        bool isThere = false;  ///< since it was shown, a picture has come. Before that nobody sees it, so it has no mouse and no keys
        bool isTyping = false; ///< the player writes into one of its text fields
        PointerShape pointer = PointerShape::Arrow;

        bool hasMouse() const { return setup.isShown && isThere && setup.wantsMouse; }
    };
    struct Point {
        float x = 0, y = 0; ///< in the game's picture, in pixels
    };

    Window* find(std::uint32_t page);
    Window* windowAt(Point point);
    Window* windowWithKeys();
    bool hasPointer();
    void layOut(Window& window) const;
    void raise(std::uint32_t page);
    void focus(std::uint32_t page);
    void letGo(std::uint32_t page);
    void showOrHide(Window& window, bool isShown);
    Point placeOf(HWND handle, POINT client) const;
    void findPointer();
    void point(Window& window, MouseNow::What what, std::uint32_t button = 0, std::uint32_t clicks = 0, float wheel = 0);
    std::optional<LRESULT> hearMovement(HWND handle, WPARAM wParam, LPARAM lParam);
    LRESULT hearMouse(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);
    std::optional<LRESULT> hearKey(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);
    bool makePicture(IDirect3DDevice9& graphics, Window& window);
    void drawPointer(IDirect3DDevice9& graphics, Canvas& canvas);

    Browser& m_browser;
    ShownListener m_onShown;
    std::recursive_mutex m_mutex; ///< scripts, the mouse and the picture can be on three threads; and Windows may answer from within a call
    std::vector<Window> m_windows; ///< the last one lies on top
    int m_width = 1920, m_height = 1080;
    Pace m_pace;
    std::uint32_t m_rate = 30; ///< pictures per second

    HWND m_handle = nullptr;       ///< the game's window
    Point m_pointer;
    std::uint32_t m_over = 0;      ///< the window under the pointer
    std::uint32_t m_focused = 0;   ///< the one that was used last
    std::uint32_t m_held = 0;      ///< the one in which a button of the mouse went down. It has the mouse until that comes up
    std::uint32_t m_buttons = 0;   ///< Held: those that are down there
    bool m_isBeside = false;       ///< the right button went down where there is no window: until it comes up the mouse is the game's, for its camera
    POINT m_besideAt{};            ///< where that was on the screen
    std::uint32_t m_gameButtons = 0; ///< those the game knows to be down: it has to hear when they come up
    std::bitset<256> m_gameKeys;     ///< the same for the keys
    struct {
        DWORD time = 0;
        Point place;
        std::uint32_t button = 0, count = 0;
    } m_lastClick;

    struct PointerTexture {
        ComPtr<IDirect3DTexture9> picture;
        PointerPicture about; ///< without its pixels
    };
    std::map<PointerShape, PointerTexture> m_pointers;
    IDirect3DDevice9* m_graphics = nullptr; ///< the one all pictures here are made with
    bool m_hasFailed = false;
};

} // namespace blurcef
