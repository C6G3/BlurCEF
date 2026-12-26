#include "Link.hpp"

#include <cstring>
#include <utility>

namespace blurcef {
namespace {

std::string withNumber(std::uint32_t number, std::string_view text)
{
    std::string content(sizeof(number), '\0');
    std::memcpy(content.data(), &number, sizeof(number));
    return content.append(text);
}

} // namespace

void Link::listen(Listener listener, std::function<void()> lost)
{
    m_thread = std::thread([this, listener = std::move(listener), lost = std::move(lost)] {
        Head head{};
        std::string content;
        while (m_pipe.read(head, content)) {
            if (head.what == Message::File || head.what == Message::NoFile)
                answer(head, content);
            else
                listener(head, std::move(content));
        }
        lost();
    });
}

void Link::stop()
{
    m_pipe.stop();
    if (m_thread.joinable())
        m_thread.join();
}

void Link::log(std::uint32_t level, std::string_view text) { send(Message::Log, 0, withNumber(level, text)); }

void Link::ask(std::uint32_t car, std::string_view file, Answer answer)
{
    std::uint32_t question = 0;
    {
        const std::lock_guard lock(m_mutex);
        question = ++m_questions;
        m_waiting.emplace(question, std::move(answer));
    }
    send(Message::Ask, question, withNumber(car, file));
}

void Link::answer(const Head& head, std::string& content)
{
    Answer wanted;
    {
        const std::lock_guard lock(m_mutex);
        const auto found = m_waiting.find(head.about);
        if (found == m_waiting.end())
            return;
        wanted = std::move(found->second);
        m_waiting.erase(found);
    }
    wanted(head.what == Message::File ? std::optional(std::move(content)) : std::nullopt);
}

} // namespace blurcef
