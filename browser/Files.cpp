#include "Files.hpp"

#include "include/cef_parser.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace blurcef {
namespace {

/// Browsers believe what they are told about a file, not its name.
std::string kindOf(const std::string& file)
{
    const std::size_t dot = file.find_last_of('.');
    const std::string ending = dot == std::string::npos ? "" : file.substr(dot + 1);
    if (ending == "js" || ending == "mjs")
        return "text/javascript";
    if (ending == "wasm")
        return "application/wasm";
    const std::string known = CefGetMimeType(ending).ToString();
    return known.empty() ? "application/octet-stream" : known;
}

/// Whose files are behind this part of an address: "car1824408423" or "scripts". A browser takes a bare number for the address of a
/// computer.
std::optional<std::uint32_t> ownerFrom(std::string_view host)
{
    constexpr std::string_view kCar = "car", kScripts = "scripts";
    if (host == kScripts)
        return kOfScripts;
    std::uint32_t car = 0;
    if (!host.starts_with(kCar) || std::from_chars(host.data() + kCar.size(), host.data() + host.size(), car).ptr != host.data() + host.size() || car == kOfScripts)
        return std::nullopt;
    return car;
}

class FileOfGame : public CefResourceHandler {
public:
    explicit FileOfGame(Link& link) : m_link(link) {}

    bool Open(CefRefPtr<CefRequest> request, bool& isDecided, CefRefPtr<CefCallback> callback) override
    {
        CefURLParts parts;
        isDecided = true;
        if (!CefParseURL(request->GetURL(), parts))
            return false;
        const std::optional<std::uint32_t> owner = ownerFrom(CefString(&parts.host).ToString());
        if (!owner)
            return false;
        m_file = CefURIDecode(CefString(&parts.path), true, static_cast<cef_uri_unescape_rule_t>(UU_SPACES | UU_URL_SPECIAL_CHARS_EXCEPT_PATH_SEPARATORS)).ToString();
        m_file.erase(0, m_file.find_first_not_of('/'));
        std::ranges::replace(m_file, '/', '\\');
        isDecided = false;
        m_link.ask(*owner, m_file, [self = CefRefPtr<FileOfGame>(this), callback](std::optional<std::string> content) {
            self->m_isThere = content.has_value();
            self->m_content = std::move(content).value_or("");
            callback->Continue();
        });
        return true;
    }

    void GetResponseHeaders(CefRefPtr<CefResponse> response, int64_t& length, CefString&) override
    {
        response->SetStatus(m_isThere ? 200 : 404);
        response->SetMimeType(m_isThere ? kindOf(m_file) : "text/plain");
        response->SetCharset("utf-8");
        response->SetHeaderByName("Cache-Control", "no-store", true); // whoever makes the page may be changing it
        length = static_cast<int64_t>(m_content.size());
    }

    bool Read(void* out, int room, int& count, CefRefPtr<CefResourceReadCallback>) override
    {
        count = static_cast<int>(std::min<std::size_t>(m_content.size() - m_place, static_cast<std::size_t>(room)));
        std::memcpy(out, m_content.data() + m_place, static_cast<std::size_t>(count));
        m_place += static_cast<std::size_t>(count);
        return count > 0;
    }

    void Cancel() override {}

private:
    Link& m_link;
    std::string m_file;
    std::string m_content;
    std::size_t m_place = 0;
    bool m_isThere = false;
    IMPLEMENT_REFCOUNTING(FileOfGame);
};

class Factory : public CefSchemeHandlerFactory {
public:
    explicit Factory(Link& link) : m_link(link) {}
    CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, const CefString&, CefRefPtr<CefRequest>) override { return new FileOfGame(m_link); }

private:
    Link& m_link;
    IMPLEMENT_REFCOUNTING(Factory);
};

class Guard : public CefResourceRequestHandler {
public:
    explicit Guard(std::string page) : m_page(std::move(page)) {}

    cef_return_value_t OnBeforeResourceLoad(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> request, CefRefPtr<CefCallback>) override
    {
        return isAllowed(request->GetURL(), m_page) ? RV_CONTINUE : RV_CANCEL;
    }

private:
    std::string m_page;
    IMPLEMENT_REFCOUNTING(Guard);
};

} // namespace

CefRefPtr<CefSchemeHandlerFactory> filesOfGame(Link& link) { return new Factory(link); }

CefRefPtr<CefResourceRequestHandler> guard(const std::string& page) { return new Guard(page); }

bool isAllowed(const CefString& address, const std::string& page)
{
    constexpr std::string_view kBeginning = "blurcef://";
    const std::string home = page.substr(0, page.find('/', kBeginning.size()) + 1); // blurcef://car1824408423/
    const std::string text = address.ToString();
    return std::ranges::any_of(std::initializer_list<std::string>{home, "data:", "blob:" + home, "about:blank"}, [&](const std::string& beginning) { return text.starts_with(beginning); });
}

} // namespace blurcef
