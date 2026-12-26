#include "Windows.hpp"

#include "Log.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <ranges>
#include <utility>

namespace blurcef {
namespace {

constexpr std::uint32_t kButtons[] = {kLeftButton, kMiddleButton, kRightButton}; ///< as MouseNow counts them

bool isDown(int key) { return (GetKeyState(key) & 0x8000) != 0; }

/// Shift and the like.
std::uint32_t heldKeys()
{
    const auto isOn = [](int key) { return (GetKeyState(key) & 1) != 0; };
    return (isDown(VK_SHIFT) ? kShift : 0u) | (isDown(VK_CONTROL) ? kControl : 0u) | (isDown(VK_MENU) ? kAlt : 0u) | (isOn(VK_NUMLOCK) ? kNumLock : 0u) | (isOn(VK_CAPITAL) ? kCapsLock : 0u);
}

/// Which of the two such keys it is: a digit of the number pad or of the upper row, the left or the right Shift.
std::uint32_t kindOfKey(int key, bool isExtended)
{
    switch (key) {
    case VK_RETURN:
        return isExtended ? kKeyPad : 0u;
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
        return isExtended ? 0u : kKeyPad;
    case VK_NUMLOCK: case VK_DIVIDE: case VK_MULTIPLY: case VK_SUBTRACT: case VK_ADD: case VK_DECIMAL: case VK_CLEAR:
        return kKeyPad;
    case VK_SHIFT:
        return isDown(VK_RSHIFT) ? kRightKey : kLeftKey;
    case VK_CONTROL: case VK_MENU:
        return isExtended ? kRightKey : kLeftKey;
    default:
        return key >= VK_NUMPAD0 && key <= VK_NUMPAD9 ? kKeyPad : 0u;
    }
}

/// The game's window is of the old kind, which gets letters in the code page of the PC.
wchar_t letterFrom(HWND handle, WPARAM letter)
{
    if (IsWindowUnicode(handle))
        return static_cast<wchar_t>(letter);
    const char narrow = static_cast<char>(letter);
    wchar_t wide = 0;
    return MultiByteToWideChar(CP_ACP, 0, &narrow, 1, &wide, 1) == 1 ? wide : L'?';
}

/// "@" and the like are typed with AltGr, which Windows reports as Ctrl and Alt.
bool needsAltGr(wchar_t letter)
{
    constexpr int kBoth = 2 | 4;
    return isDown(VK_RMENU) && (VkKeyScanExW(letter, GetKeyboardLayout(0)) >> 8 & kBoth) == kBoth;
}

} // namespace

// ---- For scripts -----------------------------------------------------------------------------------------------------------------

std::uint32_t Windows::open(const Setup& setup)
{
    constexpr std::size_t kMost = 16;
    const std::lock_guard lock(m_mutex);
    if (m_windows.size() >= kMost) {
        warning("There are {} windows already. {} isn't opened.", kMost, setup.address);
        return 0;
    }
    Window window;
    window.setup = setup;
    layOut(window);
    window.about.perSecond = setup.isShown ? m_rate : 0;
    window.page = m_browser.open(setup.address, window.about);
    if (window.page == 0)
        return 0;
    const std::uint32_t page = window.page;
    m_windows.push_back(std::move(window));
    if (setup.isShown && setup.wantsKeys)
        focus(page);
    return page;
}

bool Windows::close(std::uint32_t page)
{
    const std::lock_guard lock(m_mutex);
    if (find(page) == nullptr)
        return false;
    letGo(page);
    std::erase_if(m_windows, [&](const Window& window) { return window.page == page; });
    m_browser.close(page);
    return true;
}

bool Windows::show(std::uint32_t page, bool isShown)
{
    const std::lock_guard lock(m_mutex);
    Window* const window = find(page);
    if (window == nullptr)
        return false;
    if (window->setup.isShown != isShown)
        showOrHide(*window, isShown);
    return true;
}

void Windows::showOrHide(Window& window, bool isShown)
{
    const std::uint32_t page = window.page;
    window.setup.isShown = isShown;
    window.isThere = false;
    if (m_onShown)
        m_onShown(page, isShown);
    if (!isShown) {
        letGo(page);
        m_browser.setRate(page, 0);
        return;
    }
    m_browser.forgetPicture(page); // what it looked like the last time
    m_browser.setRate(page, m_rate);
    if (window.setup.wantsKeys)
        focus(page);
    raise(page); // moves it, so `window` is another one from here on
}

bool Windows::setWishes(std::uint32_t page, bool wantsMouse, bool wantsKeys)
{
    const std::lock_guard lock(m_mutex);
    Window* const window = find(page);
    if (window == nullptr)
        return false;
    if (window->setup.wantsMouse && !wantsMouse)
        letGo(page);
    window->setup.wantsMouse = wantsMouse;
    window->setup.wantsKeys = wantsKeys;
    if (window->setup.isShown && wantsKeys)
        focus(page);
    if (window->isThere && wantsMouse)
        findPointer();
    return true;
}

bool Windows::isShown(std::uint32_t page)
{
    const std::lock_guard lock(m_mutex);
    const Window* const window = find(page);
    return window != nullptr && window->setup.isShown;
}

// ---- What the browser says -------------------------------------------------------------------------------------------------------

void Windows::onPointer(std::uint32_t page, PointerShape shape)
{
    const std::lock_guard lock(m_mutex);
    if (Window* const window = find(page))
        window->pointer = shape;
}

void Windows::onTyping(std::uint32_t page, bool isTyping)
{
    const std::lock_guard lock(m_mutex);
    if (Window* const window = find(page))
        window->isTyping = isTyping;
}

void Windows::onLeave(std::uint32_t page, bool isWish)
{
    const std::lock_guard lock(m_mutex);
    Window* const window = find(page);
    if (window == nullptr || !window->setup.isShown)
        return;
    if (isWish || window->setup.wantsKeys) // nobody shall be locked into a page that doesn't know Escape
        showOrHide(*window, false);
    else if (m_focused == page)
        focus(0);
}

// ---- Which one ------------------------------------------------------------------------------------------------------------------

Windows::Window* Windows::find(std::uint32_t page)
{
    const auto window = std::ranges::find(m_windows, page, &Window::page);
    return page != 0 && window != m_windows.end() ? &*window : nullptr;
}

/// The uppermost one that has something in this place.
Windows::Window* Windows::windowAt(Point point)
{
    constexpr int kSolid = 8; // of 255. The faint end of a shadow doesn't count
    for (Window& window : m_windows | std::views::reverse) {
        const RECT& place = window.place;
        const float x = point.x - static_cast<float>(place.left), y = point.y - static_cast<float>(place.top);
        const float width = static_cast<float>(place.right - place.left), height = static_cast<float>(place.bottom - place.top);
        if (!window.hasMouse() || x < 0 || y < 0 || x >= width || y >= height)
            continue;
        const std::optional<int> solid =
            m_browser.solidAt(window.page, static_cast<int>(x / width * static_cast<float>(window.about.width)), static_cast<int>(y / height * static_cast<float>(window.about.height)));
        if (solid ? *solid >= kSolid : m_over == window.page) // while the browser draws, it is as it was
            return &window;
    }
    return nullptr;
}

Windows::Window* Windows::windowWithKeys()
{
    for (Window& window : m_windows | std::views::reverse)
        if (window.setup.isShown && window.isThere && window.setup.wantsKeys)
            return &window;
    Window* const focused = find(m_focused);
    return focused != nullptr && focused->setup.isShown && focused->isThere && focused->isTyping ? focused : nullptr;
}

bool Windows::hasPointer() { return std::ranges::any_of(m_windows, &Window::hasMouse); }

bool Windows::hasKeys()
{
    const std::lock_guard lock(m_mutex);
    return windowWithKeys() != nullptr;
}

std::uint32_t Windows::rate()
{
    const std::lock_guard lock(m_mutex);
    return std::ranges::any_of(m_windows, [](const Window& window) { return window.setup.isShown; }) ? m_rate : 0;
}

void Windows::raise(std::uint32_t page)
{
    const auto window = std::ranges::find(m_windows, page, &Window::page);
    if (window != m_windows.end())
        std::rotate(window, std::next(window), m_windows.end());
}

void Windows::focus(std::uint32_t page)
{
    if (m_focused == page)
        return;
    if (find(m_focused) != nullptr)
        m_browser.setFocus(m_focused, false);
    m_focused = page;
    if (page != 0)
        m_browser.setFocus(page, true);
}

/// The window goes: mouse and keys aren't for it any more.
void Windows::letGo(std::uint32_t page)
{
    if (m_held == page) {
        m_held = m_buttons = 0;
        if (GetCapture() == m_handle)
            ReleaseCapture();
    }
    if (m_over == page)
        m_over = 0;
    if (m_focused == page)
        focus(0);
}

// ---- Where ----------------------------------------------------------------------------------------------------------------------

void Windows::layOut(Window& window) const
{
    constexpr float kFinest = 4.0f / 3; // on very large screens a page of this size is enlarged: more pixels would only cost time
    constexpr LONG kSmallest = 16;
    const float unit = static_cast<float>(m_height) / kLines;
    const auto pixels = [&](float length) { return static_cast<LONG>(std::lround(length * unit)); };
    const Setup& setup = window.setup;
    RECT& place = window.place;
    place.left = pixels(setup.left);
    place.top = pixels(setup.top);
    place.right = std::max(setup.width > 0 ? pixels(setup.left + setup.width) : m_width, place.left + kSmallest);
    place.bottom = std::max(setup.height > 0 ? pixels(setup.top + setup.height) : m_height, place.top + kSmallest);
    const float fine = std::min(unit, kFinest);
    const auto drawn = [&](LONG length) { return static_cast<std::uint32_t>(std::max(std::lround(static_cast<float>(length) * fine / unit), kSmallest)); };
    window.about = {.width = drawn(place.right - place.left), .height = drawn(place.bottom - place.top), .perSecond = window.about.perSecond, .scale = fine, .isWindow = 1};
}

void Windows::setPicture(int width, int height)
{
    const std::lock_guard lock(m_mutex);
    if (width <= 0 || height <= 0 || (width == m_width && height == m_height))
        return;
    m_width = width;
    m_height = height;
    for (Window& window : m_windows) {
        layOut(window);
        m_browser.resize(window.page, window.about);
        window.picture.Reset();
        window.isThere = false;
    }
}

Windows::Point Windows::placeOf(HWND handle, POINT client) const
{
    RECT inside{};
    GetClientRect(handle, &inside);
    const float across = static_cast<float>(std::max(inside.right, 1L)), down = static_cast<float>(std::max(inside.bottom, 1L));
    return {static_cast<float>(client.x) / across * static_cast<float>(m_width), static_cast<float>(client.y) / down * static_cast<float>(m_height)};
}

/// Where Windows has the pointer now. As long as no window needed it, nobody looked.
void Windows::findPointer()
{
    POINT place{};
    if (m_handle != nullptr && GetCursorPos(&place) && ScreenToClient(m_handle, &place))
        m_pointer = placeOf(m_handle, place);
}

// ---- Mouse and keys --------------------------------------------------------------------------------------------------------------

std::optional<LRESULT> Windows::hear(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    const std::lock_guard lock(m_mutex);
    m_handle = handle;
    switch (message) {
    case WM_KILLFOCUS: // the player goes to another program: from now on nobody says when something comes up
        if (m_held != 0 && GetCapture() == handle)
            ReleaseCapture();
        m_held = m_buttons = m_gameButtons = 0;
        m_isBeside = false;
        m_gameKeys.reset();
        if (m_focused != 0)
            m_browser.setFocus(m_focused, false);
        return std::nullopt;
    case WM_SETFOCUS:
        if (m_focused != 0)
            m_browser.setFocus(m_focused, true);
        return std::nullopt;
    case WM_SETCURSOR: // the game shows the pointer of Windows when it doesn't fill the screen
        if (LOWORD(lParam) != HTCLIENT || !hasPointer())
            return std::nullopt;
        SetCursor(nullptr);
        return TRUE;
    case WM_INPUT:
        return hearMovement(handle, wParam, lParam);
    case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR: case WM_DEADCHAR: case WM_SYSKEYDOWN: case WM_SYSKEYUP: case WM_SYSCHAR: case WM_SYSDEADCHAR:
        return hearKey(handle, message, wParam, lParam);
    default:
        if (message < WM_MOUSEFIRST || message > WM_MOUSELAST)
            return std::nullopt;
        if (m_held == 0 && message != WM_MOUSEMOVE && GetCapture() == handle) // the window has gone while the button was down
            ReleaseCapture();
        return hasPointer() ? std::optional(hearMouse(handle, message, wParam, lParam)) : std::nullopt;
    }
}

/// The game doesn't look at the messages about the mouse, but asks for every movement itself ("raw input").
std::optional<LRESULT> Windows::hearMovement(HWND handle, WPARAM wParam, LPARAM lParam)
{
    if (GET_RAWINPUT_CODE_WPARAM(wParam) != RIM_INPUT) // another program is in front
        return std::nullopt;
    RAWINPUT input;
    UINT size = sizeof(input);
    const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
    if (read == static_cast<UINT>(-1) || input.header.dwType != RIM_TYPEMOUSE)
        return std::nullopt;
    const USHORT change = input.data.mouse.usButtonFlags;
    const auto buttons = [&](USHORT left, USHORT middle, USHORT right) { return ((change & left) != 0 ? kLeftButton : 0u) | ((change & middle) != 0 ? kMiddleButton : 0u) | ((change & right) != 0 ? kRightButton : 0u); };
    const std::uint32_t down = buttons(RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_DOWN);
    const std::uint32_t up = buttons(RI_MOUSE_LEFT_BUTTON_UP, RI_MOUSE_MIDDLE_BUTTON_UP, RI_MOUSE_RIGHT_BUTTON_UP);

    bool isForGame = !hasPointer() || m_isBeside || (up & m_gameButtons) != 0;
    if (!isForGame && m_held == 0 && windowAt(m_pointer) == nullptr) {
        if ((down & kRightButton) != 0) {
            m_isBeside = isForGame = true;
            GetCursorPos(&m_besideAt);
        }
        isForGame = isForGame || (change & RI_MOUSE_WHEEL) != 0;
    }
    if (!isForGame)
        return DefWindowProcA(handle, WM_INPUT, wParam, lParam);
    m_gameButtons = (m_gameButtons | down) & ~up;
    if (m_isBeside && (up & kRightButton) != 0) { // the pointer is where it was before the camera turned
        m_isBeside = false;
        SetCursorPos(m_besideAt.x, m_besideAt.y);
    }
    return std::nullopt;
}

/// Tells a page what the mouse does on it.
void Windows::point(Window& window, MouseNow::What what, std::uint32_t button, std::uint32_t clicks, float wheel)
{
    const float unit = static_cast<float>(m_height) / kLines;
    m_browser.use(window.page, MouseNow{.what = what,
                                        .x = (m_pointer.x - static_cast<float>(window.place.left)) / unit,
                                        .y = (m_pointer.y - static_cast<float>(window.place.top)) / unit,
                                        .button = button,
                                        .clicks = clicks,
                                        .wheel = wheel,
                                        .held = heldKeys() | m_buttons});
}

LRESULT Windows::hearMouse(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (m_isBeside)
        return 0;
    POINT client{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    if (message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL)
        ScreenToClient(handle, &client);
    m_pointer = placeOf(handle, client);
    Window* const window = m_held != 0 ? find(m_held) : windowAt(m_pointer);
    const std::uint32_t page = window != nullptr ? window->page : 0;
    if (Window* const left = find(m_over); left != nullptr && m_over != page)
        point(*left, MouseNow::What::Leave);
    m_over = page;

    std::uint32_t button = 0;
    bool isPressed = false;
    switch (message) {
    case WM_MOUSEMOVE:
        if (window != nullptr)
            point(*window, MouseNow::What::Move);
        return 0;
    case WM_MOUSEWHEEL:
        if (window != nullptr)
            point(*window, MouseNow::What::Wheel, 0, 0, static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: button = 0; isPressed = true; break;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: button = 1; isPressed = true; break;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: button = 2; isPressed = true; break;
    case WM_LBUTTONUP: button = 0; break;
    case WM_MBUTTONUP: button = 1; break;
    case WM_RBUTTONUP: button = 2; break;
    default:
        return 0;
    }

    if (!isPressed) {
        const bool isOurs = (m_buttons & kButtons[button]) != 0;
        m_buttons &= ~kButtons[button];
        if (window != nullptr && isOurs)
            point(*window, MouseNow::What::Up, button, m_lastClick.button == button ? m_lastClick.count : 1);
        if (m_buttons == 0 && std::exchange(m_held, 0) != 0)
            ReleaseCapture();
        return 0;
    }
    if (window == nullptr) { // he clicks beside: what he writes is for the game again
        focus(0);
        return 0;
    }
    const DWORD time = static_cast<DWORD>(GetMessageTime());
    const bool isAgain = m_lastClick.button == button && time - m_lastClick.time <= GetDoubleClickTime() && std::abs(m_pointer.x - m_lastClick.place.x) < 5 && std::abs(m_pointer.y - m_lastClick.place.y) < 5;
    m_lastClick = {time, m_pointer, button, isAgain ? m_lastClick.count % 3 + 1 : 1};
    focus(page);
    m_buttons |= kButtons[button];
    m_held = page;
    SetCapture(handle); // so that it hears of the mouse beside the game's window, too
    point(*window, MouseNow::What::Down, button, m_lastClick.count);
    raise(page);
    return 0;
}

std::optional<LRESULT> Windows::hearKey(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
{
    const bool isLetter = message == WM_CHAR || message == WM_SYSCHAR || message == WM_DEADCHAR || message == WM_SYSDEADCHAR;
    const bool isPressed = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    const std::size_t key = static_cast<std::size_t>(wParam) & 0xFF;
    const Window* const window = windowWithKeys();
    const bool isEnd = isPressed && message == WM_SYSKEYDOWN && key == VK_F4; // Alt+F4 always closes the game
    if (window == nullptr || isEnd || (!isLetter && !isPressed && m_gameKeys[key])) {
        if (!isLetter)
            m_gameKeys[key] = isPressed;
        return std::nullopt;
    }
    if (message == WM_DEADCHAR || message == WM_SYSDEADCHAR) // the letter comes with the next key
        return 0;
    const WORD about = HIWORD(lParam);
    KeyNow now{.what = isLetter ? KeyNow::What::Letter : isPressed ? KeyNow::What::Down : KeyNow::What::Up,
               .code = isLetter ? letterFrom(handle, wParam) : static_cast<std::uint32_t>(wParam),
               .place = (about & 0xFFu) | ((about & KF_EXTENDED) != 0 ? 0xE000u : 0u),
               .held = heldKeys() | m_buttons | (isLetter ? 0u : kindOfKey(static_cast<int>(wParam), (about & KF_EXTENDED) != 0)) | ((about & KF_REPEAT) != 0 && isPressed ? kRepeat : 0u),
               .isSystem = message == WM_SYSKEYDOWN || message == WM_SYSKEYUP || message == WM_SYSCHAR};
    if (isLetter && needsAltGr(static_cast<wchar_t>(now.code)))
        now.held = (now.held & ~(kControl | kAlt)) | kAltGr;
    m_browser.use(window->page, now);
    return 0;
}

// ---- The picture ----------------------------------------------------------------------------------------------------------------

bool Windows::makePicture(IDirect3DDevice9& graphics, Window& window)
{
    if (m_hasFailed)
        return false;
    // "Managed": Direct3D keeps a copy, so the picture is still there after the player has switched to another program.
    const HRESULT made = graphics.CreateTexture(window.about.width, window.about.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &window.picture, nullptr);
    m_hasFailed = FAILED(made);
    if (m_hasFailed)
        failure("There is no room for a window of {} x {} (0x{:08X}). There will be no windows any more.", window.about.width, window.about.height, static_cast<unsigned long>(made));
    return !m_hasFailed;
}

void Windows::draw(IDirect3DDevice9& graphics, IDirect3DSurface9& finished)
{
    const std::lock_guard lock(m_mutex);
    if (m_windows.empty())
        return;
    if (&graphics != m_graphics) { // the game made itself a new one
        m_graphics = &graphics;
        m_pointers.clear();
        for (Window& window : m_windows)
            window.picture.Reset();
    }
    D3DSURFACE_DESC size{};
    if (SUCCEEDED(finished.GetDesc(&size)))
        setPicture(static_cast<int>(size.Width), static_cast<int>(size.Height));

    if (const std::uint32_t rate = m_pace.next(); Pace::isWorthIt(m_rate, rate)) {
        m_rate = rate;
        for (const Window& window : m_windows)
            if (window.setup.isShown)
                m_browser.setRate(window.page, rate);
    }
    bool isAnything = false;
    for (Window& window : m_windows) {
        if (!window.setup.isShown || (window.picture == nullptr && !makePicture(graphics, window)))
            continue;
        const bool isNew = m_browser.update(window.page, [&](const std::uint32_t* pixels, const RECT& changed) { return copyInto(*window.picture.Get(), pixels, static_cast<int>(window.about.width), changed); });
        if (isNew && !window.isThere) {
            window.isThere = true;
            if (window.setup.wantsMouse)
                findPointer();
        }
        isAnything = isAnything || window.isThere;
    }
    if (!isAnything)
        return;
    Canvas canvas(graphics, finished);
    if (!canvas.isReady())
        return;
    for (const Window& window : m_windows)
        if (window.setup.isShown && window.isThere)
            canvas.put(*window.picture.Get(), window.place);
    if (hasPointer() && !m_isBeside)
        drawPointer(graphics, canvas);
}

void Windows::drawPointer(IDirect3DDevice9& graphics, Canvas& canvas)
{
    const Window* const window = find(m_held != 0 ? m_held : m_over);
    const PointerShape shape = window != nullptr ? window->pointer : PointerShape::Arrow;
    if (shape == PointerShape::None)
        return;
    const auto [found, isNew] = m_pointers.try_emplace(shape);
    PointerTexture& pointer = found->second;
    if (isNew) {
        pointer.about = pictureOf(shape);
        const auto width = static_cast<UINT>(pointer.about.width), height = static_cast<UINT>(pointer.about.height);
        if (!pointer.about.pixels.empty() && SUCCEEDED(graphics.CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &pointer.picture, nullptr)))
            copyInto(*pointer.picture.Get(), pointer.about.pixels.data(), pointer.about.width, {0, 0, pointer.about.width, pointer.about.height});
        pointer.about.pixels = {};
    }
    if (pointer.picture == nullptr)
        return;
    const LONG left = std::lround(m_pointer.x) - pointer.about.tipX, top = std::lround(m_pointer.y) - pointer.about.tipY;
    canvas.put(*pointer.picture.Get(), {left, top, left + pointer.about.width, top + pointer.about.height});
}

} // namespace blurcef
