#include "Pipe.hpp"

#include <algorithm>
#include <cstring>

namespace blurcef {

Pipe::Pipe()
    : m_stop(CreateEventW(nullptr, TRUE, FALSE, nullptr)), m_read(CreateEventW(nullptr, TRUE, FALSE, nullptr)), m_written(CreateEventW(nullptr, TRUE, FALSE, nullptr))
{
}

Pipe::~Pipe()
{
    stop();
    if (m_pipe != INVALID_HANDLE_VALUE)
        CloseHandle(m_pipe);
    for (const HANDLE event : {m_stop, m_read, m_written})
        CloseHandle(event);
}

bool Pipe::create(const std::wstring& name)
{
    constexpr DWORD kRoom = 1 << 16;
    m_pipe = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                              PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, kRoom, kRoom, 0, nullptr);
    return m_pipe != INVALID_HANDLE_VALUE;
}

bool Pipe::waitForOther(DWORD milliseconds)
{
    OVERLAPPED work{};
    work.hEvent = m_read;
    ResetEvent(m_read);
    if (ConnectNamedPipe(m_pipe, &work))
        return true;
    if (GetLastError() == ERROR_PIPE_CONNECTED)
        return true;
    DWORD moved = 0;
    return GetLastError() == ERROR_IO_PENDING && finish(work, moved, milliseconds);
}

bool Pipe::connect(const std::wstring& name)
{
    m_pipe = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr);
    return m_pipe != INVALID_HANDLE_VALUE;
}

bool Pipe::finish(OVERLAPPED& work, DWORD& moved, DWORD milliseconds)
{
    const HANDLE events[] = {work.hEvent, m_stop};
    if (WaitForMultipleObjects(2, events, FALSE, milliseconds) == WAIT_OBJECT_0)
        return GetOverlappedResult(m_pipe, &work, &moved, FALSE) != 0;
    // Windows still writes to `work` until this has worked.
    CancelIoEx(m_pipe, &work);
    GetOverlappedResult(m_pipe, &work, &moved, TRUE);
    return false;
}

bool Pipe::move(void* bytes, std::size_t count, bool isReading)
{
    auto* place = static_cast<char*>(bytes);
    while (count > 0) {
        OVERLAPPED work{};
        work.hEvent = isReading ? m_read : m_written;
        ResetEvent(work.hEvent);
        const DWORD part = static_cast<DWORD>(std::min<std::size_t>(count, 1 << 20));
        DWORD moved = 0;
        const BOOL done = isReading ? ReadFile(m_pipe, place, part, nullptr, &work) : WriteFile(m_pipe, place, part, nullptr, &work);
        if (!done && GetLastError() != ERROR_IO_PENDING)
            return false;
        if (!finish(work, moved, INFINITE) || moved == 0)
            return false;
        place += moved;
        count -= moved;
    }
    return true;
}

bool Pipe::read(Head& head, std::string& content)
{
    if (!move(&head, sizeof(head), true) || head.length > kLongestMessage)
        return false;
    content.resize(head.length);
    return move(content.data(), content.size(), true);
}

bool Pipe::write(Message what, std::uint32_t about, std::string_view content)
{
    const Head head{what, about, static_cast<std::uint32_t>(content.size())};
    std::string bytes(sizeof(head) + content.size(), '\0');
    std::memcpy(bytes.data(), &head, sizeof(head));
    std::memcpy(bytes.data() + sizeof(head), content.data(), content.size());
    const std::lock_guard lock(m_writing);
    return move(bytes.data(), bytes.size(), false);
}

} // namespace blurcef
