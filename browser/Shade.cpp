#include "Shade.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <emmintrin.h>
#include <utility>

namespace blurcef {
namespace {

/// The game shows what glows 1.55 times as bright as it is: in the middle of the scale it is white already (measured in a race, with
/// patches of grey). So most colours go there darker than the page has them, and look in the car as in a browser. Only the
/// brightest keep all their light, and shine onto what is around them. In parts of 256; what is lost in rounding is in the second.
constexpr int kDarker = 165, kRest = 94;

int shownAs(int colour)
{
    const int second = colour * colour >> 8, fourth = second * second >> 8, sixth = fourth * second >> 8;
    return colour * (kDarker + (kRest * sixth >> 8)) >> 8;
}

/// The same for eight numbers at once.
__m128i shownAs(__m128i colours)
{
    const auto product = [](__m128i a, __m128i b) { return _mm_srli_epi16(_mm_mullo_epi16(a, b), 8); };
    const __m128i second = product(colours, colours), fourth = product(second, second), sixth = product(fourth, second);
    return product(colours, _mm_add_epi16(_mm_set1_epi16(kDarker), product(_mm_set1_epi16(kRest), sixth)));
}

/// Colours times `strength` (0 to 1), and `glow` as the fourth number.
void paint(const std::uint32_t* from, std::uint32_t* to, std::size_t count, float strength, float glow)
{
    // Where the page is clear its colours are 0, so it lies on black already.
    const auto times = static_cast<int>(std::lround(strength * 256));
    const std::uint32_t fourth = static_cast<std::uint32_t>(std::lround(glow * 255)) << 24;
    const __m128i zero = _mm_setzero_si128(), factor = _mm_set1_epi16(static_cast<short>(times));
    const __m128i colours = _mm_set1_epi32(0xFFFFFF), alpha = _mm_set1_epi32(static_cast<int>(fourth));
    const auto half = [&](__m128i numbers) { return _mm_srli_epi16(_mm_mullo_epi16(shownAs(numbers), factor), 8); };
    for (; count >= 4; count -= 4, from += 4, to += 4) {
        const __m128i pixels = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from));
        const __m128i both = _mm_packus_epi16(half(_mm_unpacklo_epi8(pixels, zero)), half(_mm_unpackhi_epi8(pixels, zero)));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(to), _mm_or_si128(_mm_and_si128(both, colours), alpha));
    }
    for (; count > 0; --count, ++from, ++to) {
        const auto part = [&](int shift) { return static_cast<std::uint32_t>(shownAs(static_cast<int>(*from >> shift & 0xFF)) * times >> 8) << shift; };
        *to = part(0) | part(8) | part(16) | fourth;
    }
}

} // namespace

std::vector<Zone> zonesFrom(std::string_view text)
{
    std::vector<Zone> zones;
    while (!text.empty()) {
        std::string_view line = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(line.size() + 1, text.size()));
        const std::string_view name = line.substr(0, line.find(' '));
        line.remove_prefix(std::min(name.size() + 1, line.size()));
        if (name != "engine" && name != "lights" && name != "always")
            continue;
        int edges[4]{};
        bool isGood = true;
        for (int& edge : edges) {
            const auto [end, error] = std::from_chars(line.data(), line.data() + line.size(), edge);
            isGood = isGood && error == std::errc();
            line.remove_prefix(std::min<std::size_t>(static_cast<std::size_t>(end - line.data()) + 1, line.size()));
        }
        if (isGood && edges[0] < edges[2] && edges[1] < edges[3])
            zones.push_back({{edges[0], edges[1], edges[2] - edges[0], edges[3] - edges[1]}, name == "engine" ? Glow::Engine : name == "lights" ? Glow::Lights : Glow::Always});
    }
    return zones;
}

Shade::Shade(int width, int height, Glow usual) : m_width(width), m_height(height), m_usual(usual), m_glows(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), usual) {}

bool Shade::setZones(std::vector<Zone> zones)
{
    if (zones == m_zones)
        return false;
    m_zones = std::move(zones);
    std::ranges::fill(m_glows, m_usual);
    for (const Zone& zone : m_zones) {
        const int left = std::clamp(zone.area.x, 0, m_width), right = std::clamp(zone.area.x + zone.area.width, 0, m_width);
        const int top = std::clamp(zone.area.y, 0, m_height), bottom = std::clamp(zone.area.y + zone.area.height, 0, m_height);
        for (int y = top; y < bottom; ++y)
            std::fill_n(m_glows.begin() + static_cast<std::ptrdiff_t>(y) * m_width + left, right - left, zone.glow);
    }
    return true;
}

bool Shade::setPower(float engine, float lights)
{
    engine = std::clamp(engine, 0.0f, 1.0f);
    lights = std::clamp(lights, 0.0f, 1.0f);
    const bool isDifferent = engine != m_engine || lights != m_lights;
    m_engine = engine;
    m_lights = lights;
    return isDifferent;
}

void Shade::apply(const std::uint32_t* from, std::uint32_t* to, const CefRect& part) const
{
    for (int y = part.y; y < part.y + part.height; ++y) {
        const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width);
        const std::size_t end = row + static_cast<std::size_t>(part.x + part.width);
        for (std::size_t at = row + static_cast<std::size_t>(part.x); at < end;) {
            const Glow glow = m_glows[at];
            std::size_t next = at + 1;
            while (next < end && m_glows[next] == glow)
                ++next;
            constexpr float kByDay = 0.1f; // print can still be read when its lamps are off, also in the shade of a cabin
            paint(from + at, to + at, next - at, glow == Glow::Engine ? m_engine : 1, glow == Glow::Lights ? std::max(m_lights, kByDay) : 1);
            at = next;
        }
    }
}

} // namespace blurcef
