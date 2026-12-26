#pragma once
// The connection with the plugin in the game.

#include "Pipe.hpp"

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace blurcef {

class Link {
public:
    using Listener = std::function<void(const Head&, std::string content)>;
    using Answer = std::function<void(std::optional<std::string>)>;

    /// Nothing else can be used before this has worked.
    bool connect(const std::wstring& pipe) { return m_pipe.connect(pipe); }

    /// From now on `listener` gets what the game says, on a thread of its own; `lost` is called when the game is gone.
    void listen(Listener listener, std::function<void()> lost);
    void stop();

    // From any thread:
    void send(Message what, std::uint32_t about, std::string_view content) { m_pipe.write(what, about, content); }
    void log(std::uint32_t level, std::string_view text);
    /// Asks for a file that a car brings along. The answer, nothing when there is no such file, comes on another thread.
    void ask(std::uint32_t car, std::string_view file, Answer answer);

private:
    void answer(const Head& head, std::string& content);

    Pipe m_pipe;
    std::thread m_thread;
    std::mutex m_mutex;
    std::uint32_t m_questions = 0;
    std::map<std::uint32_t, Answer> m_waiting;
};

} // namespace blurcef
