#pragma once
// Keeps the screens lit.
//
// The game's shader for things that glow (veh_Neon) multiplies their picture with a number of its own, g_vRenderColour.w. The
// game only sets it for lamps. A dashboard gets what the lamp had that was drawn last, maybe one of another car: when that is
// off, the dashboard is dark. So the plugin sets the number whenever the game takes one of its pictures.

struct IDirect3DTexture9;

namespace blurcef {

/// Written into the colour of a lamp, which the game hands to its shaders and they don't use: the lamp is on the player's own car.
inline constexpr float kOwnLamp = 1.0625f;

/// From now on this picture glows as brightly as that. 1 is as in the picture, more shines onto what is around it. From any thread.
/// `usual`: what lamps on other cars show instead, as bright as the game has them. Null: the same.
void setGlow(const IDirect3DTexture9* picture, float brightness, IDirect3DTexture9* usual = nullptr);
/// ... or whatever the game makes of it.
void forgetGlow(const IDirect3DTexture9* picture);

/// Steps into the game's device. Only once it has one, and only from the thread that draws. Returns whether it works.
bool keepGlowing();

} // namespace blurcef
