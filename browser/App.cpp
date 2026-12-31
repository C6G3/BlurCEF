#include "App.hpp"

#include "Files.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace blurcef {
namespace {

/// Makes the object "BlurCef" of a page, and returns the function that the browser calls when the page shall hear something.
constexpr char kPrelude[] = R"js(((tell, isWindow) => {
    "use strict";
    const listeners = new Map(), newest = new Map(), calls = new Map();
    let count = 0;
    const call = (listener, [value, time]) => {
        try {
            listener(value, time);
        } catch (error) {
            console.error(error?.stack ?? String(error));
        }
    };
    const api = {
        // Calls listener(value, seconds) whenever there is something new under this name, and at once when there is already.
        on(name, listener) {
            if (!listeners.has(name))
                listeners.set(name, new Set());
            listeners.get(name).add(listener);
            if (newest.has(name))
                call(listener, newest.get(name));
        },
        off(name, listener) { listeners.get(name)?.delete(listener); },
        // Tells the game's scripts something. The value can be anything that JSON can hold.
        send(name, value) { tell("say", String(name), JSON.stringify(value) ?? "null"); },
        // Runs a function of the script that this page belongs to, and waits for what it returns:
        // const best = await BlurCef.call("best_lap", "LA Docks")
        call(name, ...values) {
            const { promise, resolve, reject } = Promise.withResolvers();
            calls.set(++count, { resolve, reject });
            tell("call", "", JSON.stringify([count, String(name), values.length, values]));
            return promise;
        },
    };
    if (isWindow) {
        // Takes the window away, and gives mouse and keys back to the game. The script that made it can show it again.
        api.hide = () => tell("hide", "", "");

        // While the player writes into a text field, the game doesn't hear his keys.
        const noText = new Set(["button", "checkbox", "color", "file", "hidden", "image", "radio", "range", "reset", "submit"]);
        const takesText = element => Boolean(element?.isContentEditable || !element?.readOnly && !element?.disabled
            && (element instanceof HTMLTextAreaElement || element instanceof HTMLInputElement && !noText.has(element.type)));
        let isTyping = false;
        const lookAtFocus = () => {
            let element = document.activeElement;
            while (element?.shadowRoot?.activeElement)
                element = element.shadowRoot.activeElement;
            const now = document.hasFocus() && takesText(element);
            if (now !== isTyping)
                tell("typing", "", (isTyping = now) ? "1" : "");
        };
        for (const what of ["focusin", "focusout", "focus", "blur"])
            addEventListener(what, () => setTimeout(lookAtFocus), true);
    } else {
        // Tells the browser which parts of the page glow with what (Shade.hpp), and again when that has changed.
        let told = "", isPlanned = false;
        const tellGlow = () => {
            isPlanned = false;
            const zones = [...document.querySelectorAll("[data-glow]")].map(element => {
                const box = element.getBoundingClientRect();
                return [element.dataset.glow, Math.floor(box.left), Math.floor(box.top), Math.ceil(box.right), Math.ceil(box.bottom)].join(" ");
            }).join("\n");
            if (zones !== told)
                tell("glow", "", told = zones);
        };
        addEventListener("load", tellGlow);
        new MutationObserver(() => {
            if (!isPlanned)
                setTimeout(tellGlow, 500);
            isPlanned = true;
        }).observe(document, { subtree: true, childList: true, attributes: true, attributeFilter: ["data-glow"] });
    }
    Object.defineProperty(window, "BlurCef", { value: Object.freeze(api) });

