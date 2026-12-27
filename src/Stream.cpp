#include "Stream.hpp"

#include "Bytes.hpp"
#include "Log.hpp"
#include "Tiles.hpp"

#include <winsock2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <thread>
#include <utility>

namespace blurcef {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

// A packet begins with a Head. What follows depends on its kind:
//   Cars     how many, and for each: player, car, how many screens, and for each: width, height, brightness, texture
//   Watch    WatchHead: somebody looks at a car. And which packets got lost on their way to him, for each: screen, number
//   Picture  PictureHead, and tiles of one of its screens
enum class Kind : std::uint8_t { Cars = 1, Watch = 2, Picture = 3 };

constexpr std::uint32_t kMagic = 0x46454342; // "BCEF"
constexpr std::uint8_t kVersion = 1;

struct Head {
    std::uint32_t magic;
    std::uint8_t version;
    Kind kind;
    std::uint16_t unused;
    std::uint64_t sender; ///< a random number, for every PC and every time
};
static_assert(sizeof(Head) == 16);

struct WatchHead {
    std::uint32_t car;
    std::uint8_t player, perSecond;
    std::uint8_t needsAll; ///< there are tiles that have never come
    std::uint8_t lost;     ///< how many packets
};
static_assert(sizeof(WatchHead) == 8);

struct PictureHead {
    std::uint32_t car;
    std::uint32_t number;  ///< goes up with every packet for this screen. A gap means that something got lost
    std::uint16_t width, height;
    std::uint8_t player, screen;
    std::uint8_t isLast;   ///< with this one the picture is complete
    std::uint8_t unused;
};
static_assert(sizeof(PictureHead) == 16);

constexpr std::size_t kPacket = 1400; // bytes: with what the network adds, it stays below the usual 1,500
static_assert(sizeof(Head) + sizeof(PictureHead) + TileWriter::kLargest <= kPacket);

constexpr auto kSayEvery = 1000ms;
constexpr auto kForgetAfter = 8s;     // a PC that says nothing any more
constexpr auto kAskEvery = 250ms, kAskForLost = 50ms;
constexpr auto kLooksFor = 500ms;     // after the game has said so the last time
constexpr auto kWatchedFor = 1500ms;  // after somebody has asked for it
constexpr auto kAllAgainAfter = 700ms;
constexpr auto kAllWithin = 6s;       // each tile goes once more, whether it has changed or not
constexpr std::size_t kMostLost = 60, kRemembered = 256; // packets: in one question; and those whose tiles can still be sent again
constexpr std::size_t kBytesPerSecond = 1'000'000;
constexpr std::uint32_t kFewest = 4;  // pictures per second, in a network that loses a lot
constexpr std::size_t kMostCars = 4, kMostScreens = Stream::kMostScreens; // of one PC; of one car
constexpr std::size_t kMostSenders = 40, kMostWatchers = 8;
constexpr int kSmallest = 16, kLargest = 2048;
constexpr std::size_t kLongestName = 60;

class Socket {
public:
    explicit Socket(const Address& address)
    {
        WSADATA about;
        if (WSAStartup(MAKEWORD(2, 2), &about) != 0)
            throw std::runtime_error("Windows has no network");
        m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        const sockaddr_in here = placeOf(address);
        if (m_socket == INVALID_SOCKET || bind(m_socket, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) != 0) {
            const int error = WSAGetLastError();
            close();
            throw std::runtime_error(std::format("UDP port {} can't be used (Windows error {})", address.port, error));
        }
        constexpr int kRoom = 1 << 20; // for a whole picture at once
        constexpr BOOL kYes = TRUE;
        setsockopt(m_socket, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&kRoom), sizeof(kRoom));
        setsockopt(m_socket, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&kRoom), sizeof(kRoom));
        setsockopt(m_socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&kYes), sizeof(kYes));
        u_long dontWait = 1;
        ioctlsocket(m_socket, FIONBIO, &dontWait);
        constexpr DWORD kConnectionReset = _WSAIOW(IOC_VENDOR, 12); // SIO_UDP_CONNRESET, which not every SDK has
        BOOL tellAboutClosedPorts = FALSE; // otherwise reading fails after a packet to a PC without the plugin
        DWORD unused = 0;
        WSAIoctl(m_socket, kConnectionReset, &tellAboutClosedPorts, sizeof(tellAboutClosedPorts), nullptr, 0, &unused, nullptr, nullptr);
    }
    ~Socket() { close(); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    /// Until a packet comes, but not longer than this.
    void wait(std::chrono::milliseconds longest) const
    {
        fd_set sockets;
        FD_ZERO(&sockets);
        FD_SET(m_socket, &sockets);
        const timeval time{0, static_cast<long>(longest.count() * 1000)};
        select(0, &sockets, nullptr, nullptr, &time);
    }

    /// Returns the bytes of the next packet, or nothing. They are valid until the next call.
    std::span<const char> receive(Address& from)
    {
        sockaddr_in place{};
        int length = sizeof(place);
        const int size = recvfrom(m_socket, m_packet.data(), static_cast<int>(m_packet.size()), 0, reinterpret_cast<sockaddr*>(&place), &length);
        if (size <= 0)
            return {};
        std::memcpy(from.ip.data(), &place.sin_addr, from.ip.size());
        from.port = ntohs(place.sin_port);
        return std::span(m_packet).first(static_cast<std::size_t>(size));
    }

    void send(const std::vector<char>& packet, const Address& to) const
    {
        const sockaddr_in place = placeOf(to);
        sendto(m_socket, packet.data(), static_cast<int>(packet.size()), 0, reinterpret_cast<const sockaddr*>(&place), sizeof(place));
    }

private:
    static sockaddr_in placeOf(const Address& address)
    {
        sockaddr_in place{};
        place.sin_family = AF_INET;
        place.sin_port = htons(address.port);
        std::memcpy(&place.sin_addr, address.ip.data(), address.ip.size());
        return place;
    }

    void close()
    {
        if (m_socket != INVALID_SOCKET)
            closesocket(m_socket);
        WSACleanup();
    }

    SOCKET m_socket = INVALID_SOCKET;
    std::array<char, 2048> m_packet{};
};

