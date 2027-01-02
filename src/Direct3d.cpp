#include "Direct3d.hpp"

#include "game/Addresses.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace blurcef {

IDirect3DDevice9* device()
{
    const auto display = *reinterpret_cast<const std::uintptr_t*>(blur::address::kDisplay);
    return display != 0 ? *reinterpret_cast<IDirect3DDevice9* const*>(display + blur::address::kDeviceInDisplay) : nullptr;
}

ComPtr<IDirect3DSurface9> finishedPicture(IDirect3DDevice9& graphics)
{
    ComPtr<IDirect3DSurface9> picture;
    graphics.GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &picture);
    return picture;
}

bool copyInto(IDirect3DTexture9& texture, const std::uint32_t* pixels, int width, const RECT& part) { return copyInto(texture, pixels, width, std::vector<RECT>{part}); }

bool copyInto(IDirect3DTexture9& texture, const std::uint32_t* pixels, int width, const std::vector<RECT>& parts)
{
    if (parts.empty())
        return false;
    RECT all = parts.front(); // the smallest one with all of them in it. What lies in between stays as it is
    for (const RECT& part : parts)
        all = {std::min(all.left, part.left), std::min(all.top, part.top), std::max(all.right, part.right), std::max(all.bottom, part.bottom)};
    D3DLOCKED_RECT locked{};
    if (all.left >= all.right || all.top >= all.bottom || FAILED(texture.LockRect(0, &locked, &all, 0)))
        return false;
    for (const RECT& part : parts) {
        const std::size_t bytes = static_cast<std::size_t>(std::max(part.right - part.left, 0L)) * 4;
        for (LONG y = part.top; y < part.bottom; ++y)
            std::memcpy(static_cast<char*>(locked.pBits) + static_cast<std::ptrdiff_t>(locked.Pitch) * (y - all.top) + static_cast<std::ptrdiff_t>(part.left - all.left) * 4,
                        pixels + static_cast<std::ptrdiff_t>(width) * y + part.left, bytes);
    }
    texture.UnlockRect(0);
    return true;
}

Canvas::Canvas(IDirect3DDevice9& graphics, IDirect3DSurface9& finished) : m_graphics(graphics)
{
    D3DSURFACE_DESC size{};
    if (graphics.TestCooperativeLevel() != D3D_OK || FAILED(finished.GetDesc(&size)) || FAILED(graphics.CreateStateBlock(D3DSBT_ALL, &m_state)) || FAILED(m_state->Capture()))
        return; // (some drivers don't keep everything without the second call)
    graphics.GetRenderTarget(0, &m_target);
    graphics.GetDepthStencilSurface(&m_depth);
    graphics.SetRenderTarget(0, &finished);
    graphics.SetDepthStencilSurface(nullptr);
    m_isOwnScene = SUCCEEDED(graphics.BeginScene());

    const D3DVIEWPORT9 whole{0, 0, size.Width, size.Height, 0, 1};
    graphics.SetViewport(&whole);
    graphics.SetVertexShader(nullptr);
    graphics.SetPixelShader(nullptr);
    graphics.SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> kStates[] = {
        {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_LIGHTING, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0x7}, {D3DRS_CLIPPING, TRUE},
        {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
        {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}};
    for (const auto& [name, value] : kStates)
        graphics.SetRenderState(name, value);
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> kStage[] = {
        {D3DTSS_COLOROP, D3DTOP_SELECTARG1}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_ALPHAOP, D3DTOP_SELECTARG1}, {D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
        {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
    for (const auto& [name, value] : kStage)
        graphics.SetTextureStageState(0, name, value);
    graphics.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    graphics.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> kSampler[] = {
        {D3DSAMP_MINFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_NONE},
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_SRGBTEXTURE, FALSE}};
    for (const auto& [name, value] : kSampler)
        graphics.SetSamplerState(0, name, value);
}

Canvas::~Canvas()
{
    if (!isReady())
        return;
    if (m_isOwnScene)
        m_graphics.EndScene();
    m_graphics.SetRenderTarget(0, m_target.Get());
    m_graphics.SetDepthStencilSurface(m_depth.Get());
    m_state->Apply();
}

void Canvas::put(IDirect3DTexture9& picture, const RECT& place)
{
    struct Corner {
        float x, y, z, w, u, v;
    };
    // Direct3D 9 counts from the middle of the pixels.
    const float left = static_cast<float>(place.left) - 0.5f, top = static_cast<float>(place.top) - 0.5f;
    const float right = static_cast<float>(place.right) - 0.5f, bottom = static_cast<float>(place.bottom) - 0.5f;
    const Corner fan[] = {{left, top, 0, 1, 0, 0}, {right, top, 0, 1, 1, 0}, {right, bottom, 0, 1, 1, 1}, {left, bottom, 0, 1, 0, 1}};
    m_graphics.SetTexture(0, &picture);
    m_graphics.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, fan, sizeof(Corner));
}

} // namespace blurcef
