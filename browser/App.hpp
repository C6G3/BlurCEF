#pragma once
// What holds for the whole browser: its switches, and the object "BlurCef" in every page.

#include "Protocol.hpp"

#include "include/cef_app.h"

#include <map>
#include <set>

namespace blurcef {

/// Messages from the browser to its pages.
inline constexpr char kCarMessage[] = "car", kTellMessage[] = "tell";
/// ... and back.
inline constexpr char kSayMessage[] = "say";
/// What a page is told about itself when it is made.
inline constexpr char kIsWindow[] = "is window";

class App : public CefApp, public CefRenderProcessHandler {
public:
    explicit App(bool mayUseGraphicsCard) : m_mayUseGraphicsCard(mayUseGraphicsCard) {}

    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
    void OnBeforeCommandLineProcessing(const CefString& process, CefRefPtr<CefCommandLine> line) override;
    void OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) override;

    // In the program that draws a page:
    void OnBrowserCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDictionaryValue> extra) override;
    void OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefV8Context> context) override;
    void OnContextReleased(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefV8Context> context) override;
    bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefProcessId source, CefRefPtr<CefProcessMessage> message) override;

private:
    struct Page {
        CefRefPtr<CefV8Context> context;
        CefRefPtr<CefV8Value> hear; ///< (name, value, seconds, whether the value is JSON)
    };
    bool m_mayUseGraphicsCard;
    std::map<int, Page> m_pages; ///< by the number of the browser
    std::set<int> m_windows;     ///< those that lie over the game's picture
    IMPLEMENT_REFCOUNTING(App);
};

/// The numbers of the car, as a message for the pages.
CefRefPtr<CefProcessMessage> messageAbout(const CarNow& car);

} // namespace blurcef
