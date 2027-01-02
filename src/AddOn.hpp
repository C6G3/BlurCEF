#pragma once
// An add-on car says itself what is live in it, and brings the pages for that. Another plugin, BlurAddOns (0.11 or newer), knows
// its files, whether the add-on is a folder or a single one.

#include <cstdint>
#include <optional>
#include <string>

namespace blurcef {

/// "BlurCef.json", or "BlurCef\\dash.html". Nothing when it isn't there, or when the car is one of the game's own.
std::optional<std::string> fileOfAddOn(std::uint32_t car, const std::string& file);

} // namespace blurcef