std::size_t pixelsOf(const Cut& cut) { return static_cast<std::size_t>(cut.width) * static_cast<std::size_t>(cut.height); }

/// Notes which tiles are other ones than before.
void compare(const std::uint32_t* now, std::vector<std::uint32_t>& before, const Cut& cut, std::vector<char>& changed)
{
    for (int tile = 0; tile < cut.count(); ++tile) {
        const RECT place = cut.place(tile);
        const std::size_t bytes = static_cast<std::size_t>(place.right - place.left) * 4;
        bool isSame = true;
        for (LONG y = place.top; y < place.bottom; ++y) {
            const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(cut.width) + static_cast<std::size_t>(place.left);
            isSame = isSame && std::memcmp(now + at, before.data() + at, bytes) == 0;
            if (!isSame)
                std::memcpy(before.data() + at, now + at, bytes);
        }
        if (!isSame)
            changed[static_cast<std::size_t>(tile)] = 1;
    }
}

} // namespace

bool Stream::canSend(const ScreenLook& screen)
{
    const auto isSize = [](int pixels) { return pixels >= kSmallest && pixels <= kLargest; };
    return isSize(screen.width) && isSize(screen.height) && screen.brightness >= 0 && screen.brightness <= 10 && !screen.texture.empty() && screen.texture.size() <= kLongestName
        && std::ranges::all_of(screen.texture, [](char letter) { return letter >= ' ' && letter < 127; });
}

class Stream::Worker {
public:
    Worker(const Address& here, ReadPage readPage) : m_here(here), m_readPage(std::move(readPage)), m_socket(here), m_thread([this] { run(); }) {}

    ~Worker()
    {
        m_stop = true;
        m_thread.join();
    }

    // For the threads of the game ------------------------------------------------------------------------

    void update(std::vector<Address> others, std::vector<ShownCar> ours)
    {
        const std::scoped_lock lock(m_mutex);
        m_others = std::move(others);
        m_ours = std::move(ours);
    }

    std::vector<ShownCar> theirs() const
    {
        const std::scoped_lock lock(m_mutex);
        std::vector<ShownCar> cars;
        for (const auto& [number, sender] : m_senders)
            if (Clock::now() - sender.heard < kForgetAfter)
                cars.insert(cars.end(), sender.cars.begin(), sender.cars.end());
        return cars;
    }

