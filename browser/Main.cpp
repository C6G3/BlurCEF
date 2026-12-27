// BlurCef.exe and BlurCef.dll: the browser beside the game. The plugin starts it, tells it which pages it needs, and gets their
// pictures. It has no window. BlurCef.exe is CEF's own bootstrap.exe: it locks up the programs that draw the pages, and
// calls RunWinMain() in here.

#include "App.hpp"
#include "Files.hpp"
#include "Link.hpp"
#include "Page.hpp"

#include <windows.h>

#include <shellapi.h>

#include "include/base/cef_callback.h"
#include "include/cef_command_line.h"
#include "include/cef_sandbox_win.h"
#include "include/wrapper/cef_closure_task.h"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <thread>
#include <utility>

namespace {

using namespace blurcef;

/// "value" of "--name=value" in the command line.
std::wstring word(const std::wstring& name)
{
    int count = 0;
    wchar_t** words = CommandLineToArgvW(GetCommandLineW(), &count);
    std::wstring value;
    for (int i = 1; i < count; ++i)
        if (const std::wstring one = words[i]; one.starts_with(L"--" + name + L"="))
            value = one.substr(name.size() + 3);
    LocalFree(words);
    return value;
}

/// The numbers that a message consists of, when it has the right length.
template <class Numbers>
std::optional<Numbers> numbersFrom(const std::string& content)
{
    Numbers numbers;
    if (content.size() != sizeof(numbers))
        return std::nullopt;
    std::memcpy(&numbers, content.data(), sizeof(numbers));
    return numbers;
}

/// Windows lets this program take its time, so that the game gets the power it needs.
void stepBack()
{
    PROCESS_POWER_THROTTLING_STATE state{PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED, PROCESS_POWER_THROTTLING_EXECUTION_SPEED};
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
}

/// The browser of the last game may still be writing down what its pages remember. Only one at a time can use the folder.
void waitForLast(const std::wstring& folder)
{
    constexpr DWORD kMilliseconds = 8000;
    const std::wstring name = L"Local\\BlurCef uses " + std::to_wstring(std::hash<std::wstring>()(folder));
    if (const HANDLE mark = CreateMutexW(nullptr, FALSE, name.c_str())) // Windows takes it back when this program ends
        WaitForSingleObject(mark, kMilliseconds);
}

/// The game is gone. Closing all pages takes a second; if it takes much longer something hangs, and nobody would end that.
void endSoon()
{
    CefPostTask(TID_UI, base::BindOnce(&CefQuitMessageLoop));
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(6));
        TerminateProcess(GetCurrentProcess(), 3);
    }).detach();
}

/// All pages. Only the main thread touches it.
class Pages {
public:
    explicit Pages(Link& link) : m_link(link) {}

    void hear(Head head, std::string content)
    {
        const auto page = m_pages.find(head.about);
        switch (head.what) {
        case Message::Open:
            open(head.about, content);
            break;
        case Message::Close:
            if (page != m_pages.end()) {
                page->second->close();
                m_pages.erase(page);
            }
            break;
        case Message::Rate:
            if (const auto perSecond = numbersFrom<std::uint32_t>(content); perSecond && page != m_pages.end())
                page->second->setRate(*perSecond);
            break;
        case Message::Car:
            if (const auto car = numbersFrom<CarNow>(content))
                for (const auto& [number, one] : m_pages)
                    if (head.about == number || (head.about == kAllPages && one->isWindow()))
                        one->hear(*car);
            break;
        case Message::Reload:
            for (const auto& [number, one] : m_pages)
                one->reload();
            break;
        case Message::Mouse:
            if (const auto mouse = numbersFrom<MouseNow>(content); mouse && page != m_pages.end())
                page->second->use(*mouse);
            break;
        case Message::Key:
            if (const auto key = numbersFrom<KeyNow>(content); key && page != m_pages.end())
                page->second->use(*key);
            break;
        case Message::Focus:
            if (const auto hasFocus = numbersFrom<std::uint32_t>(content); hasFocus && page != m_pages.end())
                page->second->setFocus(*hasFocus != 0);
            break;
        case Message::Tell: {
            const std::size_t end = content.find('\0');
            if (end == std::string::npos)
                break;
            for (const auto& [number, one] : m_pages)
                if (head.about == kAllPages || head.about == number)
                    one->tell(content.substr(0, end), content.substr(end + 1));
            break;
        }
        default:
            break;
        }
    }

    void closeAll()
    {
        for (const auto& [number, page] : m_pages)
            page->close();
        m_pages.clear();
    }

private:
    void open(std::uint32_t number, const std::string& content)
    {
        const std::size_t end = content.find('\0', sizeof(OpenPage));
        const auto about = numbersFrom<OpenPage>(content.substr(0, sizeof(OpenPage)));
        if (!about || end == std::string::npos)
            return;
        const std::wstring memory = CefString(content.substr(end + 1)).ToWString();
        if (const auto page = m_pages.find(number); page != m_pages.end()) {
            page->second->resize(*about, memory);
            return;
        }
        CefRefPtr<Page> page(new Page(m_link, number, *about, content.substr(sizeof(*about), end - sizeof(*about))));
        if (page->open(memory))
            m_pages.emplace(number, page);
    }

    Link& m_link;
    std::map<std::uint32_t, CefRefPtr<Page>> m_pages;
};

} // namespace

CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPTSTR, int, void* sandbox, cef_version_info_t*)
{
    stepBack(); // this one, and each of the programs that draw a page
    const CefMainArgs args(instance);
    const CefRefPtr<App> app(new App(word(L"graphics-card") == L"1"));
    if (const int part = CefExecuteProcess(args, app, sandbox); part >= 0)
        return part; // this was one of the programs that draw a page

    static Link s_link;
    if (!s_link.connect(word(L"pipe")))
        return 1; // nobody has asked for a browser

    CefSettings settings;
    settings.windowless_rendering_enabled = true;
    settings.log_severity = LOGSEVERITY_ERROR;
    // What pages remember (localStorage) stays there, an odometer for example.
    const std::filesystem::path folder = word(L"folder");
    waitForLast(folder.wstring());
    CefString(&settings.root_cache_path) = folder.wstring();
    CefString(&settings.cache_path) = (folder / L"pages").wstring();
    CefString(&settings.log_file) = (folder / L"browser.log").wstring();
    CefString(&settings.locale) = "en-US";
    if (!CefInitialize(args, settings, app, sandbox)) {
        s_link.log(2, "The browser doesn't start (" + std::to_string(CefGetExitCode()) + ").");
        return 2;
    }
    CefRegisterSchemeHandlerFactory(kScheme, "", filesOfGame(s_link));
    {
        Pages pages(s_link);
        s_link.listen([&pages](const Head& head, std::string content) { CefPostTask(TID_UI, base::BindOnce(&Pages::hear, base::Unretained(&pages), head, std::move(content))); },
                      &endSoon);
        const std::uint32_t protocol = kProtocol;
        s_link.send(Message::Ready, 0, {reinterpret_cast<const char*>(&protocol), sizeof(protocol)});
        CefRunMessageLoop();
        s_link.stop();
        pages.closeAll();
        for (int i = 0; i < 50; ++i) // the pages need a moment to go
            CefDoMessageLoopWork();
    }
    CefShutdown();
    return 0;
}
