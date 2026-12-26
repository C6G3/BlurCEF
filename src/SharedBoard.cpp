#include "SharedBoard.hpp"

namespace blurcef {

SharedBoard::~SharedBoard()
{
    if (m_board != nullptr)
        UnmapViewOfFile(m_board);
    for (const HANDLE handle : {m_memory, m_mutex})
        if (handle != nullptr)
            CloseHandle(handle);
}

bool SharedBoard::create(const std::wstring& name, std::uint32_t width, std::uint32_t height)
{
    m_mutex = CreateMutexW(nullptr, FALSE, (name + L" lock").c_str());
    m_memory = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(sizeOfBoard(width, height)), name.c_str());
    if (m_mutex == nullptr || m_memory == nullptr || !map(width, height))
        return false;
    m_board->width = width;
    m_board->height = height;
    return true;
}

bool SharedBoard::open(const std::wstring& name, std::uint32_t width, std::uint32_t height)
{
    m_mutex = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, (name + L" lock").c_str());
    m_memory = OpenFileMappingW(FILE_MAP_WRITE | FILE_MAP_READ, FALSE, name.c_str());
    return m_mutex != nullptr && m_memory != nullptr && map(width, height) && m_board->width == width && m_board->height == height;
}

bool SharedBoard::map(std::uint32_t width, std::uint32_t height)
{
    m_board = static_cast<Board*>(MapViewOfFile(m_memory, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, sizeOfBoard(width, height)));
    return m_board != nullptr;
}

bool SharedBoard::lock(DWORD milliseconds)
{
    const DWORD result = WaitForSingleObject(m_mutex, milliseconds);
    return result == WAIT_OBJECT_0 || result == WAIT_ABANDONED; // abandoned: the other side is gone, the picture still good
}

} // namespace blurcef
