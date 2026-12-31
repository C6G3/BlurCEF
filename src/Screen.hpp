#pragma once
// A texture of the car whose picture comes from the plugin: a screen, or everything on the dashboard that glows.

#include "Direct3d.hpp"
#include "game/Textures.hpp"

#include <cstdint>
#include <vector>

namespace blurcef {

class Screen {
public:
    /// `isOwn`: only the player's own car shows it, so the picture of the 3D model is kept for the others.
    Screen(int width, int height, bool isOwn = false) : m_width(width), m_height(height), m_isOwn(isOwn) {}

    /// From now on the game draws the live picture wherever it would draw this texture. Before there is one, it looks as the
    /// texture did. Returns whether it worked.
    bool takeOver(blur::Texture& texture);

    /// Null until it has taken over a texture.
    const IDirect3DTexture9* picture() const { return m_picture.Get(); }

    /// What the cars of others show; null: the same.
    IDirect3DTexture9* usual() const { return m_usual.Get(); }

    /// Puts a part of a picture on the screen. `pixels` is the whole picture, 4 bytes for each: blue, green, red, glow.
    bool show(const std::uint32_t* pixels, const RECT& changed) { return m_picture && copyInto(*m_picture.Get(), pixels, m_width, changed); }
    /// ... or several of them.
    bool show(const std::uint32_t* pixels, const std::vector<RECT>& changed) { return m_picture && copyInto(*m_picture.Get(), pixels, m_width, changed); }

    bool hasSize(int width, int height) const { return m_width == width && m_height == height; }

private:
    bool make(IDirect3DTexture9& before);
    ComPtr<IDirect3DTexture9> copyOf(IDirect3DTexture9& before) const;

    int m_width, m_height;
    bool m_isOwn;
    ComPtr<IDirect3DTexture9> m_picture, m_usual;
};

} // namespace blurcef
