#pragma once
// What the test programs have in common: they play the game's part, and write down what the pages say.

#include "Browser.hpp"
#include "Log.hpp"

#include <windows.h>

#include <timeapi.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

inline int g_failed = 0;

inline void check(bool isGood, const std::string& what)
{
    std::printf("%s  %s\n", isGood ? "ok   " : "WRONG", what.c_str());
    std::fflush(stdout);
    g_failed += !isGood;
}

[[noreturn]] inline void finish()
{
    std::printf(g_failed == 0 ? "\nEverything works.\n" : "\n%d things are wrong.\n", g_failed);
    std::fflush(stdout);
    ExitProcess(static_cast<UINT>(g_failed)); // as the game ends: without a word to anybody
}

inline std::optional<std::string> contentOf(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    return stream ? std::optional(std::string(std::istreambuf_iterator<char>(stream), {})) : std::nullopt;
}

/// A car with the number 1, and the player's scripts: their files are in some folders.
class Listener : public blurcef::BrowserListener {
public:
    struct Said {
        std::uint32_t page;
        std::string name, value;
    };

    explicit Listener(std::vector<std::filesystem::path> folders) : m_folders(std::move(folders)) {}

    std::optional<std::string> onFile(std::uint32_t owner, const std::string& file) override
    {
        const std::lock_guard lock(m_mutex);
        m_asked.insert(std::to_string(owner) + " " + file);
        if (owner > 1 || file.find("..") != std::string::npos)
            return std::nullopt;
        for (const std::filesystem::path& folder : m_folders)
            if (std::optional<std::string> content = contentOf(folder / file))
                return content;
        return std::nullopt;
    }
    void onSay(std::uint32_t page, const std::string& name, const std::string& value) override
    {
        const std::lock_guard lock(m_mutex);
        m_said.push_back({page, name, value});
    }
    void onPointer(std::uint32_t, blurcef::PointerShape) override {}
    void onTyping(std::uint32_t, bool) override {}
    void onLeave(std::uint32_t, bool) override {}

    std::vector<Said> said() const
    {
        const std::lock_guard lock(m_mutex);
        return m_said;
    }
    /// What a page has said last under this name.
    std::string last(const std::string& name) const
    {
        std::string value = "(nothing)";
        for (const Said& one : said())
            if (one.name == name)
                value = one.value;
        return value;
    }
    void forget()
    {
        const std::lock_guard lock(m_mutex);
        m_said.clear();
    }
    std::set<std::string> asked() const
    {
        const std::lock_guard lock(m_mutex);
        return m_asked;
    }

private:
    std::vector<std::filesystem::path> m_folders;
    mutable std::mutex m_mutex;
    std::vector<Said> m_said;
    std::set<std::string> m_asked;
};
