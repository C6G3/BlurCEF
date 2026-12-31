#include "Page.hpp"

#include "App.hpp"
#include "Files.hpp"

#include "include/base/cef_callback.h"
#include "include/cef_unresponsive_process_callback.h"
#include "include/wrapper/cef_closure_task.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace blurcef {
namespace {

/// The game writes down what is held in the bits of the browser.
constexpr bool isSame(std::uint32_t ours, std::uint32_t theirs) { return ours == theirs; }
static_assert(isSame(kCapsLock, EVENTFLAG_CAPS_LOCK_ON) && isSame(kShift, EVENTFLAG_SHIFT_DOWN) && isSame(kControl, EVENTFLAG_CONTROL_DOWN) && isSame(kAlt, EVENTFLAG_ALT_DOWN));
static_assert(isSame(kLeftButton, EVENTFLAG_LEFT_MOUSE_BUTTON) && isSame(kMiddleButton, EVENTFLAG_MIDDLE_MOUSE_BUTTON) && isSame(kRightButton, EVENTFLAG_RIGHT_MOUSE_BUTTON));
static_assert(isSame(kNumLock, EVENTFLAG_NUM_LOCK_ON) && isSame(kKeyPad, EVENTFLAG_IS_KEY_PAD) && isSame(kLeftKey, EVENTFLAG_IS_LEFT) && isSame(kRightKey, EVENTFLAG_IS_RIGHT));
static_assert(isSame(kAltGr, EVENTFLAG_ALTGR_DOWN) && isSame(kRepeat, EVENTFLAG_IS_REPEAT));

/// The smallest one that has both in it. An empty one doesn't count.
CefRect both(const CefRect& a, const CefRect& b)
{
    if (a.IsEmpty() || b.IsEmpty())
        return a.IsEmpty() ? b : a;
    const int left = std::min(a.x, b.x), top = std::min(a.y, b.y);
    return {left, top, std::max(a.x + a.width, b.x + b.width) - left, std::max(a.y + a.height, b.y + b.height) - top};
}

/// What two have in common.
CefRect shared(const CefRect& a, const CefRect& b)
{
    const int left = std::max(a.x, b.x), top = std::max(a.y, b.y);
    return {left, top, std::max(0, std::min(a.x + a.width, b.x + b.width) - left), std::max(0, std::min(a.y + a.height, b.y + b.height) - top)};
}

CefRect allOf(const CefRenderHandler::RectList& rects)
{
    CefRect result;
    for (const CefRect& rect : rects)
        result = both(result, rect);
    return result;
}

PointerShape shapeOf(cef_cursor_type_t type)
{
    switch (type) {
    case CT_HAND: return PointerShape::Hand;
    case CT_IBEAM:
    case CT_VERTICALTEXT: return PointerShape::Text;
    case CT_CROSS:
    case CT_CELL: return PointerShape::Cross;
    case CT_WAIT: return PointerShape::Wait;
    case CT_PROGRESS: return PointerShape::Busy;
    case CT_HELP: return PointerShape::Help;
    case CT_NODROP:
    case CT_NOTALLOWED:
    case CT_DND_NONE: return PointerShape::No;
    case CT_MOVE:
    case CT_GRAB:
    case CT_GRABBING:
    case CT_MIDDLEPANNING: return PointerShape::Move;
    case CT_EASTRESIZE:
    case CT_WESTRESIZE:
    case CT_EASTWESTRESIZE:
    case CT_COLUMNRESIZE: return PointerShape::LeftRight;
    case CT_NORTHRESIZE:
    case CT_SOUTHRESIZE:
    case CT_NORTHSOUTHRESIZE:
    case CT_ROWRESIZE: return PointerShape::UpDown;
    case CT_NORTHWESTRESIZE:
    case CT_SOUTHEASTRESIZE:
    case CT_NORTHWESTSOUTHEASTRESIZE: return PointerShape::Diagonal;
    case CT_NORTHEASTRESIZE:
    case CT_SOUTHWESTRESIZE:
    case CT_NORTHEASTSOUTHWESTRESIZE: return PointerShape::OtherDiagonal;
    case CT_NONE: return PointerShape::None;
    default: return PointerShape::Arrow;
    }
}

} // namespace

