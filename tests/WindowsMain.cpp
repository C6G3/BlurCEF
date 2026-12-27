// Plays the game's part for the windows: has a Direct3D 9 of its own in a window that nobody sees, tells the page about a mouse and a
// keyboard that aren't there, and looks at the pictures and at what the page says.
//
//   windows_test <folder with BlurCef.exe> <folder with window.html> <file for the last picture>

#include "Help.hpp"
#include "Windows.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace {

using namespace std::chrono_literals;
using blurcef::ComPtr;
using Clock = std::chrono::steady_clock;

constexpr int kWidth = 1366, kHeight = 768;
constexpr float kUnit = kHeight / 1080.0f; ///< a "px" of the page in pixels of the picture
constexpr std::uint32_t kGame = 0xFF336699; ///< the game's own picture is of one colour

class WindowListener : public Listener {
public:
    using Listener::Listener;
    void onPointer(std::uint32_t page, blurcef::PointerShape shape) override
    {
        pointer = shape;
        windows->onPointer(page, shape);
    }
    void onTyping(std::uint32_t page, bool isTyping) override { windows->onTyping(page, isTyping); }
    void onLeave(std::uint32_t page, bool isWish) override { windows->onLeave(page, isWish); }

    blurcef::Windows* windows = nullptr;
    std::atomic<blurcef::PointerShape> pointer = blurcef::PointerShape::Arrow;
};

/// What the game draws on.
struct Stage {
    HWND window = nullptr;
    ComPtr<IDirect3DDevice9> graphics;
    ComPtr<IDirect3DSurface9> picture;
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels;
    double spent = 0, worst = 0;
    int pictures = 0, slowest = 0;

    bool make()
    {
        window = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, kWidth, kHeight, nullptr, nullptr, nullptr, nullptr);
        const ComPtr<IDirect3D9> direct3d(Direct3DCreate9(D3D_SDK_VERSION));
        D3DPRESENT_PARAMETERS parameters{};
        parameters.BackBufferWidth = kWidth;
        parameters.BackBufferHeight = kHeight;
        parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
        parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
        parameters.Windowed = TRUE;
        parameters.hDeviceWindow = window;
        return direct3d && SUCCEEDED(direct3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED, &parameters, &graphics))
            && graphics->TestCooperativeLevel() == D3D_OK && setSize(kWidth, kHeight);
    }
    bool setSize(int newWidth, int newHeight)
    {
        width = newWidth;
        height = newHeight;
        picture.Reset();
        return SUCCEEDED(graphics->CreateRenderTarget(static_cast<UINT>(width), static_cast<UINT>(height), D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &picture, nullptr));
    }
    /// One picture of the game with all windows on it.
    void draw(blurcef::Windows& windows)
    {
        graphics->ColorFill(picture.Get(), nullptr, kGame);
        const auto began = Clock::now();
        windows.draw(*graphics.Get(), *picture.Get());
        const double took = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
        spent += took;
        ++pictures;
        if (took > worst) {
            worst = took;
            slowest = pictures;
        }
    }
    void look()
    {
        ComPtr<IDirect3DSurface9> copy;
        D3DLOCKED_RECT bits{};
        pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
        if (FAILED(graphics->CreateOffscreenPlainSurface(static_cast<UINT>(width), static_cast<UINT>(height), D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr))
            || FAILED(graphics->GetRenderTargetData(picture.Get(), copy.Get())) || FAILED(copy->LockRect(&bits, nullptr, D3DLOCK_READONLY)))
            return;
        for (int y = 0; y < height; ++y)
            std::copy_n(reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(bits.pBits) + y * bits.Pitch), width, pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width));
        copy->UnlockRect();
    }
    /// The colour at a place that is given in "px" of the page.
    std::uint32_t at(float x, float y) const
    {
        const float unit = static_cast<float>(height) / 1080;
        return pixels[static_cast<std::size_t>(y * unit) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x * unit)] & 0xFFFFFF;
    }
};

bool isLike(std::uint32_t a, std::uint32_t b, int most = 3)
{
    for (const int shift : {0, 8, 16})
        if (std::abs(static_cast<int>(a >> shift & 0xFF) - static_cast<int>(b >> shift & 0xFF)) > most)
            return false;
    return true;
}

} // namespace