    // electrics.values: one table with the values of the car that the player drives, for pages, scripts, plugins and .ini files. What is written in here
    // counts at once in this page, and a moment later everywhere.
    const values = {}, hearers = new Map(), views = new WeakMap();
    const isNothing = value => value === undefined || value === null;
    const share = name => tell("electrics", "", JSON.stringify({ [name]: values[name] ?? null }));
    const announce = name => hearers.get(name)?.forEach(hearer => call(hearer, [seen(name, values[name])]));
    const change = (name, value) => {
        const before = JSON.stringify(values[name]);
        if (isNothing(value))
            delete values[name];
        else
            values[name] = value;
        return JSON.stringify(values[name]) !== before;
    };
    // A list or a table in there: whoever writes something into it writes the whole value anew.
    const seen = (name, value) => {
        if (typeof value !== "object" || value === null)
            return value;
        if (!views.has(value))
            views.set(value, new Proxy(value, {
                get: (inside, key) => seen(name, Reflect.get(inside, key)),
                set(inside, key, to) {
                    inside[key] = to;
                    share(name);
                    return true;
                },
                deleteProperty(inside, key) {
                    delete inside[key];
                    share(name);
                    return true;
                },
            }));
        return views.get(value);
    };
    const written = value => value === undefined ? null : JSON.parse(JSON.stringify(value) ?? "null");
    const electrics = {
        values: new Proxy(values, {
            get: (_, name) => typeof name === "string" && Object.hasOwn(values, name) ? seen(name, values[name]) : undefined,
            set(_, name, value) {
                const isNew = change(name, written(value));
                share(name);
                if (isNew)
                    announce(name);
                return true;
            },
            deleteProperty(_, name) {
                if (change(name, null)) {
                    share(name);
                    announce(name);
                }
                return true;
            },
        }),
        // Calls listener(value) whenever the value is another one, and at once when there is one already.
        on(name, listener) {
            if (!hearers.has(name))
                hearers.set(name, new Set());
            hearers.get(name).add(listener);
            if (!isNothing(values[name]))
                call(listener, [seen(name, values[name])]);
        },
        off(name, listener) { hearers.get(name)?.delete(listener); },
        // Makes a value true when it is false, 0 or nothing, and the other way round.
        toggle(name) { return electrics.values[name] = !values[name]; },
    };
    Object.defineProperty(window, "electrics", { value: Object.freeze(electrics) });
    tell("electrics", "", "null"); // from now on the plugin says what is in there
    return (name, value, time, isJson) => {
        const news = [isJson ? JSON.parse(value) : value, time];
        if (name === " answer") {
            const [number, isGood, result] = news[0], call = calls.get(number);
            calls.delete(number);
            isGood ? call?.resolve(result) : call?.reject(new Error(result));
            return;
        }
        if (name === " electrics") {
            for (const [one, value] of Object.entries(news[0]))
                if (change(one, value))
                    announce(one);
            return;
        }
        newest.set(name, news);
        listeners.get(name)?.forEach(listener => call(listener, news));
    };
}))js";

class Say : public CefV8Handler {
public:
    explicit Say(CefRefPtr<CefFrame> frame) : m_frame(std::move(frame)) {}

    bool Execute(const CefString&, CefRefPtr<CefV8Value>, const CefV8ValueList& words, CefRefPtr<CefV8Value>&, CefString&) override
    {
        if (words.size() != 3 || !std::ranges::all_of(words, [](const CefRefPtr<CefV8Value>& word) { return word->IsString(); }))
            return false;
        CefRefPtr<CefProcessMessage> message = CefProcessMessage::Create(kSayMessage);
        for (size_t i = 0; i < words.size(); ++i) // what it is, a name, and JSON
            message->GetArgumentList()->SetString(i, words[i]->GetStringValue());
        m_frame->SendProcessMessage(PID_BROWSER, message);
        return true;
    }

private:
    CefRefPtr<CefFrame> m_frame;
    IMPLEMENT_REFCOUNTING(Say);
};

/// The names of the numbers in a page, in the order in which messageAbout() writes them down.
constexpr std::array kNumbers{"speed", "revs", "revLimit", "gear", "throttle", "brake", "steering"};
constexpr std::array kSwitches{"engine", "lights", "highBeam", "handbrake", "onGround"};
constexpr int kFirstOfG = 9, kFirstSwitch = 12, kFirstOfPlace = 17, kHeading = 20;

} // namespace

void App::OnBeforeCommandLineProcessing(const CefString& process, CefRefPtr<CefCommandLine> line)
{
    if (!process.empty())
        return;
    // The pages belong to a car and need nothing else. So the browser finds no other computer, whatever a page tries.
    line->AppendSwitchWithValue("host-resolver-rules", "MAP * ~NOTFOUND");
    line->AppendSwitchWithValue("force-webrtc-ip-handling-policy", "disable_non_proxied_udp");
    for (const char* name : {"no-proxy-server", "disable-background-networking", "disable-component-update", "disable-domain-reliability", "disable-sync", "disable-extensions",
                             "disable-default-apps", "disable-spell-checking", "no-first-run", "no-pings", "mute-audio"})
        line->AppendSwitch(name);
    // The picture has to come back into ordinary memory. Drawing it there from the start is quicker than fetching it, and leaves
    // the graphics card to the game.
    if (!m_mayUseGraphicsCard)
        for (const char* name : {"disable-gpu", "disable-gpu-compositing", "disable-software-rasterizer"})
            line->AppendSwitch(name);
}

void App::OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar)
{
    registrar->AddCustomScheme(kScheme, CEF_SCHEME_OPTION_STANDARD | CEF_SCHEME_OPTION_SECURE | CEF_SCHEME_OPTION_CORS_ENABLED | CEF_SCHEME_OPTION_FETCH_ENABLED);
}