Page::Page(Link& link, std::uint32_t number, const OpenPage& about, std::string address) : m_link(link), m_number(number), m_about(about), m_address(std::move(address)) { forgetPicture(); }

void Page::forgetPicture()
{
    m_picture.assign(std::size_t{m_about.width} * m_about.height, 0);
    if (m_about.isWindow == 0)
        m_shade.emplace(static_cast<int>(m_about.width), static_cast<int>(m_about.height), m_about.glow);
    m_missed = {};
}

bool Page::open(const std::wstring& memory)
{
    m_memory = std::make_unique<SharedBoard>();
    if (!m_memory->open(memory, m_about.width, m_about.height)) {
        log(2, "the memory for its pictures can't be opened");
        return false;
    }
    CefWindowInfo window;
    window.SetAsWindowless(nullptr);
    CefBrowserSettings settings;
    settings.windowless_frame_rate = static_cast<int>(std::clamp<std::uint32_t>(m_about.perSecond, 1, 60));
    settings.background_color = 0; // clear where the page draws nothing
    CefRefPtr<CefDictionaryValue> extra = CefDictionaryValue::Create();
    extra->SetBool(kIsWindow, m_about.isWindow != 0);
    return CefBrowserHost::CreateBrowser(window, this, m_address, settings, extra, nullptr);
}

void Page::resize(const OpenPage& about, const std::wstring& memory)
{
    auto next = std::make_unique<SharedBoard>();
    if (!next->open(memory, about.width, about.height)) {
        log(2, "the memory for its pictures can't be opened");
        return;
    }
    const std::uint32_t perSecond = m_about.perSecond;
    m_memory = std::move(next);
    m_about = about;
    m_about.perSecond = perSecond;
    forgetPicture();
    if (m_browser) {
        m_browser->GetHost()->NotifyScreenInfoChanged();
        m_browser->GetHost()->WasResized();
        m_browser->GetHost()->Invalidate(PET_VIEW);
    }
}

void Page::close()
{
    if (m_browser)
        m_browser->GetHost()->CloseBrowser(true);
    else
        m_isClosed = true;
}

void Page::setRate(std::uint32_t perSecond)
{
    const bool wasHidden = m_about.perSecond == 0;
    m_about.perSecond = perSecond;
    if (!m_browser)
        return;
    CefRefPtr<CefBrowserHost> host = m_browser->GetHost();
    if (perSecond > 0)
        host->SetWindowlessFrameRate(static_cast<int>(std::min<std::uint32_t>(perSecond, 60)));
    host->WasHidden(perSecond == 0);
    if (wasHidden && perSecond > 0)
        host->Invalidate(PET_VIEW); // the game waits for a new picture: the old one is from long ago
}

void Page::send(CefRefPtr<CefProcessMessage> message)
{
    if (m_browser)
        m_browser->GetMainFrame()->SendProcessMessage(PID_RENDERER, message);
}

void Page::sendTold(const std::string& name, const std::string& value)
{
    CefRefPtr<CefProcessMessage> message = CefProcessMessage::Create(kTellMessage);
    message->GetArgumentList()->SetString(0, name);
    message->GetArgumentList()->SetString(1, value);
    message->GetArgumentList()->SetDouble(2, m_time);
    send(message);
}

void Page::tell(const std::string& name, const std::string& value)
{
    constexpr std::size_t kMost = 1000;
    if (!name.starts_with(' ')) // an answer is only for the one who has asked
        m_told.insert_or_assign(name, value);
    if (m_isGood)
        sendTold(name, value);
    else if (m_waiting.size() < kMost)
        m_waiting.emplace_back(name, value);
}

void Page::use(const MouseNow& mouse)
{
    if (!m_browser)
        return;
    CefRefPtr<CefBrowserHost> host = m_browser->GetHost();
    CefMouseEvent event;
    event.x = static_cast<int>(std::floor(mouse.x));
    event.y = static_cast<int>(std::floor(mouse.y));
    event.modifiers = mouse.held;
    constexpr float kNotch = 120;
    switch (mouse.what) {
    case MouseNow::What::Move:
    case MouseNow::What::Leave:
        host->SendMouseMoveEvent(event, mouse.what == MouseNow::What::Leave);
        break;
    case MouseNow::What::Down:
    case MouseNow::What::Up:
        host->SendMouseClickEvent(event, mouse.button == 0 ? MBT_LEFT : mouse.button == 1 ? MBT_MIDDLE : MBT_RIGHT, mouse.what == MouseNow::What::Up, static_cast<int>(mouse.clicks));
        break;
    case MouseNow::What::Wheel:
        host->SendMouseWheelEvent(event, 0, static_cast<int>(std::lround(mouse.wheel * kNotch)));
        break;
    }
}

