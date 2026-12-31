#include "Electrics.hpp"

#include "BlurElectrics.hpp"

#include <utility>
#include <vector>

namespace blurcef {
namespace {

using namespace std::chrono_literals;

/// The entries of a JSON object, each with its value as JSON. A page has written it, so it is well-formed.
std::vector<std::pair<std::string, std::string>> entriesOf(const std::string& json)
{
    std::vector<std::pair<std::string, std::string>> entries;
    std::size_t at = json.find('{');
    if (at == std::string::npos)
        return entries;
    const auto endOfText = [&](std::size_t from) { // after the first quotation mark
        while (from < json.size() && json[from] != '"')
            from += json[from] == '\\' ? 2 : 1;
        return from;
    };
    for (++at; at < json.size() && json[at] == '"';) {
        const std::size_t name = at + 1, nameEnd = endOfText(name), value = nameEnd + 2;
        std::size_t end = value;
        for (int depth = 0; end < json.size() && (depth > 0 || (json[end] != ',' && json[end] != '}')); ++end) {
            if (json[end] == '"')
                end = endOfText(end + 1);
            else if (json[end] == '{' || json[end] == '[')
                ++depth;
            else if (json[end] == '}' || json[end] == ']')
                --depth;
        }
        if (end >= json.size())
            break;
        std::string plain;
        for (std::size_t i = name; i < nameEnd; ++i)
            plain += json[i] == '\\' && i + 1 < nameEnd ? json[++i] : json[i];
        entries.emplace_back(std::move(plain), json.substr(value, end - value));
        at = end + 1;
    }
    return entries;
}

} // namespace

void Electrics::onSay(std::uint32_t page, const std::string& json)
{
    if (json == "null") {
        const std::lock_guard lock(m_mutex);
        m_pages[page] = 0;
        m_told = {};
        return;
    }
    for (const auto& [name, value] : entriesOf(json))
        if (!electrics::setJson(name, value)) // the page has to hear that it stays as it was
            m_browser.tell(page, kName, "{\"" + name + "\":" + electrics::json(name).value_or("null") + "}");
}

void Electrics::update()
{
    const auto now = std::chrono::steady_clock::now();
    const std::lock_guard lock(m_mutex);
    if (now - m_told < 30ms)
        return;
    m_told = now;
    for (auto page = m_pages.begin(); page != m_pages.end();) {
        if (!m_browser.isOpen(page->first)) {
            page = m_pages.erase(page);
            continue;
        }
        if (const std::string news = electrics::news(page->second); news != "{}")
            m_browser.tell(page->first, kName, news);
        ++page;
    }
}

} // namespace blurcef
