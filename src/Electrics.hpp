#pragma once
// electrics.values in the pages: the values themselves are in the plugin BlurAddOns, and every page has a copy of them. Without that plugin there are none.

#include "Browser.hpp"

#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace blurcef {

class Electrics {
public:
    /// What the pages say to the plugin under this name, and the other way round.
    static constexpr const char* kName = " electrics";

    explicit Electrics(Browser& browser) : m_browser(browser) {}

    /// A page says something, as JSON: null when it has just begun and needs all of them, or the ones that it writes. From any thread.
    void onSay(std::uint32_t page, const std::string& json);

    /// Now and then: tells every page what has changed since the last time.
    void update();

private:
    Browser& m_browser;
    std::mutex m_mutex;
    std::map<std::uint32_t, unsigned> m_pages; ///< how much each of them knows
    std::chrono::steady_clock::time_point m_told{};
};

} // namespace blurcef
