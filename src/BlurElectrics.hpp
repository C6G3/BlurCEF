#pragma once
// electrics.values from a C++ plugin of Blur (2010, PC). Copy this file into your own plugin; it needs nothing else.
//
// It is one table with values for the car that the player drives. Lua scripts, HTML pages, other plugins and the BlurAddOns.json of the car use the same
// one. The game's own numbers are in there (speed, revs, gear...), what the player can switch (hazard, headlights, siren...), and every value that
// somebody has made up. A name can be anything, and a value a number, a text, true or false, a list, or a table. For example:
//
//     #include "BlurElectrics.hpp"
//
//     const double speed = electrics::number("speed").value_or(0);    // metres per second
//     electrics::set("boost", 0.8);                                   // a new value: in Lua it is electrics.values.boost
//     electrics::set("mode", "track");
//     electrics::setJson("beacon", R"({"speed": 360, "on": true})");  // a table
//     electrics::set("beacon.speed", 720.0);                          // ... and one thing in it
//     electrics::set("hazard", true);                                 // the hazard lights go on
//
// The last one who writes a value is right. Only the game writes its own numbers. In another car the table begins anew. Without BlurAddOns 0.17 or newer
// there are no values. All of this works from any thread. Texts are UTF-8.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace electrics {
namespace detail {

template <class Function>
Function* functionOf(const char* name)
{
    const HMODULE plugin = GetModuleHandleW(L"BlurAddOns.asi");
    return plugin != nullptr ? reinterpret_cast<Function*>(GetProcAddress(plugin, name)) : nullptr;
}

} // namespace detail

/// A number. true is 1, and false is 0. Nothing when there is no such number.
inline std::optional<double> number(const std::string& name)
{
    const auto ask = detail::functionOf<int __cdecl(const char*, double*)>("BlurElectricsNumber");
    double value = 0;
    return ask != nullptr && ask(name.c_str(), &value) == 1 ? std::optional(value) : std::nullopt;
}

/// Whether a value is on: true, or a number that isn't 0.
inline bool isOn(const std::string& name) { return number(name).value_or(0) != 0; }

/// Any value, as JSON: 12.5, true, "track", [1,2,3] or {"speed":360}. Nothing when there is none of this name.
inline std::optional<std::string> json(const std::string& name)
{
    const auto ask = detail::functionOf<int __cdecl(const char*, char*, int)>("BlurElectricsGet");
    const int length = ask != nullptr ? ask(name.c_str(), nullptr, 0) : -1;
    if (length < 0)
        return std::nullopt;
    std::string content(static_cast<std::size_t>(length), '\0');
    if (ask(name.c_str(), content.data(), length) != length) // it has changed meanwhile
        return std::nullopt;
    return content;
}

/// Writes any value, as JSON. "null" takes it out. False when only the game writes this one, or when it is no JSON.
inline bool setJson(const std::string& name, const std::string& json)
{
    const auto tell = detail::functionOf<int __cdecl(const char*, const char*)>("BlurElectricsSet");
    return tell != nullptr && tell(name.c_str(), json.c_str()) == 1;
}

inline bool set(const std::string& name, double value)
{
    char digits[40];
    std::snprintf(digits, sizeof(digits), "%.17g", value);
    return setJson(name, digits);
}
inline bool set(const std::string& name, int value) { return set(name, static_cast<double>(value)); }
inline bool set(const std::string& name, bool value) { return setJson(name, value ? "true" : "false"); }
inline bool set(const std::string& name, std::string_view text)
{
    std::string json = "\"";
    for (const char letter : text) {
        char written[8];
        if (letter == '"' || letter == '\\')
            (json += '\\') += letter;
        else if (static_cast<unsigned char>(letter) < 0x20)
            json.append(written, static_cast<std::size_t>(std::snprintf(written, sizeof(written), "\\u%04x", static_cast<unsigned>(letter))));
        else
            json += letter;
    }
    return setJson(name, json + '"');
}
inline bool set(const std::string& name, const char* text) { return set(name, std::string_view(text)); }

/// Takes a value out.
inline bool remove(const std::string& name) { return setJson(name, "null"); }

/// Everything that has changed since the last call with the same `version`, as a JSON object; what is gone is null in there. Begin with 0: that gives all
/// values. {} when nothing has changed.
inline std::string news(unsigned& version)
{
    const auto ask = detail::functionOf<int __cdecl(unsigned*, char*, int)>("BlurElectricsSince");
    std::string content(4096, '\0');
    int length = ask != nullptr ? ask(&version, content.data(), static_cast<int>(content.size())) : 0;
    while (length > static_cast<int>(content.size())) {
        content.resize(static_cast<std::size_t>(length) + 1024);
        length = ask(&version, content.data(), static_cast<int>(content.size()));
    }
    content.resize(static_cast<std::size_t>(length > 0 ? length : 0));
    return length > 0 ? content : "{}";
}

} // namespace electrics
