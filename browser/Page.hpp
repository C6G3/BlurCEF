#pragma once
// One page: on a screen of a car, or in a window over the game's picture. Nobody sees it here: its picture goes to the game, and
// the game says what the player does with mouse and keys.

#include "Link.hpp"
#include "Shade.hpp"
#include "SharedBoard.hpp"

#include "include/cef_client.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace blurcef {

class Page : public CefClient,
             public CefRenderHandler,
             public CefLifeSpanHandler,
             public CefRequestHandler,
             public CefDisplayHandler,
             public CefLoadHandler,
             public CefPermissionHandler,
             public CefJSDialogHandler,
             public CefDownloadHandler,
             public CefKeyboardHandler,
             public CefContextMenuHandler {
public:
    Page(Link& link, std::uint32_t number, const OpenPage& about, std::string address);

    /// Finds the memory for the pictures, and loads the page.
    bool open(const std::wstring& memory);
    /// From now on the pictures have another size and go somewhere else.
    void resize(const OpenPage& about, const std::wstring& memory);
    void close();
    bool isClosed() const { return m_isClosed; }
    /// Over the game's picture, and not on a screen in a car.
    bool isWindow() const { return m_about.isWindow != 0; }

    /// So many pictures per second. 0: nobody looks, so nothing is drawn.
    void setRate(std::uint32_t perSecond);
    /// The newest numbers of the car, for the page and for what glows.
    void hear(const CarNow& car);
    /// Something from a script: a name, and JSON. What comes before the page is there waits for it.
    void tell(const std::string& name, const std::string& value);
    void use(const MouseNow& mouse);
    void use(const KeyNow& key);
    void setFocus(bool hasFocus);
    void reload();

    CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }
    CefRefPtr<CefJSDialogHandler> GetJSDialogHandler() override { return this; }
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
    CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
    CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }

    void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override;
    bool GetScreenInfo(CefRefPtr<CefBrowser> browser, CefScreenInfo& info) override;
    bool GetScreenPoint(CefRefPtr<CefBrowser> browser, int x, int y, int& screenX, int& screenY) override;
    void OnPopupShow(CefRefPtr<CefBrowser> browser, bool isShown) override;
    void OnPopupSize(CefRefPtr<CefBrowser> browser, const CefRect& rect) override;
    void OnPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList& changed, const void* pixels, int width, int height) override;

    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefProcessId source, CefRefPtr<CefProcessMessage> message) override;
    bool OnCursorChange(CefRefPtr<CefBrowser> browser, CefCursorHandle cursor, cef_cursor_type_t type, const CefCursorInfo& custom) override;
    bool OnKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle osEvent) override;

    // What goes wrong in a page is in the log of the plugin.
    bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& text, const CefString& file, int line) override;
    void OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, TransitionType type) override;
    void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode code, const CefString& text, const CefString& address) override;
    void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int status) override;
    void OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus status, int code, const CefString& text) override;
    bool OnRenderProcessUnresponsive(CefRefPtr<CefBrowser> browser, CefRefPtr<CefUnresponsiveProcessCallback> callback) override;

    // A page comes from whoever made the car or the script. It gets the files beside it and nothing else, opens no windows of Windows
    // and asks no questions.
    bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request, bool, bool) override;
    CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>, bool, bool, const CefString&, bool&) override;
    bool OnBeforePopup(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int, const CefString&, const CefString&, cef_window_open_disposition_t, bool, const CefPopupFeatures&, CefWindowInfo&,
                       CefRefPtr<CefClient>&, CefBrowserSettings&, CefRefPtr<CefDictionaryValue>&, bool*) override
    {
        return true;
    }
    bool OnRequestMediaAccessPermission(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, const CefString&, uint32_t, CefRefPtr<CefMediaAccessCallback> callback) override;
    bool OnShowPermissionPrompt(CefRefPtr<CefBrowser>, uint64_t, const CefString&, uint32_t, CefRefPtr<CefPermissionPromptCallback> callback) override;
    bool OnJSDialog(CefRefPtr<CefBrowser>, const CefString&, JSDialogType, const CefString&, const CefString&, CefRefPtr<CefJSDialogCallback>, bool& isSuppressed) override;
    bool CanDownload(CefRefPtr<CefBrowser>, const CefString&, const CefString&) override { return false; }
    void OnBeforeContextMenu(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefContextMenuParams>, CefRefPtr<CefMenuModel> menu) override { menu->Clear(); }

private:
    /// Pictures in memory: four bytes per pixel.
    struct Copy {
        CefRect place; ///< in the page's picture, in pixels
        std::vector<std::uint32_t> pixels;
    };

    void log(std::uint32_t level, const std::string& text);
    void send(CefRefPtr<CefProcessMessage> message);
    void sendTold(const std::string& name, const std::string& value);
    void say(Message what, std::uint32_t value);
    CefRect whole() const { return {0, 0, static_cast<int>(m_about.width), static_cast<int>(m_about.height)}; }
    /// The size of the page itself, in "px".
    CefSize size() const;
    void forgetPicture();
    /// Gives the game a part of the picture, as it shall look there.
    void deliver(CefRect part);

    Link& m_link;
    const std::uint32_t m_number;
    OpenPage m_about;
    const std::string m_address;
    std::unique_ptr<SharedBoard> m_memory;
    CefRefPtr<CefBrowser> m_browser;
    std::vector<std::uint32_t> m_picture; ///< as the page has drawn it
    std::optional<Shade> m_shade;         ///< only on a screen of a car
    Copy m_list;                          ///< an open drop-down list lies over the page
    bool m_hasList = false;
    float m_engine = 1, m_lights = 1;     ///< how far they are on
    double m_time = 0;
    CefRect m_missed;                     ///< what the game hasn't got, because it was using its memory
    bool m_willRetry = false;
    std::vector<std::pair<std::string, std::string>> m_waiting; ///< for the page to be there
    std::map<std::string, std::string> m_told;                  ///< the newest under each name, for a page that is loaded again
    PointerShape m_pointer = PointerShape::Arrow;
    int m_said = 0, m_crashes = 0;
    bool m_hasLoaded = false, m_hasFocus = false;
    bool m_isGood = false; ///< the page is there. What a browser shows in its place when it isn't doesn't belong into the game
    bool m_isClosed = false;
    IMPLEMENT_REFCOUNTING(Page);
};

} // namespace blurcef
