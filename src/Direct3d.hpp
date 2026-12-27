#pragma once
// The game's Direct3D 9, and what the plugin needs of it.

#include <windows.h>

#include <d3d9.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

namespace blurcef {

using Microsoft::WRL::ComPtr;

/// The game's device, or null before it has one.
IDirect3DDevice9* device();

/// The picture that the game shows next. Null when there is none.
ComPtr<IDirect3DSurface9> finishedPicture(IDirect3DDevice9& graphics);

/// Copies a part of a picture into the same place of a texture. `pixels` is the whole picture, `width` of them in a row.
bool copyInto(IDirect3DTexture9& texture, const std::uint32_t* pixels, int width, const RECT& part);
/// The same for several parts.
bool copyInto(IDirect3DTexture9& texture, const std::uint32_t* pixels, int width, const std::vector<RECT>& parts);

/// Puts pictures on top of the game's finished one. Afterwards all is as the game had it.
class Canvas {
public:
    Canvas(IDirect3DDevice9& graphics, IDirect3DSurface9& finished);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /// False when the game can't draw now, for example because the player is in another program.
    bool isReady() const { return m_state != nullptr; }

    /// All of a picture, in this place. As browsers have it, its colours are already multiplied with how solid they are.
    void put(IDirect3DTexture9& picture, const RECT& place);

private:
    IDirect3DDevice9& m_graphics;
    ComPtr<IDirect3DStateBlock9> m_state;
    ComPtr<IDirect3DSurface9> m_target, m_depth;
    bool m_isOwnScene = false;
};

} // namespace blurcef