void App::OnBrowserCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDictionaryValue> extra)
{
    if (extra && extra->GetBool(kIsWindow))
        m_windows.insert(browser->GetIdentifier());
}

void App::OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefV8Context> context)
{
    if (!frame->IsMain())
        return;
    CefRefPtr<CefV8Value> prelude;
    CefRefPtr<CefV8Exception> mistake;
    if (!context->Eval(kPrelude, "BlurCef", 1, prelude, mistake) || !prelude->IsFunction())
        return;
    CefRefPtr<CefV8Value> isWindow = CefV8Value::CreateBool(m_windows.contains(browser->GetIdentifier()));
    CefRefPtr<CefV8Value> hear = prelude->ExecuteFunction(nullptr, {CefV8Value::CreateFunction("tell", new Say(frame)), isWindow});
    if (hear && hear->IsFunction())
        m_pages[browser->GetIdentifier()] = {context, hear};
}

void App::OnContextReleased(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, CefRefPtr<CefV8Context> context)
{
    const auto page = m_pages.find(browser->GetIdentifier());
    if (page != m_pages.end() && page->second.context->IsSame(context))
        m_pages.erase(page);
}

bool App::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, CefProcessId, CefRefPtr<CefProcessMessage> message)
{
    const auto page = m_pages.find(browser->GetIdentifier());
    if (page == m_pages.end())
        return false;
    CefRefPtr<CefV8Context> context = page->second.context;
    CefRefPtr<CefV8Value> hear = page->second.hear;
    CefRefPtr<CefListValue> list = message->GetArgumentList();
    if (!context->Enter())
        return false;
    if (message->GetName() == kCarMessage) {
        CefRefPtr<CefV8Value> car = CefV8Value::CreateObject(nullptr, nullptr);
        int place = 1;
        car->SetValue("car", CefV8Value::CreateDouble(list->GetDouble(static_cast<size_t>(place++))), V8_PROPERTY_ATTRIBUTE_NONE);
        for (const char* name : kNumbers)
            car->SetValue(name, CefV8Value::CreateDouble(list->GetDouble(static_cast<size_t>(place++))), V8_PROPERTY_ATTRIBUTE_NONE);
        const auto three = [&](const char* name, int from) {
            CefRefPtr<CefV8Value> values = CefV8Value::CreateArray(3);
            for (int i = 0; i < 3; ++i)
                values->SetValue(i, CefV8Value::CreateDouble(list->GetDouble(static_cast<size_t>(from + i))));
            car->SetValue(name, values, V8_PROPERTY_ATTRIBUTE_NONE);
        };
        three("g", kFirstOfG);
        three("place", kFirstOfPlace);
        car->SetValue("heading", CefV8Value::CreateDouble(list->GetDouble(kHeading)), V8_PROPERTY_ATTRIBUTE_NONE);
        place = kFirstSwitch;
        for (const char* name : kSwitches)
            car->SetValue(name, CefV8Value::CreateBool(list->GetDouble(static_cast<size_t>(place++)) != 0), V8_PROPERTY_ATTRIBUTE_NONE);
        hear->ExecuteFunction(nullptr, {CefV8Value::CreateString("car"), car, CefV8Value::CreateDouble(list->GetDouble(0)), CefV8Value::CreateBool(false)});
    } else if (message->GetName() == kTellMessage) {
        hear->ExecuteFunction(nullptr, {CefV8Value::CreateString(list->GetString(0)), CefV8Value::CreateString(list->GetString(1)), CefV8Value::CreateDouble(list->GetDouble(2)),
                                        CefV8Value::CreateBool(true)});
    }
    context->Exit();
    return true;
}

CefRefPtr<CefProcessMessage> messageAbout(const CarNow& car)
{
    CefRefPtr<CefProcessMessage> message = CefProcessMessage::Create(kCarMessage);
    CefRefPtr<CefListValue> list = message->GetArgumentList();
    size_t place = 0;
    for (const double value : {car.time, double{static_cast<double>(car.car)}, double{car.speed}, double{car.revs}, double{car.revLimit}, static_cast<double>(car.gear), double{car.throttle},
                               double{car.brake}, double{car.steering}, double{car.right}, double{car.up}, double{car.ahead}, static_cast<double>(car.engine),
                               static_cast<double>(car.lights), static_cast<double>(car.highBeam), static_cast<double>(car.handbrake), static_cast<double>(car.onGround), double{car.x},
                               double{car.y}, double{car.z}, double{car.heading}})
        list->SetDouble(place++, value);
    return message;
}

} // namespace blurcef