void Page::use(const KeyNow& key)
{
    if (!m_browser)
        return;
    CefKeyEvent event;
    event.type = key.what == KeyNow::What::Down ? KEYEVENT_RAWKEYDOWN : key.what == KeyNow::What::Up ? KEYEVENT_KEYUP : KEYEVENT_CHAR;
    event.windows_key_code = static_cast<int>(key.code);
    event.native_key_code = static_cast<int>(key.place);
    event.is_system_key = key.isSystem != 0;
    event.modifiers = key.held;
    if (key.what == KeyNow::What::Letter)
        event.character = event.unmodified_character = static_cast<char16_t>(key.code);
    m_browser->GetHost()->SendKeyEvent(event);
}

void Page::setFocus(bool hasFocus)
{
    m_hasFocus = hasFocus;
    if (!m_browser)
        return;
    if (!hasFocus)
        m_browser->GetHost()->SendCaptureLostEvent(); // whatever was being dragged is let go
    m_browser->GetHost()->SetFocus(hasFocus);
}

void Page::reload()
{
    m_said = 0;
    if (m_browser)
        m_browser->ReloadIgnoreCache();
}

CefSize Page::size() const
{
    // Rather a pixel too much than one too few: at the edge of the picture one would see the game through the gap.
    const auto across = [&](std::uint32_t pixels) {
        const int length = std::max(1, static_cast<int>(static_cast<float>(pixels) / m_about.scale + 0.001f));
        const bool isEnough = std::ceil(static_cast<float>(length) * m_about.scale - 0.001f) >= static_cast<float>(pixels);
        return isEnough ? length : length + 1;
    };
    return {across(m_about.width), across(m_about.height)};
}

void Page::GetViewRect(CefRefPtr<CefBrowser>, CefRect& rect) { rect = {0, 0, size().width, size().height}; }

bool Page::GetScreenInfo(CefRefPtr<CefBrowser>, CefScreenInfo& info)
{
    const CefRect all(0, 0, size().width, size().height);
    info.Set(m_about.scale, 32, 8, false, all, all);
    return true;
}

bool Page::GetScreenPoint(CefRefPtr<CefBrowser>, int x, int y, int& screenX, int& screenY)
{
    screenX = static_cast<int>(std::lround(static_cast<float>(x) * m_about.scale));
    screenY = static_cast<int>(std::lround(static_cast<float>(y) * m_about.scale));
    return true;
}

void Page::OnPopupShow(CefRefPtr<CefBrowser>, bool isShown)
{
    m_hasList = isShown;
    if (!isShown) {
        const CefRect before = m_list.place;
        m_list = {};
        deliver(shared(before, whole()));
    }
}

void Page::OnPopupSize(CefRefPtr<CefBrowser>, const CefRect& rect)
{
    const auto pixels = [&](int length) { return static_cast<int>(std::lround(static_cast<float>(length) * m_about.scale)); };
    const CefRect before = m_list.place;
    m_list.place = {pixels(rect.x), pixels(rect.y), pixels(rect.width), pixels(rect.height)};
    m_list.pixels.clear();
    deliver(shared(before, whole()));
}

