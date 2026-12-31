#include "Browser.hpp"

#include "Log.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <format>
#include <iterator>
#include <thread>

namespace blurcef {
namespace {

using namespace std::chrono_literals;

template <class Value>
std::string bytesOf(const Value& value)
{
    return {reinterpret_cast<const char*>(&value), sizeof(value)};
}

/// The folder in which the browser keeps what pages remember. Only one browser can use it, so a second game on this PC gets another.
std::wstring ownCache()
{
    for (int number = 1;; ++number) {
        const std::wstring name = number == 1 ? L"cache" : std::format(L"cache {}", number);
        const HANDLE mark = CreateMutexW(nullptr, FALSE, (L"Local\\BlurCef " + name).c_str()); // Windows takes it back when the game ends
        if (mark == nullptr || GetLastError() != ERROR_ALREADY_EXISTS)
            return name;
        CloseHandle(mark);
    }
}

std::wstring newName(const wchar_t* what)
{
    static std::atomic<unsigned> s_count = 0;
    return std::format(L"{} {} {} {}", what, GetCurrentProcessId(), GetTickCount64(), ++s_count);
}

std::string utf8(const std::wstring& text)
{
    std::string result(static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

} // namespace

Browser::Order Browser::Opening::order(std::uint32_t page) const { return {Message::Open, page, bytesOf(about) + address + '\0' + utf8(memory)}; }

Browser::Browser(std::filesystem::path folder, BrowserListener& listener) : m_folder(std::move(folder)), m_listener(listener) {}

bool Browser::isInstalled() const
{
    std::error_code missing;
    return std::filesystem::exists(m_folder / L"BlurCef.exe", missing) && std::filesystem::exists(m_folder / L"libcef.dll", missing);
}

std::uint32_t Browser::open(const std::string& address, const OpenPage& about)
{
    auto picture = std::make_shared<SharedBoard>();
    const Opening opening{address, about, newName(L"Local\\BlurCef")};
    if (!picture->create(opening.memory, about.width, about.height)) {
        failure("There is no memory for the pictures of {}.", address);
        return 0;
    }
    std::uint32_t page = 0;
    {
        const std::lock_guard lock(m_mutex);
        page = ++m_count;
        m_openings.emplace(page, opening);
        if (m_isReady) // otherwise it hears about all pages as soon as it is
            introduce(page, opening, m_orders);
    }
    {
        const std::lock_guard lock(m_picturesMutex);
        m_pictures.emplace(page, std::move(picture));
    }
    m_hasWork.notify_one();
    if (!m_isStarted.exchange(true)) {
        std::thread([this] { run(); }).detach();
        std::thread([this] { watchFiles(); }).detach();
    }
    return page;
}

bool Browser::resize(std::uint32_t page, const OpenPage& about)
{
    auto picture = std::make_shared<SharedBoard>();
    const std::wstring memory = newName(L"Local\\BlurCef");
    if (!picture->create(memory, about.width, about.height)) {
        failure("There is no memory for pictures of {} x {}.", about.width, about.height);
        return false;
    }
    {
        const std::lock_guard lock(m_mutex);
        const auto opening = m_openings.find(page);
        if (opening == m_openings.end())
            return false;
        const std::uint32_t perSecond = opening->second.about.perSecond;
        opening->second.about = about;
        opening->second.about.perSecond = perSecond;
        opening->second.memory = memory;
        if (m_isReady)
            m_orders.push_back(opening->second.order(page));
    }
    {
        const std::lock_guard lock(m_picturesMutex);
        m_pictures.insert_or_assign(page, std::move(picture));
    }
    m_hasWork.notify_one();
    return true;
}

void Browser::close(std::uint32_t page)
{
    {
        const std::lock_guard lock(m_picturesMutex);
        m_pictures.erase(page);
    }
    {
        const std::lock_guard lock(m_mutex);
        m_openings.erase(page);
    }
    send({Message::Close, page, {}});
}

bool Browser::isOpen(std::uint32_t page)
{
    const std::lock_guard lock(m_mutex);
    return m_openings.contains(page);
}

void Browser::setRate(std::uint32_t page, std::uint32_t perSecond)
{
    {
        const std::lock_guard lock(m_mutex);
        if (const auto opening = m_openings.find(page); opening != m_openings.end())
            opening->second.about.perSecond = perSecond;
    }
    send({Message::Rate, page, bytesOf(perSecond)});
}

void Browser::tell(std::uint32_t page, const CarNow& car) { send({Message::Car, page, bytesOf(car)}); }

void Browser::tell(std::uint32_t page, const std::string& name, const std::string& value) { send({Message::Tell, page, name + '\0' + value}); }

void Browser::tellAll(const std::string& name, const std::string& value)
{
    {
        const std::lock_guard lock(m_mutex);
        m_known.insert_or_assign(name, value);
        if (!m_isReady) // introduce() says it then
            return;
    }
    tell(kAllPages, name, value);
}

/// A new page, and what all the others know already.
void Browser::introduce(std::uint32_t page, const Opening& opening, std::deque<Order>& orders) const
{
    orders.push_back(opening.order(page));
    for (const auto& [name, value] : m_known)
        orders.push_back({Message::Tell, page, name + '\0' + value});
}

void Browser::use(std::uint32_t page, const MouseNow& mouse) { send({Message::Mouse, page, bytesOf(mouse)}); }

void Browser::use(std::uint32_t page, const KeyNow& key) { send({Message::Key, page, bytesOf(key)}); }

void Browser::setFocus(std::uint32_t page, bool hasFocus) { send({Message::Focus, page, bytesOf(std::uint32_t{hasFocus})}); }

void Browser::send(Order order)
{
    constexpr std::size_t kMost = 5000;
    const auto isMove = [](const Order& one) {
        MouseNow::What what{};
        if (one.what != Message::Mouse || one.content.size() < sizeof(what))
            return false;
        std::memcpy(&what, one.content.data(), sizeof(what));
        return what == MouseNow::What::Move;
    };
    {
        const std::lock_guard lock(m_mutex);
        const bool isForNow = order.what == Message::Car || order.what == Message::Mouse || order.what == Message::Key;
        if (m_isOver || (!m_isReady && isForNow))
            return;
        // When the browser is slow, only the newest numbers of a car count, and only the last place of the mouse.
        const auto isOlder = [&order](const Order& one) { return one.what == Message::Car && one.about == order.about; };
        const auto older = order.what == Message::Car ? std::ranges::find_if(m_orders, isOlder) : m_orders.end();
        const bool isNewer = !m_orders.empty() && isMove(order) && isMove(m_orders.back()) && m_orders.back().about == order.about;
        if (older != m_orders.end())
            *older = std::move(order);
        else if (isNewer)
            m_orders.back() = std::move(order);
        else if (m_orders.size() < kMost)
            m_orders.push_back(std::move(order));
    }
    m_hasWork.notify_one();
}

bool Browser::update(std::uint32_t page, const std::function<bool(const std::uint32_t* pixels, const RECT& changed)>& show)
{
    const std::lock_guard lock(m_picturesMutex);
    const auto picture = m_pictures.find(page);
    if (picture == m_pictures.end() || !picture->second->lock(0))
        return false;
    Board& board = picture->second->board();
    const RECT changed{board.left, board.top, board.right, board.bottom};
    const bool isNew = changed.left < changed.right && changed.top < changed.bottom && show(picture->second->pixels(), changed);
    if (isNew)
        board.left = board.top = board.right = board.bottom = 0;
    picture->second->unlock();
    return isNew;
}

bool Browser::look(std::uint32_t page, std::uint32_t& known, const std::function<void(const std::uint32_t* pixels)>& look)
{
    constexpr DWORD kPatience = 4; // milliseconds: then the browser is drawing
    std::shared_ptr<SharedBoard> picture; // so the game doesn't have to wait for what happens here
    {
        const std::lock_guard lock(m_picturesMutex);
        if (const auto found = m_pictures.find(page); found != m_pictures.end())
            picture = found->second;
    }
    if (picture == nullptr || !picture->lock(kPatience))
        return false;
    const std::uint32_t newest = picture->board().pictures;
    const bool isNew = newest != known;
    if (isNew) {
        look(picture->pixels());
        known = newest;
    }
    picture->unlock();
    return isNew;
}

void Browser::forgetPicture(std::uint32_t page)
{
    const std::lock_guard lock(m_picturesMutex);
    const auto picture = m_pictures.find(page);
    if (picture == m_pictures.end() || !picture->second->lock(5))
        return;
    Board& board = picture->second->board();
    board.left = board.top = board.right = board.bottom = 0;
    picture->second->unlock();
}

std::optional<int> Browser::solidAt(std::uint32_t page, int x, int y)
{
    const std::lock_guard lock(m_picturesMutex);
    const auto picture = m_pictures.find(page);
    if (picture == m_pictures.end())
        return 0;
    if (!picture->second->lock(0))
        return std::nullopt;
    const Board& board = picture->second->board();
    const bool isInside = x >= 0 && y >= 0 && x < static_cast<int>(board.width) && y < static_cast<int>(board.height);
    const int solid = isInside ? static_cast<int>(picture->second->pixels()[static_cast<std::size_t>(y) * board.width + static_cast<std::size_t>(x)] >> 24) : 0;
    picture->second->unlock();
    return solid;
}

bool Browser::start(const std::wstring& pipe)
{
    static const std::wstring s_cache = ownCache();
    const std::filesystem::path program = m_folder / L"BlurCef.exe";
    std::wstring line = std::format(L"\"{}\" --pipe=\"{}\" --folder=\"{}\"", program.wstring(), pipe, (m_folder / s_cache).wstring());
    STARTUPINFOW about{.cb = sizeof(STARTUPINFOW)};
    PROCESS_INFORMATION process{};
    // The game comes first when both want the processor.
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, BELOW_NORMAL_PRIORITY_CLASS, nullptr, m_folder.c_str(), &about, &process)) {
        failure("BlurCef.exe doesn't start (Windows error {}).", GetLastError());
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

void Browser::run()
{
    constexpr int kTries = 3;
    for (int i = 0; i < kTries; ++i) {
        const std::wstring name = newName(L"\\\\.\\pipe\\BlurCef");
        Pipe pipe;
        if (!pipe.create(name) || !start(name))
            break;
        if (!pipe.waitForOther(30'000)) {
            failure("The browser doesn't answer.");
            continue;
        }
        std::atomic<bool> isOver = false;
        std::thread writer([&] { work(pipe, isOver); });
        Head head{};
        std::string content;
        while (pipe.read(head, content))
            hear(pipe, head, content);
        {
            const std::lock_guard lock(m_mutex);
            m_isReady = false;
            m_orders.clear();
            isOver = true;
        }
        m_hasWork.notify_all();
        writer.join();
        warning("The browser is gone.{}", i + 1 < kTries ? " It is started again." : " The screens stay as they are now.");
        for (const std::uint32_t page : pages())
            m_listener.onLeave(page, true); // nobody could use a window without a browser
        std::this_thread::sleep_for(1s);
    }
    const std::lock_guard lock(m_mutex);
    m_isOver = true;
    m_orders.clear();
}

std::vector<std::uint32_t> Browser::pages()
{
    const std::lock_guard lock(m_mutex);
    std::vector<std::uint32_t> result;
    for (const auto& [page, opening] : m_openings)
        result.push_back(page);
    return result;
}

void Browser::work(Pipe& pipe, const std::atomic<bool>& isOver)
{
    for (;;) {
        Order order{};
        {
            std::unique_lock lock(m_mutex);
            m_hasWork.wait(lock, [&] { return isOver || (m_isReady && !m_orders.empty()); }); // before that, only the pages are missing in there
            if (isOver)
                return;
            order = std::move(m_orders.front());
            m_orders.pop_front();
        }
        if (!pipe.write(order.what, order.about, order.content))
            return;
    }
}

/// Whoever makes a page sees at once what he has changed, while the game runs.
void Browser::watchFiles()
{
    for (;;) {
        std::this_thread::sleep_for(2s);
        std::map<std::pair<std::uint32_t, std::string>, std::size_t> known;
        {
            const std::lock_guard lock(m_mutex);
            known = m_asked;
        }
        const bool isChanged = std::ranges::any_of(known, [&](const auto& one) {
            const std::optional<std::string> now = m_listener.onFile(one.first.first, one.first.second);
            return now && std::hash<std::string>()(*now) != one.second; // while it is being saved it may be gone for a moment
        });
        if (!isChanged)
            continue;
        std::this_thread::sleep_for(300ms); // most programs save more than one file
        send({Message::Reload, kAllPages, {}});
        std::this_thread::sleep_for(3s);
    }
}

void Browser::hear(Pipe& pipe, const Head& head, const std::string& content)
{
    std::uint32_t number = 0; // stands in front of most
    if (content.size() >= sizeof(number))
        std::memcpy(&number, content.data(), sizeof(number));
    const std::string text = content.size() > sizeof(number) ? content.substr(sizeof(number)) : "";
    switch (head.what) {
    case Message::Ready: {
        if (number != kProtocol) {
            failure("BlurCef.exe is from another version of the plugin. Unpack the whole zip once more.");
            pipe.stop();
            return;
        }
        info("The browser runs.");
        const std::lock_guard lock(m_mutex);
        std::deque<Order> orders;
        for (const auto& [page, opening] : m_openings)
            introduce(page, opening, orders);
        std::ranges::move(m_orders, std::back_inserter(orders)); // what was said to these pages meanwhile
        m_orders = std::move(orders);
        m_isReady = true;
        m_hasWork.notify_one();
        break;
    }
    case Message::Ask: {
        const std::optional<std::string> file = m_listener.onFile(number, text);
        {
            const std::lock_guard lock(m_mutex);
            m_asked[{number, text}] = std::hash<std::string>()(file.value_or(""));
        }
        pipe.write(file ? Message::File : Message::NoFile, head.about, file.value_or(""));
        break;
    }
    case Message::Say:
        if (const std::size_t end = content.find('\0'); end != std::string::npos)
            m_listener.onSay(head.about, content.substr(0, end), content.substr(end + 1));
        break;
    case Message::Pointer:
        m_listener.onPointer(head.about, static_cast<PointerShape>(number));
        break;
    case Message::Typing:
        m_listener.onTyping(head.about, number != 0);
        break;
    case Message::Leave:
        m_listener.onLeave(head.about, number != 0);
        break;
    case Message::Log:
        writeLog(number >= 2 ? Level::Error : number == 1 ? Level::Warning : Level::Info, text);
        break;
    default:
        break;
    }
}

} // namespace blurcef