int wmain(int count, wchar_t** words)
{
    if (count < 4)
        return 1;
    timeBeginPeriod(1);
    blurcef::openLog(std::filesystem::path(words[3]).replace_extension(L".log"));
    WindowListener listener({words[2]});
    auto& browser = *new blurcef::Browser(words[1], listener);
    auto& windows = *new blurcef::Windows(browser);
    listener.windows = &windows;
    Stage stage;
    if (!stage.make()) {
        std::printf("Nothing can be drawn here: there is no Direct3D 9, or the screen is locked.\n");
        return 0;
    }

    const auto pass = [&](std::chrono::milliseconds time) { // the game goes on for a while
        for (const auto end = Clock::now() + time; Clock::now() < end;) {
            stage.draw(windows);
            std::this_thread::sleep_for(12ms);
        }
    };
    /// Whether the page says that within two seconds. If not, what it has said is shown.
    const auto waitFor = [&](const std::string& name, const std::string& value) {
        for (int i = 0; i < 40 && listener.last(name) != value; ++i)
            pass(50ms);
        const bool isThere = listener.last(name) == value;
        if (!isThere)
            std::printf("       %s is %s, not %s\n", name.c_str(), listener.last(name).c_str(), value.c_str());
        return isThere;
    };
    // Everything is said in "px" of the page, as whoever makes it thinks.
    POINT mouse{};
    const auto say = [&](UINT message, WPARAM wParam, LPARAM lParam) { return windows.hear(stage.window, message, wParam, lParam).has_value(); };
    const auto place = [&] { return MAKELPARAM(mouse.x, mouse.y); };
    const auto move = [&](float x, float y) {
        mouse = {std::lround(x * kUnit), std::lround(y * kUnit)};
        return say(WM_MOUSEMOVE, 0, place());
    };
    const auto click = [&](float x, float y) { // about as fast as a hand
        move(x, y);
        pass(50ms);
        say(WM_LBUTTONDOWN, MK_LBUTTON, place());
        pass(50ms);
        say(WM_LBUTTONUP, 0, place());
    };
    const auto press = [&](int key, wchar_t letter) {
        const LPARAM about = static_cast<LPARAM>(MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC)) << 16 | 1;
        const bool isTaken = say(WM_KEYDOWN, static_cast<WPARAM>(key), about);
        if (letter != 0)
            say(WM_CHAR, static_cast<WPARAM>(letter), about);
        say(WM_KEYUP, static_cast<WPARAM>(key), about | 0xC0000000);
        return isTaken;
    };

    // It appears.
    stage.draw(windows);
    windows.setPicture(kWidth, kHeight);
    const std::uint32_t window = windows.open({.address = "blurcef://scripts/window.html", .wantsMouse = true});
    browser.tell(window, "hello", "1"); // long before the page is there
    for (const char* number : {"1", "2", "3"})
        browser.tell(window, "numbered", number);
    check(window != 0 && !move(150, 130), "a window that nobody sees yet doesn't take the mouse");
    const auto began = Clock::now();
    while (Clock::now() - began < 40s && listener.last("size") == "(nothing)")
        pass(50ms);
    std::printf("       the page is there after %.1f s\n", std::chrono::duration<double>(Clock::now() - began).count());
    pass(400ms);
    check(listener.last("size").starts_with("[1920,1080,0.71"), "a page is always 1080 px high: " + listener.last("size"));
    check(waitFor("echo", "1") && waitFor("numbers", "[1,2,3]"), "what was said before it was there came, in its order");
    stage.look();
    check(isLike(stage.at(690, 480), 0x203040), "it is in its place");
    check(isLike(stage.at(1000, 700), kGame & 0xFFFFFF, 0), "where it is clear one sees the game");
    check(isLike(stage.at(850, 150), 0x99334C), "what is half clear lets half of the game through");
    check(isLike(stage.pixels.back() & 0xFFFFFF, 0x00FF00), "it goes up to the last pixel");

    // Mouse.
    check(move(1000, 700) && listener.last("inside") == "(nothing)", "the pointer moves beside it, and the game doesn't hear of it");
    move(150, 140);
    check(waitFor("inside", "true"), "the page knows when the pointer comes in");
    pass(200ms);
    check(listener.pointer == blurcef::PointerShape::Hand, "... and what it shall look like there");
    stage.look();
    check(!isLike(stage.at(152, 143), stage.at(600, 480)), "one sees the pointer");
    click(150, 140);
    check(waitFor("clicked", R"({"x":150,"y":140,"times":1})"), "a click arrives where it was");
    click(150, 140);
    check(waitFor("clicked", R"({"x":150,"y":140,"times":2})"), "a double click is one");
    move(1000, 700);
    check(waitFor("inside", "false"), "it knows when the pointer has left");
    move(400, 450);
    say(WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), [&] {
        POINT onScreen = mouse;
        ClientToScreen(stage.window, &onScreen);
        return MAKELPARAM(onScreen.x, onScreen.y);
    }());
    check(waitFor("wheel", "-100"), "the wheel: one notch away from the player is 100 px up");

    // A slider goes on when the pointer leaves the window.
    move(128, 308);
    say(WM_LBUTTONDOWN, MK_LBUTTON, place());
    for (int x = 128; x < 1200; x += 60)
        move(static_cast<float>(x), 330);
    move(1200, 900);
    check(waitFor("slider", "100"), "whoever pulls at something may leave the window");
    say(WM_LBUTTONUP, 0, place());
    check(GetCapture() == nullptr, "... and lets go of the mouse afterwards");

    // Text.
    check(!windows.hasKeys() && !press('W', 'w'), "the keys are the game's");
    click(200, 195);
    pass(300ms);
    check(windows.hasKeys(), "in a text field they are the page's");
    check(press('H', 'H') && press('I', 'i') && waitFor("written", "\"Hi\""), "one can write in it");
    press(VK_BACK, L'\b');
    check(waitFor("written", "\"H\"") && waitFor("key", R"(["Backspace","Backspace"])"), "and delete");
    click(1000, 700);
    pass(300ms);
    check(!windows.hasKeys() && !press('W', 'w'), "a click beside it, and they are the game's again");

    // A drop-down list lies over the page.
    click(200, 255);
    pass(500ms);
    stage.look();
    const std::uint32_t inList = stage.at(300, 292);
    check(!isLike(inList, 0x203040), "a drop-down list opens");
    click(200, 322);
    check(waitFor("chosen", "\"second\""), "one can choose");
    pass(300ms);
    stage.look();
    check(isLike(stage.at(400, 292), 0x203040), "it goes away again");

    // The car.
    browser.tell(blurcef::kAllPages, blurcef::CarNow{.time = 5, .car = 7, .speed = 50});
    check(waitFor("speed", "50"), "it hears about the car");

    // Functions of a script. This program answers in its place.
    browser.tell(window, "call", "\"add\"");
    check(waitFor(" call", R"([1,"add",2,[2,{"b":3}]])"), "it can call a function");
    browser.tell(window, " answer", "[1,true,5]");
    check(waitFor("called", "5"), "... and gets what that returns");
    browser.tell(window, "call", "\"nobody\"");
    waitFor(" call", R"([2,"nobody",2,[2,{"b":3}]])");
    browser.tell(window, " answer", R"([2,false,"there is none"])");
    check(waitFor("refused", "\"there is none\""), "... or what is wrong");
    browser.tell(window, "pretend", "1");
    pass(300ms);
    check(listener.last(" shown") == "(nothing)", "a page can't speak for the plugin");

    // Away and back.
    click(150, 380);
    pass(300ms);
    check(!windows.isShown(window) && !move(150, 140) && listener.last("visible") == "\"hidden\"", "it can hide itself, and the mouse is the game's");
    stage.look();
    check(isLike(stage.at(690, 480), kGame & 0xFFFFFF, 0), "one sees nothing of it");
    browser.tell(window, "hello", "\"while it is hidden\"");
    check(waitFor("echo", "\"while it is hidden\""), "it still listens");
    windows.show(window, true);
    check(!move(150, 140), "until its picture is there the mouse is the game's");
    pass(500ms);
    stage.look();
    check(isLike(stage.at(690, 480), 0x203040) && move(150, 140), "it comes back");

    // All keys for it.
    windows.setWishes(window, true, true);
    check(windows.hasKeys() && press('W', 'w') && waitFor("key", R"(["w","KeyW"])"), "when it wants all keys it gets them");
    check(!say(WM_SYSKEYDOWN, VK_F4, 1), "Alt+F4 still closes the game");
    press(VK_ESCAPE, 27);
    pass(300ms);
    check(!windows.isShown(window) && !windows.hasKeys(), "Escape gets one out of it");
    windows.setWishes(window, false, false);
    windows.show(window, true);
    pass(400ms);
    check(!move(150, 140) && !press('W', 'w'), "one that only shows something takes nothing");

    // A part of the picture only, and on top of the other.
    const std::uint32_t little = windows.open({.address = "blurcef://scripts/window.html", .left = 60, .top = 80, .width = 720, .height = 440});
    pass(1500ms);
    stage.look();
    check(isLike(stage.at(160 + 580, 180 + 330), 0x203040) && isLike(stage.at(105, 105), 0x203040), "a window can have a place of its own, and the lower one is seen through it");
    check(windows.close(little) && !windows.close(little), "it can be closed, once");
    pass(200ms);
    stage.look();
    check(isLike(stage.at(160 + 580, 180 + 330), kGame & 0xFFFFFF, 0), "... then it is gone");

    // The player chooses a larger picture.
    stage.setSize(1920, 1080);
    listener.forget();
    pass(700ms);
    stage.look();
    check(isLike(stage.at(690, 480), 0x203040) && isLike(stage.pixels.back() & 0xFFFFFF, 0x00FF00), "in a larger picture it is drawn as finely");
    std::ofstream(words[3], std::ios::binary).write(reinterpret_cast<const char*>(stage.pixels.data()), static_cast<std::streamsize>(stage.pixels.size() * 4));

    std::printf("       a picture of the game takes %.2f ms longer for the windows; of %d number %d took longest, %.1f ms\n", stage.spent / stage.pictures, stage.pictures, stage.slowest, stage.worst);
    DWORD state = 0;
    stage.graphics->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    stage.draw(windows);
    stage.graphics->GetRenderState(D3DRS_CULLMODE, &state);
    check(state == D3DCULL_CW, "what the game had set is as it was");
    finish();
}
