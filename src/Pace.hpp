#pragma once
// How fast the game draws. A page that draws more often than the game does wastes what the game needs itself.

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace blurcef {

class Pace {
public:
    /// The game draws another picture. Returns how many per second a page may draw at the moment, 5 to 60.
    std::uint32_t next()
    {
        const Clock::time_point now = Clock::now();
        const float real = std::min(std::chrono::duration<float>(now - m_last).count(), 0.5f);
        m_last = now;
        m_seconds += (real - m_seconds) * std::min(real / 0.7f, 1.0f); // evened out
        return static_cast<std::uint32_t>(std::clamp(1.15f / std::max(m_seconds, 0.01f), 5.0f, 60.0f));
    }

    /// Seconds since the last picture.
    float sinceLast() const { return std::chrono::duration<float>(Clock::now() - m_last).count(); }

    /// Small changes aren't worth a message to the browser.
    static bool isWorthIt(std::uint32_t before, std::uint32_t now) { return before != now && (before == 0 || now == 0 || std::max(before, now) * 4 > std::min(before, now) * 5); }

private:
    using Clock = std::chrono::steady_clock;
    Clock::time_point m_last{};
    float m_seconds = 0; ///< from one picture to the next
};

} // namespace blurcef
