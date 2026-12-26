#include "Screen.hpp"

#include "Log.hpp"

namespace blurcef {

bool Screen::make(IDirect3DTexture9& before)
{
    IDirect3DDevice9* const graphics = device();
    if (graphics == nullptr)
        return false;
    // "Managed": Direct3D keeps a copy, so the picture is still there after the player has switched to another program.
    const HRESULT made = graphics->CreateTexture(static_cast<UINT>(m_width), static_cast<UINT>(m_height), 0, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_picture, nullptr);
    if (FAILED(made)) {
        failure("There is no room for a screen of {} x {} (0x{:08X}).", m_width, m_height, static_cast<unsigned long>(made));
        return false;
    }
    // The game has this library with it, and it knows every kind of picture. Without it the screen is dark until the page comes.
    using Load = HRESULT(WINAPI*)(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR);
    constexpr DWORD kLinear = 3; // D3DX_FILTER_LINEAR
    const HMODULE library = GetModuleHandleW(L"d3dx9_42.dll");
    const auto load = library != nullptr ? reinterpret_cast<Load>(GetProcAddress(library, "D3DXLoadSurfaceFromSurface")) : nullptr;
    ComPtr<IDirect3DSurface9> from, to;
    if (load != nullptr && SUCCEEDED(before.GetSurfaceLevel(0, &from)) && SUCCEEDED(m_picture->GetSurfaceLevel(0, &to)))
        load(to.Get(), nullptr, nullptr, from.Get(), nullptr, nullptr, kLinear, 0);
    return true;
}

bool Screen::takeOver(blur::Texture& texture)
{
    if (texture.picture == nullptr || (!m_picture && !make(*texture.picture)))
        return false;
    // The game's object owns what it points to, so it gets one more reference to ours and gives up its own picture.
    m_picture->AddRef();
    IDirect3DTexture9* const before = texture.picture;
    texture.picture = m_picture.Get();
    before->Release();
    return true;
}

} // namespace blurcef
