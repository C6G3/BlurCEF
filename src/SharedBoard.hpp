#pragma once
// The picture of a screen, in memory that the game and the browser share. Both programs are built with this file.

#include "Protocol.hpp"

#include <windows.h>

#include <string>

namespace blurcef {

class SharedBoard {
public:
    SharedBoard() = default;
    ~SharedBoard();
    SharedBoard(const SharedBoard&) = delete;
    SharedBoard& operator=(const SharedBoard&) = delete;

    /// The game makes it, the browser finds it.
    bool create(const std::wstring& name, std::uint32_t width, std::uint32_t height);
    bool open(const std::wstring& name, std::uint32_t width, std::uint32_t height);

    /// Nobody else touches the picture until unlock(). False when the other side needs it for longer than that.
    bool lock(DWORD milliseconds);
    void unlock() { ReleaseMutex(m_mutex); }

    Board& board() { return *m_board; }
    std::uint32_t* pixels() { return reinterpret_cast<std::uint32_t*>(m_board + 1); }

private:
    bool map(std::uint32_t width, std::uint32_t height);

    HANDLE m_memory = nullptr;
    HANDLE m_mutex = nullptr;
    Board* m_board = nullptr;
};

} // namespace blurcef
