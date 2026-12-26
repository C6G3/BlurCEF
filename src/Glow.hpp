#pragma once
// Keeps the screens lit.
//
// The game's shader for things that glow (veh_Neon) multiplies their picture with a number of its own, g_vRenderColour.w. The
// game only sets it for lamps. A dashboard gets what the lamp had that was drawn last, maybe one of another car: when that is
// off, the dashboard is dark. So the plugin sets the number whenever the game takes one of its pictures.

#include <atomic>

struct IDirect3DTexture9;

namespace blurcef {

/// From now on this picture glows as brightly as that. 1 is as in the picture, more shines onto what is around it. From any thread.
void setGlow(const IDirect3DTexture9* picture, float brightness);
/// ... or whatever the game makes of it.
void forgetGlow(const IDirect3DTexture9* picture);

/// Steps into the game's device. Only once it has one, and only from the thread that draws. Returns whether it works.
bool keepGlowing();

} // namespace blurcef