    std::uint32_t wantedOf(std::uint8_t player) const
    {
        const std::scoped_lock lock(m_mutex);
        const auto wanted = m_wanted.find(player);
        return wanted != m_wanted.end() ? wanted->second : 0;
    }

    void watch(std::uint8_t player, std::uint32_t car, std::uint32_t perSecond)
    {
        const std::scoped_lock lock(m_mutex);
        m_looksAt = {player, car, std::min(perSecond, kMostPerSecond), Clock::now()};
    }

    bool show(std::uint32_t car, std::size_t screen, const std::function<bool(const std::uint32_t*, const std::vector<RECT>&)>& show)
    {
        constexpr auto kPatience = 40ms; // the last packet of a picture may be one that got lost
        const std::unique_lock lock(m_picturesMutex, std::try_to_lock);
        if (!lock || m_watched.car != car || screen >= m_received.size())
            return false;
        Received& picture = m_received[screen];
        if (picture.missing > 0 || picture.changed.empty() || (!picture.isComplete && Clock::now() - picture.began < kPatience))
            return false;
        std::vector<RECT> parts;
        parts.reserve(picture.changed.size());
        for (const int tile : picture.changed)
            parts.push_back(picture.cut.place(tile));
        if (!show(picture.pixels.data(), parts))
            return false;
        for (const int tile : picture.changed)
            picture.isNew[static_cast<std::size_t>(tile)] = 0;
        picture.changed.clear();
        return true;
    }

    std::atomic<double> loss = 0;
    std::atomic<std::uint64_t> sent = 0;

private:
    struct Sender {
        Address address;
        std::vector<ShownCar> cars;
        Clock::time_point heard;
    };
    /// Somebody who looks at one of our cars.
    struct Watcher {
        Address address;
        std::uint8_t player;
        std::uint32_t car, perSecond;
        Clock::time_point since, heard;
        bool needsAll;
        std::vector<std::pair<std::uint8_t, std::uint32_t>> lost; ///< packets that didn't come: the screen, and their number
    };
    /// A screen of ours that somebody looks at.
    struct Sending {
        Cut cut;
        std::vector<std::uint32_t> picture; ///< what the others have, or will have soon
        std::vector<char> waits;            ///< for each tile: 1 when it has to go
        std::uint32_t known = 0;            ///< the number of this picture
        std::uint32_t packets = 0;
        int next = 0, again = 0;            ///< the tile with which the next packet begins, and the next one that goes once more
        Clock::time_point due, whole;       ///< when the next picture goes, and when all of it went the last time
        std::vector<std::vector<int>> tilesOf = std::vector<std::vector<int>>(kRemembered); ///< of the last packets, by their number
    };
    /// A screen of the car that the player here looks at.
    struct Received {
        Cut cut;
        std::vector<std::uint32_t> pixels;
        std::vector<char> here, isNew; ///< for each tile
        std::vector<int> changed;      ///< the new ones
        int missing = 0;               ///< so many tiles have never come
        std::uint32_t packets = 0;     ///< the number of the last one
        bool isComplete = false;
        Clock::time_point began;       ///< when the first of the new ones came
    };
    struct Looking {
        std::uint8_t player = 0;
        std::uint32_t car = 0, perSecond = 0;
        Clock::time_point last;
    };

    void run()
    {
        Clock::time_point said{}, asked{};
        bool isBusy = false;
        while (!m_stop) {
            m_socket.wait(isBusy ? 4ms : 50ms);
            try {
                receiveAll();
                const auto now = Clock::now();
                if (now - said >= kSayEvery) {
                    said = now;
                    sayCars();
                }
                const bool isNew = lookAround();
                if (m_watched.car != 0 && (isNew || now - asked >= (m_missed.empty() ? kAskEvery : kAskForLost))) {
                    asked = now;
                    ask();
                }
                isBusy = sendPictures() || m_watched.car != 0;
            } catch (const std::exception& error) {
                failure("LAN: {}.", error.what());
                std::this_thread::sleep_for(kSayEvery);
            }
        }
    }

    ByteWriter packet(Kind kind) const
    {
        ByteWriter out;
        out.put(Head{kMagic, kVersion, kind, 0, m_number});
        return out;
    }

    // What comes in ------------------------------------------------------------------------------------

