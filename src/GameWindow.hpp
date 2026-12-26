#pragma once
// Steps into what the game does with its window: into the picture it has finished, and into the mouse and the keys. All of that only
// from the first window of a page on.

#include "Windows.hpp"

#include <array>
#include <mutex>

namespace blurcef {

class GameWindow {
public:
    explicit GameWindow(Windows& windows);
    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;

    /// Call it before a window is opened. When the game has no Direct3D yet, it waits for that beside the game.
    void begin();

private:
    static HRESULT WINAPI onPresent(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
    static HRESULT WINAPI onPresentChain(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
    static LRESULT __fastcall onWindowMessage(void* window, void*, HWND, UINT, WPARAM, LPARAM);
    static void __fastcall onPollKeyboard(char* keyboard, void*);
    static HRESULT __stdcall acquireKeyboard(void*);
    static HRESULT __stdcall readKeyboard(void*, DWORD, void*);

    void hookPicture(IDirect3DDevice9& graphics);
    void draw(IDirect3DDevice9& graphics);
    void hideKeys(unsigned char* keys, std::size_t count);

    Windows& m_windows;
    std::once_flag m_begun;
    std::array<bool, 256> m_hidden{}; ///< keys, by the numbers of DirectInput, that the game mustn't see before they have come up again
};

} // namespace blurcef
