#pragma once
// What a texture of a 3D model looks like in the game's memory: only what the plugin needs.

#include <cstddef>
#include <cstdint>
#include <string_view>

struct IDirect3DTexture9;

namespace blur {

/// The game's own kind of text: up to 15 letters are in the object, longer ones somewhere else.
struct Text {
    union {
        char here[16];
        const char* elsewhere;
    };

    std::string_view get() const { return here[15] != 0 ? elsewhere : here; }
};
static_assert(sizeof(Text) == 16);

struct Texture {
    std::uint32_t memory;       // 00
    std::uint32_t flags;        // 04
    IDirect3DTexture9* picture; // 08  what is drawn with it
    Text name;                  // 0C  as in the 3D model: roadster_glow
};
static_assert(offsetof(Texture, picture) == 0x08 && offsetof(Texture, name) == 0x0C);

} // namespace blur