    void receiveAll()
    {
        Address from;
        for (int i = 0; i < 500; ++i) { // then it's time for other things
            const std::span<const char> bytes = m_socket.receive(from);
            if (bytes.empty())
                return;
            if (loss > 0 && std::uniform_real_distribution<>()(m_random) < loss)
                continue;
            try {
                ByteReader in(bytes);
                const auto head = in.get<Head>();
                if (head.magic != kMagic || head.version != kVersion || head.sender == m_number)
                    continue;
                switch (head.kind) {
                case Kind::Cars: hearCars(head.sender, from, in); break;
                case Kind::Watch: hearWatch(from, in); break;
                case Kind::Picture: takeTiles(from, in); break;
                }
            } catch (const std::runtime_error&) { // a damaged packet is like one that never came
            }
        }
    }

    void hearCars(std::uint64_t number, const Address& from, ByteReader& in)
    {
        std::vector<ShownCar> cars(std::min<std::size_t>(in.get<std::uint8_t>(), kMostCars));
        for (ShownCar& car : cars) {
            car.player = in.get<std::uint8_t>();
            car.car = in.get<std::uint32_t>();
            car.screens.resize(std::min<std::size_t>(in.get<std::uint8_t>(), kMostScreens));
            for (ScreenLook& screen : car.screens) {
                screen.width = in.get<std::uint16_t>();
                screen.height = in.get<std::uint16_t>();
                screen.brightness = in.get<float>();
                screen.texture = in.getText();
                if (!canSend(screen))
                    throw std::runtime_error("such a screen can't be");
            }
        }
        const std::scoped_lock lock(m_mutex);
        std::erase_if(m_senders, [](const auto& entry) { return Clock::now() - entry.second.heard > kForgetAfter; });
        if (m_senders.size() < kMostSenders || m_senders.contains(number))
            m_senders.insert_or_assign(number, Sender{from, std::move(cars), Clock::now()});
    }

    void hearWatch(const Address& from, ByteReader& in)
    {
        const auto head = in.get<WatchHead>();
        const auto now = Clock::now();
        const std::uint32_t perSecond = std::clamp<std::uint32_t>(head.perSecond, 1, kMostPerSecond);
        const auto known = std::ranges::find(m_watchers, from, &Watcher::address);
        if (known != m_watchers.end() && known->player == head.player && known->car == head.car) {
            known->perSecond = perSecond;
            known->heard = now;
            known->needsAll = known->needsAll || head.needsAll != 0;
            for (int left = head.lost; left > 0; --left) {
                const auto screen = in.get<std::uint8_t>();
                known->lost.emplace_back(screen, in.get<std::uint32_t>());
            }
        } else if (known != m_watchers.end()) {
            *known = {from, head.player, head.car, perSecond, now, now, true, {}};
        } else if (m_watchers.size() < kMostWatchers) {
            m_watchers.push_back({from, head.player, head.car, perSecond, now, now, true, {}});
        }
    }

    void takeTiles(const Address& from, ByteReader& in)
    {
        const auto head = in.get<PictureHead>();
        const std::scoped_lock lock(m_picturesMutex);
        if (head.car != m_watched.car || head.player != m_watched.player || from != m_owner || head.screen >= m_received.size())
            return;
        Received& picture = m_received[head.screen];
        if (picture.cut != Cut{head.width, head.height})
            return;
        ++m_came;
        if (picture.packets != 0) {
            const std::uint32_t gap = head.number - picture.packets - 1;
            if (gap > UINT32_MAX / 2 && gap < UINT32_MAX - kRemembered) // it is much older: its PC counts from the beginning again
                picture.packets = 0;
            else if (gap > UINT32_MAX / 2) // it comes too late, and what it brings is on its way again
                return;
            for (std::uint32_t i = gap; i > 0 && gap < kRemembered; --i) {
                ++m_lost;
                if (m_missed.size() < kMostLost)
                    m_missed.emplace_back(head.screen, head.number - i);
            }
        }
        picture.packets = head.number;
        if (picture.changed.empty())
            picture.began = Clock::now();
        TileReader reader(in.rest(), picture.cut);
        for (int tile = reader.next(picture.pixels.data()); tile >= 0; tile = reader.next(picture.pixels.data())) {
            const auto place = static_cast<std::size_t>(tile);
            picture.missing -= picture.here[place] == 0;
            picture.here[place] = 1;
            if (picture.isNew[place] == 0)
                picture.changed.push_back(tile);
            picture.isNew[place] = 1;
        }
        picture.isComplete = head.isLast != 0;
    }

