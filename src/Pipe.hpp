#pragma once
// One end of the pipe between the game and the browser. Both programs are built with this file.

#include "Protocol.hpp"

#include <windows.h>

#include <mutex>
#include <string>
#include <string_view>

namespace blurcef {

/// One thread may read while others write. When the other side is gone, or after stop(), everything returns false.
class Pipe {
public:
    Pipe();
    ~Pipe();
    Pipe(const Pipe&) = delete;
    Pipe& operator=(const Pipe&) = delete;

    /// The game makes it, and waits for the browser.
    bool create(const std::wstring& name);
    bool waitForOther(DWORD milliseconds);
    /// The browser finds it.
    bool connect(const std::wstring& name);

    bool read(Head& head, std::string& content);
    bool write(Message what, std::uint32_t about, std::string_view content);

    /// Whoever waits in one of the functions above comes back.
    void stop() { SetEvent(m_stop); }

private:
    bool move(void* bytes, std::size_t count, bool isReading);
    /// Waits until something that has begun is over.
    bool finish(OVERLAPPED& work, DWORD& moved, DWORD milliseconds);

    HANDLE m_pipe = INVALID_HANDLE_VALUE;
    HANDLE m_stop, m_read, m_written;
    std::mutex m_writing;
};

} // namespace blurcef
