#pragma once
// Tells another plugin, BlurScriptHook, what the pages say. It makes Lua functions of it.

#include <atomic>
#include <cstdint>
#include <string>

namespace blurcef {

/// `page` is the number of a window, or of a screen in a car. For a screen, `car` says which car that is, `screen` what the screen is
/// called in the car's BlurCef.json, and `script` which file of the add-on goes with it. `value` is JSON. It is called on
/// many a thread: whoever listens writes it down and goes on. A page can't say these names, they are the plugin's own:
///
///   ""        a screen has just come to life
///   " shown"  whether a window can be seen from now on
///   " call"   the page wants a function to run: [number of the call, "function", how many values, [values]]. The answer is told to
///             the page under the name " answer": [number of the call, whether it went well, what it returns or what is wrong]
using PageListener = void(__cdecl*)(int page, int car, const char* screen, const char* script, const char* name, const char* value);

/// A screen of a car, as the scripts know it.
struct ScreenOfCar {
    std::uint32_t page = 0, car = 0;
    std::string name, script;
};

class Scripts {
public:
    void setListener(PageListener listener) { m_listener = listener; }

    void tell(const ScreenOfCar& from, const std::string& name, const std::string& value) const
    {
        if (const PageListener listener = m_listener)
            listener(static_cast<int>(from.page), static_cast<int>(from.car), from.name.c_str(), from.script.c_str(), name.c_str(), value.c_str());
    }

private:
    std::atomic<PageListener> m_listener = nullptr;
};

} // namespace blurcef