    // What goes out ------------------------------------------------------------------------------------

    void sayCars()
    {
        std::vector<ShownCar> ours;
        std::vector<Address> places;
        {
            const std::scoped_lock lock(m_mutex);
            ours = m_ours;
            places = m_others;
        }
        std::erase_if(ours, [](const ShownCar& car) { return car.screens.empty(); });
        if (ours.empty())
            return;
        places.push_back({{255, 255, 255, 255}, m_here.port}); // whoever is there
        std::ranges::sort(places);
        places.erase(std::unique(places.begin(), places.end()), places.end());

        ours.resize(std::min(ours.size(), kMostCars));
        ByteWriter out = packet(Kind::Cars);
        out.put(static_cast<std::uint8_t>(ours.size()));
        for (const ShownCar& car : ours) {
            const auto count = static_cast<std::uint8_t>(std::min(car.screens.size(), kMostScreens));
            out.put(car.player);
            out.put(car.car);
            out.put(count);
            for (const ScreenLook& screen : std::span(car.screens).first(count)) {
                out.put(screen.width);
                out.put(screen.height);
                out.put(screen.brightness);
                out.putText(screen.texture);
            }
        }
        for (const Address& place : places)
            m_socket.send(out.bytes(), place);
    }

    /// What the player here looks at now. Returns whether that is another car than before.
    bool lookAround()
    {
        Looking looks;
        const ShownCar* car = nullptr;
        Address owner;
        const std::scoped_lock lock(m_mutex, m_picturesMutex);
        if (Clock::now() - m_looksAt.last < kLooksFor)
            looks = m_looksAt;
        for (const auto& [number, sender] : m_senders)
            for (const ShownCar& one : sender.cars)
                if (looks.car != 0 && one.car == looks.car && one.player == looks.player) {
                    car = &one;
                    owner = sender.address;
                }
        if (car == nullptr) {
            m_watched = {};
            m_received.clear();
            m_received.shrink_to_fit();
            return false;
        }
        const auto isSame = [](const Received& picture, const ScreenLook& screen) { return picture.cut == Cut{screen.width, screen.height}; };
        const bool isNew = m_watched.car != looks.car || m_watched.player != looks.player || m_owner != owner || !std::ranges::equal(m_received, car->screens, isSame);
        const std::uint32_t perSecond = isNew ? looks.perSecond : m_watched.perSecond;
        m_watched = looks;
        m_watched.perSecond = std::min(perSecond, looks.perSecond);
        if (looks.perSecond != m_wished) { // sitting down in it
            m_wished = m_watched.perSecond = looks.perSecond;
        }
        if (!isNew)
            return false;
        m_owner = owner;
        m_came = m_lost = 0;
        m_missed.clear();
        m_judged = Clock::now();
        m_received.clear();
        for (const ScreenLook& screen : car->screens) {
            const Cut cut{screen.width, screen.height};
            const auto count = static_cast<std::size_t>(cut.count());
            m_received.push_back({cut, std::vector<std::uint32_t>(pixelsOf(cut)), std::vector<char>(count), std::vector<char>(count), {}, cut.count()});
        }
        return true;
    }

    /// Asks for the pictures of the car that the player here looks at. When many of them get lost, the network has too much to do.
    void ask()
    {
        ByteWriter out = packet(Kind::Watch);
        {
            const std::scoped_lock lock(m_picturesMutex);
            const auto now = Clock::now();
            if (m_came + m_lost >= 10 && now - m_judged >= 700ms) {
                const bool isTooMuch = m_lost * 20 > m_came + m_lost;
                m_watched.perSecond = isTooMuch ? std::max(m_watched.perSecond * 2 / 3, std::min(kFewest, m_wished)) : std::min(m_watched.perSecond + 2, m_wished);
                m_came = m_lost = 0;
                m_judged = now;
            }
            const bool needsAll = std::ranges::any_of(m_received, [](const Received& picture) { return picture.missing > 0; });
            out.put(WatchHead{m_watched.car, m_watched.player, static_cast<std::uint8_t>(m_watched.perSecond), needsAll, static_cast<std::uint8_t>(m_missed.size())});
            for (const auto& [screen, number] : m_missed) {
                out.put(screen);
                out.put(number);
            }
            m_missed.clear(); // what gets lost once more has another number then
        }
        m_socket.send(out.bytes(), m_owner);
    }