void Page::OnPaint(CefRefPtr<CefBrowser>, PaintElementType type, const RectList& changed, const void* pixels, int width, int height)
{
    const auto* from = static_cast<const std::uint32_t*>(pixels);
    if (type == PET_POPUP) {
        m_list.place.width = width;
        m_list.place.height = height;
        m_list.pixels.assign(from, from + static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
        deliver(shared(m_list.place, whole()));
        return;
    }
    // After a change of size, pictures of the old one may still come.
    constexpr int kSpare = 3;
    const int spareRight = width - static_cast<int>(m_about.width), spareBelow = height - static_cast<int>(m_about.height);
    if (!m_isGood || spareRight < 0 || spareBelow < 0 || spareRight > kSpare || spareBelow > kSpare)
        return;
    const CefRect part = shared(allOf(changed), whole());
    if (part.IsEmpty())
        return;
    for (int y = part.y; y < part.y + part.height; ++y)
        std::memcpy(m_picture.data() + static_cast<std::size_t>(y) * m_about.width + part.x, from + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + part.x,
                    static_cast<std::size_t>(part.width) * 4);
    deliver(part);
}

void Page::deliver(CefRect part)
{
    part = both(part, m_missed);
    if (!m_isGood || part.IsEmpty())
        return;
    if (!m_memory->lock(10)) {
        m_missed = part;
        if (!std::exchange(m_willRetry, true))
            CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<Page> page) {
                page->m_willRetry = false;
                page->deliver({});
            }, CefRefPtr<Page>(this)), 10);
        return;
    }
    m_missed = {};
    std::uint32_t* const to = m_memory->pixels();
    if (m_shade)
        m_shade->apply(m_picture.data(), to, part);
    else
        for (int y = part.y; y < part.y + part.height; ++y) {
            const std::size_t place = static_cast<std::size_t>(y) * m_about.width + static_cast<std::size_t>(part.x);
            std::memcpy(to + place, m_picture.data() + place, static_cast<std::size_t>(part.width) * 4);
        }
    if (const CefRect over = shared(m_list.place, part); m_hasList && !m_list.pixels.empty() && !over.IsEmpty())
        for (int y = over.y; y < over.y + over.height; ++y)
            std::memcpy(to + static_cast<std::size_t>(y) * m_about.width + static_cast<std::size_t>(over.x),
                        m_list.pixels.data() + static_cast<std::size_t>(y - m_list.place.y) * static_cast<std::size_t>(m_list.place.width) + static_cast<std::size_t>(over.x - m_list.place.x),
                        static_cast<std::size_t>(over.width) * 4);
    Board& board = m_memory->board();
    part = both(part, {board.left, board.top, board.right - board.left, board.bottom - board.top});
    board.left = part.x;
    board.top = part.y;
    board.right = part.x + part.width;
    board.bottom = part.y + part.height;
    ++board.pictures;
    m_memory->unlock();
}

void Page::hear(const CarNow& car)
{
    constexpr float kFades = 0.35f; // seconds: neither lamps nor screens come on at once
    const float step = std::clamp(static_cast<float>(car.time - m_time) / kFades, 0.0f, 1.0f);
    m_time = car.time;
    const auto towards = [&](float now, std::uint32_t isOn) { return std::clamp(now + (isOn != 0 ? step : -step), 0.0f, 1.0f); };
    m_engine = towards(m_engine, car.engine);
    m_lights = towards(m_lights, car.lights);
    if (m_shade && m_shade->setPower(m_engine, m_lights))
        deliver(whole());
    if (m_isGood)
        send(messageAbout(car));
}

void Page::say(Message what, std::uint32_t value) { m_link.send(what, m_number, {reinterpret_cast<const char*>(&value), sizeof(value)}); }

void Page::OnAfterCreated(CefRefPtr<CefBrowser> browser)
{
    m_browser = browser;
    setRate(m_about.perSecond);
}

void Page::OnBeforeClose(CefRefPtr<CefBrowser>)
{
    m_browser = nullptr;
    m_isClosed = true;
}

bool Page::OnProcessMessageReceived(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame, CefProcessId, CefRefPtr<CefProcessMessage> message)
{
    if (message->GetName() != kSayMessage || !frame->IsMain())
        return false;
    CefRefPtr<CefListValue> words = message->GetArgumentList();
    const std::string kind = words->GetString(0), name = words->GetString(1), value = words->GetString(2);
    if (kind == "say") {
        if (!name.starts_with(' ')) // such names are the plugin's own (Scripts.hpp)
            m_link.send(Message::Say, m_number, name + '\0' + value);
    } else if (kind == "call") {
        m_link.send(Message::Say, m_number, std::string(" call") + '\0' + value);
    } else if (kind == "electrics") {
        m_link.send(Message::Say, m_number, std::string(" electrics") + '\0' + value);
    } else if (kind == "glow") {
        if (m_shade && m_shade->setZones(zonesFrom(value)))
            deliver(whole());
    } else if (kind == "typing") {
        say(Message::Typing, value.empty() ? 0 : 1);
    } else if (kind == "hide") {
        say(Message::Leave, 1);
    }
    return true;
}

