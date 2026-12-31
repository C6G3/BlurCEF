#pragma once
// Starts the browser beside the game, and talks to it. It is a program of its own (browser/): the game has only 2 GB of memory,
// and goes on when a page crashes.

#include "Pipe.hpp"
#include "SharedBoard.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace blurcef {

/// Hears what the browser has to say, on a thread of its own.
class BrowserListener {
public:
    virtual ~BrowserListener() = default;

    /// A page needs a file. `owner` is the number of the car that brings it along, or kOfScripts.
    virtual std::optional<std::string> onFile(std::uint32_t owner, const std::string& file) = 0;
    /// A page says something to the game's scripts: a name, and JSON.
    virtual void onSay(std::uint32_t page, const std::string& name, const std::string& value) = 0;
    virtual void onPointer(std::uint32_t page, PointerShape shape) = 0;
    /// The player has begun to write into a text field of the page, or has ended that.
    virtual void onTyping(std::uint32_t page, bool isTyping) = 0;
    /// The page wants its window to go; or, when that isn't its wish, the player has pressed Escape in there, and the page didn't care.
    virtual void onLeave(std::uint32_t page, bool isWish) = 0;
};

class Browser {
public:
    /// `folder` is where BlurCef.exe is. Nothing is started before the first page.
    Browser(std::filesystem::path folder, BrowserListener& listener);
    /// Never happens: the game calls into the plugin until its very end. Windows ends the browser together with the game.
    ~Browser() = delete;

    bool isInstalled() const;

    // All of these from any thread. None of them waits.

    /// Loads a page, for example blurcef://car1824408423/dash.html. Returns its number, or 0 when there is no memory for its pictures.
    std::uint32_t open(const std::string& address, const OpenPage& about);
    /// The same page in another size. Its next picture is a whole one.
    bool resize(std::uint32_t page, const OpenPage& about);
    void close(std::uint32_t page);
    bool isOpen(std::uint32_t page);
    void setRate(std::uint32_t page, std::uint32_t perSecond);
    /// The numbers of its car, for a page on a screen; or those of the player's car, for all windows: kAllPages.
    void tell(std::uint32_t page, const CarNow& car);
    /// `value` is JSON. A page that isn't there yet hears it later.
    void tell(std::uint32_t page, const std::string& name, const std::string& value);
    /// The same for all pages, also for those that are opened later.
    void tellAll(const std::string& name, const std::string& value);
    void use(std::uint32_t page, const MouseNow& mouse);
    void use(std::uint32_t page, const KeyNow& key);
    void setFocus(std::uint32_t page, bool hasFocus);

    /// Gives what is new of a page to `show`: the whole picture, and which part has changed. When that returns false, the same
    /// comes again. Returns whether there was something.
    bool update(std::uint32_t page, const std::function<bool(const std::uint32_t* pixels, const RECT& changed)>& show);
    /// The same for somebody else than the game, on a thread of his own: gives the whole newest picture to `look`, unless it is the one with
    /// the number `known`; then this is its number. It takes nothing away from update().
    bool look(std::uint32_t page, std::uint32_t& known, const std::function<void(const std::uint32_t* pixels)>& look);
    /// What the page has drawn until now is of no use any more.
    void forgetPicture(std::uint32_t page);
    /// How solid the page is at a place of its picture, 0 to 255. Nothing when the browser is drawing there just now.
    std::optional<int> solidAt(std::uint32_t page, int x, int y);

private:
    struct Order {
        Message what;
        std::uint32_t about;
        std::string content;
    };
    struct Opening {
        std::string address;
        OpenPage about;
        std::wstring memory; ///< the name of that for the pictures

        Order order(std::uint32_t page) const;
    };

    void send(Order order);
    void introduce(std::uint32_t page, const Opening& opening, std::deque<Order>& orders) const;
    std::vector<std::uint32_t> pages();
    void run();
    bool start(const std::wstring& pipe);
    void hear(Pipe& pipe, const Head& head, const std::string& content);
    void watchFiles();
    void work(Pipe& pipe, const std::atomic<bool>& isOver);

    std::filesystem::path m_folder;
    BrowserListener& m_listener;
    std::atomic<bool> m_isStarted = false;

    std::mutex m_picturesMutex; ///< for these. It is held while the game copies a picture
    std::map<std::uint32_t, std::shared_ptr<SharedBoard>> m_pictures;

    std::mutex m_mutex; ///< for these
    std::condition_variable m_hasWork;
    std::uint32_t m_count = 0;
    std::map<std::uint32_t, Opening> m_openings; ///< all pages there are. A new browser hears about them first
    std::map<std::string, std::string> m_known;  ///< the newest that all pages have been told
    std::deque<Order> m_orders;
    bool m_isReady = false, m_isOver = false;
    std::map<std::pair<std::uint32_t, std::string>, std::size_t> m_asked; ///< the files of the pages, and what they were like
};

} // namespace blurcef
