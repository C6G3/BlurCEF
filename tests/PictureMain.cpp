// Shows a page as the game would: over a picture of the game, with a car on the move. For looking at a page without starting the game.
//
//   page_picture <folder with BlurCef.exe> <folder with the pages> <page> <file for the picture> <width> <height> [picture of the game] [answer]
//                [name value]...
//
// Pictures are plain pixels: blue, green, red and one more, row by row. `answer` is the JSON that every BlurCef.call() gets. Names and
// values are told to the page, as a script would.

#include "Help.hpp"
#include "Windows.hpp"

#include <algorithm>
#include <format>
#include <string>

namespace {

using namespace std::chrono_literals;
using blurcef::ComPtr;

std::string narrow(const wchar_t* text)
{
    std::string result(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr)) - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

} // namespace

int wmain(int count, wchar_t** words)
{
    if (count < 7)
        return 1;
    timeBeginPeriod(1);
    blurcef::openLog(std::filesystem::path(words[4]).replace_extension(L".log"));
    const auto width = static_cast<UINT>(_wtoi(words[5])), height = static_cast<UINT>(_wtoi(words[6]));
    const std::string game = count > 7 ? contentOf(words[7]).value_or("") : "", answer = count > 8 ? narrow(words[8]) : "null";
    Listener listener({words[2]});
    auto& browser = *new blurcef::Browser(words[1], listener);
    auto& windows = *new blurcef::Windows(browser);

    const HWND window = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    const ComPtr<IDirect3D9> direct3d(Direct3DCreate9(D3D_SDK_VERSION));
    D3DPRESENT_PARAMETERS parameters{};
    parameters.BackBufferWidth = width;
    parameters.BackBufferHeight = height;
    parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.Windowed = TRUE;
    parameters.hDeviceWindow = window;
    ComPtr<IDirect3DDevice9> graphics;
    ComPtr<IDirect3DSurface9> finished, copy, ground;
    if (!direct3d || FAILED(direct3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &parameters, &graphics))
        || FAILED(graphics->CreateRenderTarget(width, height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &finished, nullptr))
        || FAILED(graphics->CreateOffscreenPlainSurface(width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr))
        || FAILED(graphics->CreateOffscreenPlainSurface(width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &ground, nullptr)))
        return 2;
    D3DLOCKED_RECT bits{};
    ground->LockRect(&bits, nullptr, 0);
    for (UINT y = 0; y < height; ++y) {
        auto* const row = reinterpret_cast<std::uint32_t*>(static_cast<char*>(bits.pBits) + static_cast<std::ptrdiff_t>(y) * bits.Pitch);
        if (game.size() == std::size_t{width} * height * 4)
            std::copy_n(reinterpret_cast<const std::uint32_t*>(game.data()) + std::size_t{y} * width, width, row);
        else
            std::fill_n(row, width, 0xFF39424D);
    }
    ground->UnlockRect();

    windows.setPicture(static_cast<int>(width), static_cast<int>(height));
    const std::uint32_t page = windows.open({.address = "blurcef://scripts/" + narrow(words[3]), .wantsMouse = false});
    for (int i = 9; i + 1 < count; i += 2)
        browser.tell(page, narrow(words[i]), narrow(words[i + 1]));
    double time = 0;
    std::size_t answered = 0;
    const auto began = std::chrono::steady_clock::now();
    for (bool isThere = false; std::chrono::steady_clock::now() - began < 45s && time < 3; time += isThere ? 0.016 : 0) {
        const std::vector<Listener::Said> said = listener.said();
        for (; answered < said.size(); ++answered)
            if (const auto& [from, name, value] = said[answered]; name == " call")
                browser.tell(page, " answer", std::format("[{},true,{}]", value.substr(1, value.find(',') - 1), answer));
        browser.tell(blurcef::kAllPages, blurcef::CarNow{.time = time, .car = 1, .speed = 61.4f + static_cast<float>(time), .revs = 6050, .revLimit = 7000, .gear = 4, .throttle = 1, .right = 0.8f, .ahead = 0.9f, .engine = 1, .lights = 1, .highBeam = 1, .onGround = 1});
        graphics->UpdateSurface(ground.Get(), nullptr, finished.Get(), nullptr);
        windows.draw(*graphics.Get(), *finished.Get());
        std::this_thread::sleep_for(16ms);
        const std::optional<std::string> log = isThere ? std::nullopt : contentOf(std::filesystem::path(words[4]).replace_extension(L".log"));
        isThere = isThere || (log && log->find("is there") != std::string::npos);
    }
    graphics->GetRenderTargetData(finished.Get(), copy.Get());
    copy->LockRect(&bits, nullptr, D3DLOCK_READONLY);
    std::ofstream out(words[4], std::ios::binary);
    for (UINT y = 0; y < height; ++y)
        out.write(static_cast<const char*>(bits.pBits) + static_cast<std::ptrdiff_t>(y) * bits.Pitch, static_cast<std::streamsize>(width) * 4);
    out.close();
    copy->UnlockRect();
    ExitProcess(time >= 3 ? 0 : 3);
}
