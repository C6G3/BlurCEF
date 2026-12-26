#include "Glow.hpp"

#include "Direct3d.hpp"
#include "Hook.hpp"
#include "Log.hpp"

#include <array>

namespace blurcef {
namespace {

constexpr UINT kRenderColour = 207; ///< the register of g_vRenderColour in the shaders of the cars
constexpr std::size_t kSetTexture = 65; ///< the place of SetTexture in the device's table of functions

struct Lit {
    std::atomic<const IDirect3DBaseTexture9*> picture = nullptr;
    std::atomic<float> brightness = 1;
};
std::array<Lit, 16> g_lit; ///< looked through thousands of times per picture, so it is short, and nobody waits for it

HRESULT(WINAPI* g_setTexture)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*) = nullptr;

HRESULT WINAPI onSetTexture(IDirect3DDevice9* graphics, DWORD stage, IDirect3DBaseTexture9* texture)
{
    const HRESULT result = g_setTexture(graphics, stage, texture);
    if (texture == nullptr)
        return result;
    for (const Lit& one : g_lit) {
        if (one.picture.load(std::memory_order_relaxed) == texture) {
            const float colour[4] = {1, 1, 1, one.brightness.load(std::memory_order_relaxed)};
            graphics->SetPixelShaderConstantF(kRenderColour, colour, 1);
            break;
        }
    }
    return result;
}

} // namespace

void setGlow(const IDirect3DTexture9* picture, float brightness)
{
    for (Lit& one : g_lit) {
        const IDirect3DBaseTexture9* nobody = nullptr;
        if (one.picture == picture || one.picture.compare_exchange_strong(nobody, picture)) {
            one.brightness = brightness;
            return;
        }
    }
    warning("There are more than {} screens. The others may go dark at times.", g_lit.size());
}

void forgetGlow(const IDirect3DTexture9* picture)
{
    for (Lit& one : g_lit) {
        const IDirect3DBaseTexture9* wanted = picture;
        one.picture.compare_exchange_strong(wanted, nullptr);
    }
}

bool keepGlowing()
{
    IDirect3DDevice9* const graphics = device();
    if (graphics == nullptr)
        return false;
    void* const target = (*reinterpret_cast<void***>(graphics))[kSetTexture];
    if (hook(reinterpret_cast<std::uintptr_t>(target), &onSetTexture, g_setTexture))
        return true;
    warning("The plugin can't step into the game's device. The screens may go dark at times.");
    return true; // trying again wouldn't help
}

} // namespace blurcef
