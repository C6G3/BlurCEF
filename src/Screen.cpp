#include "Screen.hpp"

#include "Log.hpp"

namespace blurcef {

/// A picture of our own that looks as the texture does now. Null: there is no room for it.
ComPtr<IDirect3DTexture9> Screen::copyOf(IDirect3DTexture9& before) const
{
    IDirect3DDevice9* const graphics = device();
    if (graphics == nullptr)
        return {};
    ComPtr<IDirect3DTexture9> copy;
    // "Managed": Direct3D keeps a copy, so the picture is still there after the player has switched to another program.
    const HRESULT made = graphics->CreateTexture(static_cast<UINT>(m_width), static_cast<UINT>(m_height), 0, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &copy, nullptr);
    if (FAILED(made)) {
        failure("There is no room for a screen of {} x {} (0x{:08X}).", m_width, m_height, static_cast<unsigned long>(made));
        return {};
    }
    // The game has this library with it, and it knows every kind of picture. Without it the screen is dark until the page comes.
    using Load = HRESULT(WINAPI*)(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR);
    constexpr DWORD kLinear = 3; // D3DX_FILTER_LINEAR
    const HMODULE library = GetModuleHandleW(L"d3dx9_42.dll");
    const auto load = library != nullptr ? reinterpret_cast<Load>(GetProcAddress(library, "D3DXLoadSurfaceFromSurface")) : nullptr;
    ComPtr<IDirect3DSurface9> from, to;
    if (load != nullptr && SUCCEEDED(before.GetSurfaceLevel(0, &from)) && SUCCEEDED(copy->GetSurfaceLevel(0, &to)))
        load(to.Get(), nullptr, nullptr, from.Get(), nullptr, nullptr, kLinear, 0);
    return copy;
}

bool Screen::make(IDirect3DTexture9& before)
{
    m_picture = copyOf(before);
    if (m_picture && m_isOwn)
        m_usual = copyOf(before);
    return m_picture != nullptr;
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