    /// Returns whether anybody looks at a car of ours.
    bool sendPictures()
    {
        const auto now = Clock::now();
        for (const Watcher& one : m_watchers)
            if (now - one.heard > kWatchedFor)
                info("LAN: {}.{}.{}.{} has looked at the screens of car {} for {:.0f} seconds.", one.address.ip[0], one.address.ip[1], one.address.ip[2], one.address.ip[3], one.car,
                     std::chrono::duration<double>(one.heard - one.since).count());
        std::erase_if(m_watchers, [&](const Watcher& one) { return now - one.heard > kWatchedFor; });
        std::vector<ShownCar> ours;
        {
            const std::scoped_lock lock(m_mutex);
            m_wanted.clear();
            if (!m_watchers.empty())
                ours = m_ours;
            for (const Watcher& one : m_watchers)
                if (std::ranges::find_if(ours, [&](const ShownCar& car) { return car.player == one.player && car.car == one.car; }) != ours.end())
                    m_wanted[one.player] = std::max(m_wanted[one.player], one.perSecond);
        }
        std::set<std::uint32_t> pages; // that somebody sees
        for (const ShownCar& car : ours) {
            std::vector<Address> to;
            std::uint32_t perSecond = 0;
            bool needsAll = false;
            std::vector<std::pair<std::uint8_t, std::uint32_t>> lost;
            for (Watcher& one : m_watchers) {
                if (one.player != car.player || one.car != car.car)
                    continue;
                to.push_back(one.address);
                perSecond = std::max(perSecond, one.perSecond);
                needsAll = std::exchange(one.needsAll, false) || needsAll;
                lost.insert(lost.end(), one.lost.begin(), one.lost.end());
                one.lost.clear();
            }
            if (to.empty())
                continue;
            for (std::size_t screen = 0; screen < std::min(car.screens.size(), kMostScreens); ++screen) {
                const std::uint32_t page = screen < car.pages.size() ? car.pages[screen] : 0;
                if (page == 0)
                    continue;
                pages.insert(page);
                for (const auto& [which, number] : lost)
                    if (which == screen)
                        sendAgain(m_sending[page], number);
                sendPicture(m_sending[page], page, car, static_cast<std::uint8_t>(screen), to, perSecond, needsAll);
            }
        }
        std::erase_if(m_sending, [&](const auto& entry) { return !pages.contains(entry.first); });
        return !m_watchers.empty();
    }

    /// What was in a packet that got lost goes with the next picture, as it looks by then.
    static void sendAgain(Sending& sending, std::uint32_t number)
    {
        if (number == 0 || number > sending.packets || sending.packets - number >= kRemembered)
            return;
        for (const int tile : sending.tilesOf[number % kRemembered])
            sending.waits[static_cast<std::size_t>(tile)] = 1;
    }