bool Page::OnCursorChange(CefRefPtr<CefBrowser>, CefCursorHandle, cef_cursor_type_t type, const CefCursorInfo&)
{
    if (const PointerShape shape = shapeOf(type); shape != m_pointer) {
        m_pointer = shape;
        say(Message::Pointer, static_cast<std::uint32_t>(shape));
    }
    return true;
}

/// A key that the page didn't care about.
bool Page::OnKeyEvent(CefRefPtr<CefBrowser>, const CefKeyEvent& event, CefEventHandle)
{
    if (event.type == KEYEVENT_RAWKEYDOWN && event.windows_key_code == VK_ESCAPE)
        say(Message::Leave, 0);
    return false;
}

void Page::log(std::uint32_t level, const std::string& text)
{
    constexpr int kMost = 200; // a page that complains sixty times a second would fill the disk
    if (++m_said < kMost)
        m_link.log(level, m_address + ": " + text);
    else if (m_said == kMost)
        m_link.log(1, m_address + ": and so on; the rest is left out");
}

bool Page::OnConsoleMessage(CefRefPtr<CefBrowser>, cef_log_severity_t level, const CefString& text, const CefString& file, int line)
{
    const std::string from = file.ToString();
    log(level >= LOGSEVERITY_ERROR ? 2 : level == LOGSEVERITY_WARNING ? 1 : 0, text.ToString() + " (" + from.substr(from.find_last_of('/') + 1) + ", line " + std::to_string(line) + ")");
    return true;
}

void Page::OnLoadStart(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame, TransitionType)
{
    if (!frame->IsMain())
        return;
    m_isGood = false;
    if (m_hasLoaded) // once more, so it has forgotten everything: it gets the newest under each name
        m_waiting.assign(m_told.begin(), m_told.end());
    say(Message::Typing, 0);
}

void Page::OnLoadError(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, ErrorCode code, const CefString& text, const CefString& address)
{
    if (code != ERR_ABORTED)
        log(2, "can't be loaded: " + address.ToString() + " " + text.ToString());
}

void Page::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int status)
{
    if (!frame->IsMain())
        return;
    m_isGood = status == 200;
    log(m_isGood ? 0 : 2, m_isGood ? "is there" : "there is no such file");
    if (!m_isGood)
        return;
    m_hasLoaded = true;
    for (const auto& [name, value] : std::exchange(m_waiting, {}))
        sendTold(name, value);
    browser->GetHost()->SetFocus(m_hasFocus);
    browser->GetHost()->Invalidate(PET_VIEW); // all of it, not only what changes next
}

void Page::OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus, int code, const CefString&)
{
    constexpr int kTries = 3;
    log(2, "has crashed (" + std::to_string(code) + ")");
    m_isGood = false;
    say(Message::Typing, 0);
    if (++m_crashes <= kTries)
        browser->Reload();
    else
        say(Message::Leave, 1);
}

/// It hasn't answered to mouse or keys for 15 seconds: something in there never ends.
bool Page::OnRenderProcessUnresponsive(CefRefPtr<CefBrowser>, CefRefPtr<CefUnresponsiveProcessCallback> callback)
{
    log(2, "doesn't answer any more; it is ended");
    callback->Terminate();
    return true;
}

bool Page::OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> request, bool, bool) { return !isAllowed(request->GetURL(), m_address); }

CefRefPtr<CefResourceRequestHandler> Page::GetResourceRequestHandler(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>, bool, bool, const CefString&, bool&)
{
    return guard(m_address);
}

bool Page::OnRequestMediaAccessPermission(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, const CefString&, uint32_t, CefRefPtr<CefMediaAccessCallback> callback)
{
    callback->Cancel();
    return true;
}

bool Page::OnShowPermissionPrompt(CefRefPtr<CefBrowser>, uint64_t, const CefString&, uint32_t, CefRefPtr<CefPermissionPromptCallback> callback)
{
    callback->Continue(CEF_PERMISSION_RESULT_DENY);
    return true;
}

bool Page::OnJSDialog(CefRefPtr<CefBrowser>, const CefString&, JSDialogType, const CefString&, const CefString&, CefRefPtr<CefJSDialogCallback>, bool& isSuppressed)
{
    isSuppressed = true;
    return false;
}

} // namespace blurcef
