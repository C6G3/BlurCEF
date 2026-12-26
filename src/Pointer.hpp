#pragma once
// What the pointers of Windows look like. The game hides the real one when it fills the screen, so the plugin draws its own.

#include "Protocol.hpp"

#include <cstdint>
#include <vector>

namespace blurcef {

struct PointerPicture {
    int width = 0, height = 0;
    int tipX = 0, tipY = 0;            ///< the pixel that points
    std::vector<std::uint32_t> pixels; ///< as browsers have them: the colours are multiplied with how solid they are
};

/// As the player has chosen them in Windows. Empty for PointerShape::None.
PointerPicture pictureOf(PointerShape shape);

} // namespace blurcef