    void sendPicture(Sending& sending, std::uint32_t page, const ShownCar& car, std::uint8_t screen, const std::vector<Address>& to, std::uint32_t perSecond, bool needsAll)
    {
        const auto now = Clock::now();
        const auto every = std::chrono::duration_cast<Clock::duration>(1s) / perSecond;
        const Cut cut{car.screens[screen].width, car.screens[screen].height};
        if (sending.cut != cut) {
            sending = {cut, std::vector<std::uint32_t>(pixelsOf(cut)), std::vector<char>(static_cast<std::size_t>(cut.count())), 0, 0, 0, 0, now, {}};
            needsAll = true;
        }
        if (needsAll && now - sending.whole > kAllAgainAfter) {
            std::ranges::fill(sending.waits, char{1});
            sending.whole = now;
        }
        if (now < sending.due)
            return;
        const bool isNew = m_readPage(page, sending.known, [&](const std::uint32_t* pixels) { compare(pixels, sending.picture, cut, sending.waits); });
        if (!isNew && now < sending.due + every / 2) // the next one may be about to come
            return;
        if (sending.known == 0) // the page hasn't drawn anything yet
            return;
        sending.due = std::max(sending.due + every, now + every / 2);

        const int count = cut.count();
        for (int more = static_cast<int>(static_cast<double>(count) / (std::chrono::duration<double>(kAllWithin).count() * perSecond)) + 1; more > 0; --more) {
            sending.waits[static_cast<std::size_t>(sending.again)] = 1;
            sending.again = (sending.again + 1) % count;
        }
        const std::size_t most = kBytesPerSecond / perSecond;
        std::size_t bytes = 0;
        std::vector<char> packed;
        std::optional<TileWriter> writer;
        const auto begin = [&] {
            ByteWriter out = packet(Kind::Picture);
            out.put(PictureHead{car.car, ++sending.packets, car.screens[screen].width, car.screens[screen].height, car.player, screen, 0, 0});
            packed = out.take();
            writer.emplace(packed, kPacket);
            sending.tilesOf[sending.packets % kRemembered].clear();
        };
        const auto end = [&](bool isLast) {
            packed[sizeof(Head) + offsetof(PictureHead, isLast)] = isLast;
            for (const Address& place : to)
                m_socket.send(packed, place);
            bytes += packed.size();
        };
        begin();
        int tile = sending.next;
        for (int left = count; left > 0 && bytes < most; --left, tile = (tile + 1) % count) {
            char& waits = sending.waits[static_cast<std::size_t>(tile)];
            if (waits == 0)
                continue;
            if (!writer->add(tile, sending.picture.data(), cut)) {
                end(false);
                begin();
                writer->add(tile, sending.picture.data(), cut); // a single one always has room
            }
            sending.tilesOf[sending.packets % kRemembered].push_back(tile);
            waits = 0;
        }
        end(true);
        sending.next = tile;
        sent += bytes * to.size();
    }

    const Address m_here;
    const ReadPage m_readPage;
    std::mt19937_64 m_random{(std::uint64_t{std::random_device()()} << 32) + std::random_device()()};
    const std::uint64_t m_number = m_random();

    // Only for the stream's own thread.
    Socket m_socket;
    std::vector<Watcher> m_watchers;
    std::map<std::uint32_t, Sending> m_sending; ///< by the number of the page
    Address m_owner;                            ///< the PC of the car that the player here looks at
    std::uint32_t m_wished = 0;                 ///< how many pictures per second he would have, if nothing got lost
    std::uint32_t m_came = 0, m_lost = 0;       ///< packets, since the network was judged by them the last time
    Clock::time_point m_judged{};
    std::vector<std::pair<std::uint8_t, std::uint32_t>> m_missed; ///< the lost ones of these that he hasn't asked for yet: screen, number

    std::mutex m_picturesMutex; ///< for these. The stream's thread writes them, and the game copies them
    Looking m_watched;          ///< car 0: he looks at none
    std::vector<Received> m_received;

    mutable std::mutex m_mutex; ///< for everything down to the thread
    std::vector<Address> m_others;
    std::vector<ShownCar> m_ours;
    std::map<std::uint64_t, Sender> m_senders;
    std::map<std::uint8_t, std::uint32_t> m_wanted;
    Looking m_looksAt;

    std::atomic<bool> m_stop = false;
    std::thread m_thread; // last, because it uses all of the above from the start
};

Stream::Stream(Address here, ReadPage readPage) : m_worker(std::make_unique<Worker>(here, std::move(readPage))) {}
Stream::~Stream() = default;

void Stream::update(std::vector<Address> others, std::vector<ShownCar> ours) { m_worker->update(std::move(others), std::move(ours)); }
std::vector<ShownCar> Stream::theirs() const { return m_worker->theirs(); }
std::uint32_t Stream::wantedOf(std::uint8_t player) const { return m_worker->wantedOf(player); }
void Stream::watch(std::uint8_t player, std::uint32_t car, std::uint32_t perSecond) { m_worker->watch(player, car, perSecond); }

bool Stream::show(std::uint32_t car, std::size_t screen, const std::function<bool(const std::uint32_t* pixels, const std::vector<RECT>& changed)>& show)
{
    return m_worker->show(car, screen, show);
}

void Stream::loseSome(double share) { m_worker->loss = share; }
std::uint64_t Stream::sent() const { return m_worker->sent; }

} // namespace blurcef
