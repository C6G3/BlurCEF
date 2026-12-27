// The way of a screen to another PC, without the game: packing its tiles, sending them from one address of this PC to another, and what a
// real page costs.
//
//   stream_test                                                               everything that needs no browser
//   stream_test <folder with BlurCef.exe> <folder of a page> <page> [width height]    how many bytes the page's changes are

#include "Help.hpp"
#include "Stream.hpp"
#include "Tiles.hpp"

#include <winsock2.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <random>

namespace {

using Clock = std::chrono::steady_clock;
using namespace blurcef;

constexpr std::size_t kMost = 1364;

/// All tiles of a picture, packed into pieces of at most so many bytes.
std::vector<std::vector<char>> packed(const std::vector<std::uint32_t>& picture, const Cut& cut)
{
    std::vector<std::vector<char>> pieces;
    for (int tile = 0; tile < cut.count();) {
        std::vector<char>& piece = pieces.emplace_back();
        TileWriter writer(piece, kMost);
        while (tile < cut.count() && writer.add(tile, picture.data(), cut))
            ++tile;
        if (piece.empty())
            return {}; // a tile that never fits
    }
    return pieces;
}

std::size_t sizeOf(const std::vector<std::vector<char>>& pieces)
{
    std::size_t bytes = 0;
    for (const std::vector<char>& piece : pieces)
        bytes += piece.size();
    return bytes;
}

void testPacking()
{
    std::mt19937 random(1);
    const auto any = [&random](int most) { return static_cast<std::uint32_t>(random() % static_cast<unsigned>(most)); };
    const std::pair<const char*, std::function<std::uint32_t(int, int)>> kPictures[] = {
        {"nothing at all", [](int, int) { return 0xFF000000; }},
        {"clear", [](int, int) { return 0u; }},
        {"noise", [&](int, int) { return static_cast<std::uint32_t>(random()); }},
        {"a gradient", [](int x, int y) { return 0xFF000000 | static_cast<std::uint32_t>(x * 2 & 0xFF) << 16 | static_cast<std::uint32_t>(y & 0xFF) << 8 | static_cast<std::uint32_t>(x + y & 0xFF); }},
        {"few colours", [&](int, int) { return 0x1A000000 | any(3) * 0x102030; }},
        {"small steps", [&](int, int) { static std::uint32_t s_last = 0x80808080; return s_last += any(5) + any(5) * 0x100 + any(5) * 0x10000 - 0x020202; }},
        {"stripes of glow", [](int x, int y) { return static_cast<std::uint32_t>(x / 5 * 40 + y) << 24 | 0x00FFFFFF; }}};
    for (const Cut cut : {Cut{1024, 1024}, Cut{100, 37}, Cut{16, 16}, Cut{17, 1}, Cut{2048, 2048}}) {
        for (const auto& [name, colour] : kPictures) {
            std::vector<std::uint32_t> picture(static_cast<std::size_t>(cut.width) * static_cast<std::size_t>(cut.height));
            for (int y = 0; y < cut.height; ++y)
                for (int x = 0; x < cut.width; ++x)
                    picture[static_cast<std::size_t>(y) * static_cast<std::size_t>(cut.width) + static_cast<std::size_t>(x)] = colour(x, y);
            const auto began = Clock::now();
            const std::vector<std::vector<char>> pieces = packed(picture, cut);
            const auto between = Clock::now();
            std::vector<std::uint32_t> other(picture.size(), 0x12345678);
            int count = 0;
            for (const std::vector<char>& piece : pieces) {
                TileReader reader(piece, cut);
                while (reader.next(other.data()) >= 0)
                    ++count;
            }
            const auto end = Clock::now();
            const auto milliseconds = [](auto time) { return std::chrono::duration<double, std::milli>(time).count(); };
            const bool isGood = other == picture && count == cut.count() && std::ranges::all_of(pieces, [](const std::vector<char>& piece) { return piece.size() <= kMost; });
            check(isGood, std::format("{} x {}, {}: {} bytes become {} in {} pieces ({:.1f} ms, and {:.1f} ms back)", cut.width, cut.height, name, picture.size() * 4, sizeOf(pieces), pieces.size(),
                                      milliseconds(between - began), milliseconds(end - between)));
        }
    }

    // Damaged or made up. Around the picture stands a mark that nobody may touch.
    const Cut cut{200, 120};
    constexpr std::size_t kAround = 4096;
    constexpr std::uint32_t kMark = 0xDEADBEEF;
    std::vector<std::uint32_t> room(kAround * 2 + 200 * 120, kMark);
    std::vector<std::uint32_t> picture(200 * 120);
    for (std::uint32_t& pixel : picture)
        pixel = any(4) == 0 ? static_cast<std::uint32_t>(random()) : 0xFF102030;
    const std::vector<std::vector<char>> pieces = packed(picture, cut);
    long long tiles = 0;
    for (int round = 0; round < 200'000; ++round) {
        std::vector<char> bytes = pieces[any(static_cast<int>(pieces.size()))];
        if (round % 3 == 0) {
            bytes.resize(any(1400));
            std::ranges::generate(bytes, [&] { return static_cast<char>(random()); });
        } else {
            for (std::uint32_t i = any(8); i-- > 0;)
                bytes[any(static_cast<int>(bytes.size()))] = static_cast<char>(random());
            if (round % 3 == 1)
                bytes.resize(any(static_cast<int>(bytes.size()) + 1));
        }
        TileReader reader(bytes, cut);
        for (int most = 0; most < 5000 && reader.next(room.data() + kAround) >= 0; ++most)
            ++tiles;
    }
    const auto isMark = [](std::uint32_t pixel) { return pixel == kMark; };
    check(std::ranges::all_of(room.begin(), room.begin() + kAround, isMark) && std::ranges::all_of(room.end() - kAround, room.end(), isMark),
          std::format("200,000 damaged packets write nowhere else ({} tiles in them still made sense)", tiles));
}

/// A screen that changes all the time: a needle that turns, a number that goes up, and much that stays.
class MadeUpPage {
public:
    explicit MadeUpPage(const Cut& cut) : m_cut(cut)
    {
        for (int y = 0; y < cut.height; ++y)
            for (int x = 0; x < cut.width; ++x) {
                m_angles.push_back(static_cast<short>(std::atan2(y - cut.height / 2.0, x - cut.width / 2.0) * kTurn / 6.283185307));
                m_ground.push_back(0xFF000000 | static_cast<std::uint32_t>(x / 8 % 3 * 20 + y / 8 % 5));
            }
        m_pixels = m_ground;
    }

    void draw(double time)
    {
        const std::lock_guard lock(m_mutex);
        const int needle = static_cast<int>(time * 1000);
        for (std::size_t i = 0; i < m_pixels.size(); ++i)
            m_pixels[i] = ((m_angles[i] - needle) & (kTurn - 1)) < 60 ? 0xFFFF3020 : m_ground[i];
        const std::size_t bar = static_cast<std::size_t>(time * 40) % static_cast<std::size_t>(m_cut.width);
        for (int y = 0; y < 12; ++y)
            std::fill_n(m_pixels.begin() + static_cast<std::ptrdiff_t>(y) * m_cut.width, bar, 0xC0207FFF);
        ++m_number;
    }
    bool look(std::uint32_t& known, const std::function<void(const std::uint32_t*)>& look)
    {
        const std::lock_guard lock(m_mutex);
        ++asked;
        if (known == m_number)
            return false;
        look(m_pixels.data());
        known = m_number;
        return true;
    }
    std::vector<std::uint32_t> pixels()
    {
        const std::lock_guard lock(m_mutex);
        return m_pixels;
    }

    std::atomic<int> asked = 0;

private:
    static constexpr int kTurn = 8192; ///< so many steps

    const Cut m_cut;
    std::mutex m_mutex;
    std::vector<short> m_angles;
    std::vector<std::uint32_t> m_ground, m_pixels;
    std::uint32_t m_number = 0;
};

/// The texture on the other PC, as the game would have it.
struct Shown {
    Cut cut;
    std::vector<std::uint32_t> pixels = std::vector<std::uint32_t>(static_cast<std::size_t>(cut.width) * static_cast<std::size_t>(cut.height));
    int updates = 0;

    bool take(const std::uint32_t* from, const std::vector<RECT>& changed)
    {
        for (const RECT& part : changed)
            for (LONG y = part.top; y < part.bottom; ++y) {
                const auto at = static_cast<std::ptrdiff_t>(y) * cut.width + part.left;
                std::copy_n(from + at, part.right - part.left, pixels.begin() + at);
            }
        ++updates;
        return true;
    }
};

void pass(double seconds) { std::this_thread::sleep_for(std::chrono::duration<double>(seconds)); }

void testStream()
{
    const bool isBorrowed = GetEnvironmentVariableA("CI", nullptr, 0) > 0; // a PC of GitHub's has little time for this
    constexpr std::uint16_t kPort = 20176;
    constexpr std::uint32_t kCar = 1824408423, kPage = 7, kOtherPage = 8;
    constexpr Cut kCut{1024, 1024}, kSmall{120, 50};
    const auto place = [](std::uint8_t last) { return Address{{127, 0, 0, last}, kPort}; };
    MadeUpPage page(kCut), small(kSmall);
    page.draw(0);
    small.draw(0);
    const auto readNothing = [](std::uint32_t, std::uint32_t&, const std::function<void(const std::uint32_t*)>&) { return false; };
    Stream owner(place(31), [&](std::uint32_t number, std::uint32_t& known, const std::function<void(const std::uint32_t*)>& look) {
        return number == kPage ? page.look(known, look) : number == kOtherPage && small.look(known, look);
    });
    Stream guest(place(32), readNothing), third(place(33), readNothing);
    const ShownCar car{3, kCar, {{"chiron_glow", 1024, 1024, 1.5f}, {"radio", 120, 50, 1}}, {kPage, kOtherPage}};
    owner.update({place(32), place(33)}, {car});
    guest.update({place(31), place(33)}, {});
    third.update({place(31), place(32)}, {});
    pass(1.4);
    const std::vector<ShownCar> heard = guest.theirs();
    check(heard.size() == 1 && heard[0].player == 3 && heard[0].car == kCar && heard[0].screens.size() == 2 && heard[0].screens[0].texture == "chiron_glow" && heard[0].screens[0].width == 1024
              && heard[0].screens[0].brightness == 1.5f && heard[0].screens[1].texture == "radio" && heard[0].pages.empty(),
          "the others hear which screens a car has");
    check(owner.theirs().empty(), "... and nothing from those who have none");
    check(owner.sent() == 0 && page.asked == 0 && owner.wantedOf(3) == 0, "as long as nobody looks, no picture goes anywhere");

    // One looks, for six seconds, while the page changes 60 times per second.
    Shown big{kCut}, radio{kSmall};
    const auto began = Clock::now();
    double first = 0;
    const auto drive = [&](double seconds, std::uint32_t perSecond, bool draws) {
        const auto from = Clock::now();
        for (double time = 0; time < seconds; time = std::chrono::duration<double>(Clock::now() - from).count()) {
            if (draws) {
                const double all = std::chrono::duration<double>(Clock::now() - began).count();
                page.draw(all);
                small.draw(all);
            }
            guest.watch(3, kCar, perSecond);
            const bool isNew = guest.show(kCar, 0, [&](const std::uint32_t* pixels, const std::vector<RECT>& changed) { return big.take(pixels, changed); });
            guest.show(kCar, 1, [&](const std::uint32_t* pixels, const std::vector<RECT>& changed) { return radio.take(pixels, changed); });
            if (isNew && first == 0)
                first = std::chrono::duration<double>(Clock::now() - began).count();
            pass(0.012);
        }
    };
    drive(6, 20, true);
    check(owner.wantedOf(3) == 20 && owner.wantedOf(4) == 0, "the owner knows how many pictures somebody wants");
    std::printf("       the first picture after %.2f s, then %.1f per second; %.0f KB per second\n", first, big.updates / (6 - first), static_cast<double>(owner.sent()) / 6000);
    check(first > 0 && first < (isBorrowed ? 4 : 1) && big.updates / (6 - first) > (isBorrowed ? 5 : 15), "the pictures come");
    drive(0.6, 20, false);
    check(big.pixels == page.pixels() && radio.pixels == small.pixels(), "when it stands still, both have the same picture, to the last pixel");

    // Others can look as well, and somebody who asks for a car that isn't there gets nothing.
    const auto secondBegan = Clock::now();
    Shown other{kCut};
    while (Clock::now() - secondBegan < std::chrono::seconds(2)) {
        guest.watch(3, kCar, 20);
        third.watch(3, kCar, 8);
        third.show(kCar, 0, [&](const std::uint32_t* pixels, const std::vector<RECT>& changed) { return other.take(pixels, changed); });
        pass(0.012);
    }
    check(other.pixels == page.pixels(), "a third one can look, too");
    pass(2);
    check(owner.wantedOf(3) == 0, "nobody looks any more");
    const std::uint64_t before = owner.sent();
    const int asked = page.asked;
    pass(1);
    check(owner.sent() == before && page.asked == asked, "... and nothing goes out any more");
    third.watch(5, kCar, 20);
    pass(0.6);
    check(owner.sent() == before, "nothing goes to somebody who asks for another player's car");

    // A bad network: every fifth packet gets lost.
    guest.loseSome(0.2);
    big = Shown{kCut};
    drive(5, 20, true);
    check(owner.wantedOf(3) < 12, std::format("when much gets lost, the other one asks for less: {} pictures per second", owner.wantedOf(3)));
    double healed = 0; // seconds
    for (; healed < 9 && big.pixels != page.pixels(); healed += 0.1)
        drive(0.1, 20, false);
    check(healed < (isBorrowed ? 8 : 3), std::format("what got lost comes again: {:.1f} s after the last change all is right", healed));
    guest.loseSome(0);
    drive(9, 20, true);
    check(owner.wantedOf(3) == 20, "and when the network is good again, he asks for all of them");

    // Somebody else on the network sends nonsense to both.
    const SOCKET enemy = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    std::mt19937 random(2);
    const auto from = Clock::now();
    int shots = 0;
    while (Clock::now() - from < std::chrono::seconds(4)) {
        std::vector<char> bytes(16 + random() % 1400);
        std::ranges::generate(bytes, [&] { return static_cast<char>(random()); });
        const std::uint32_t magic = 0x46454342;
        std::memcpy(bytes.data(), &magic, 4);
        bytes[4] = 1;
        bytes[5] = static_cast<char>(1 + random() % 3);
        if (bytes[5] != 1 && bytes.size() >= 40) { // about the right car
            std::memcpy(bytes.data() + 16, &kCar, 4);
            bytes[bytes[5] == 2 ? 20 : 28] = 3;
        }
        for (const std::uint8_t last : {std::uint8_t{31}, std::uint8_t{32}}) {
            sockaddr_in to{};
            to.sin_family = AF_INET;
            to.sin_port = htons(kPort);
            const std::uint8_t ip[4] = {127, 0, 0, last};
            std::memcpy(&to.sin_addr, ip, 4);
            sendto(enemy, bytes.data(), static_cast<int>(bytes.size()), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
        }
        if (++shots % 50 == 0)
            drive(0.03, 20, true);
    }
    closesocket(enemy);
    drive(6, 20, false);
    check(big.pixels == page.pixels(), std::format("{} packets of nonsense change nothing", shots));

    // The car goes, and its owner as well.
    owner.update({place(32), place(33)}, {});
    pass(1);
    check(owner.wantedOf(3) == 0, "a car that is gone isn't shown any more");
}

/// A drive in front of the page, and what its pictures cost on their way.
void measure(const std::filesystem::path& browserFolder, const std::filesystem::path& pageFolder, const std::string& page, Cut cut)
{
    Listener listener({pageFolder});
    auto& browser = *new Browser(browserFolder, listener);
    const std::uint32_t number = browser.open("blurcef://car1/" + page, {.width = static_cast<std::uint32_t>(cut.width), .height = static_cast<std::uint32_t>(cut.height), .perSecond = 60, .scale = 1});
    struct Try {
        double perSecond;
        std::vector<std::uint32_t> sent;
        double last = 0, bytes = 0, tiles = 0, most = 0, milliseconds = 0;
        int updates = 0;
    };
    const std::size_t pixels = static_cast<std::size_t>(cut.width) * static_cast<std::size_t>(cut.height);
    std::vector<Try> tries;
    for (const double perSecond : {10, 15, 20, 30})
        tries.push_back({perSecond, std::vector<std::uint32_t>(pixels)});
    std::vector<std::uint32_t> newest(pixels);
    std::uint32_t known = 0;
    std::size_t whole = 0;
    CarNow car{};
    car.car = 1;
    car.revLimit = 7000;
    car.onGround = car.engine = car.lights = 1;
    constexpr double kFrom = 5, kSeconds = 25;
    const auto began = Clock::now();
    for (double time = 0; time < kFrom + kSeconds; time = std::chrono::duration<double>(Clock::now() - began).count()) {
        const double drive = std::max(0.0, time - kFrom), kmh = std::max(0.0, 380 * (1 - std::exp(-drive / 9)));
        car.time = time;
        car.speed = static_cast<float>(kmh / 3.6);
        car.gear = 1 + static_cast<int>(kmh / 60);
        car.revs = static_cast<float>(1000 + 5900 * std::fmod(kmh, 60) / 60 + 40 * std::sin(time * 9));
        car.throttle = static_cast<float>(0.75 + 0.25 * std::sin(time * 1.3));
        car.ahead = static_cast<float>(380.0 / 9 * std::exp(-drive / 9) / 3.6 / 9.81);
        car.right = static_cast<float>(0.8 * std::sin(time * 0.7));
        browser.tell(number, car);
        browser.look(number, known, [&](const std::uint32_t* from) { std::copy_n(from, pixels, newest.data()); });
        for (Try& one : tries) {
            if (time < kFrom || time - one.last < 1 / one.perSecond - 0.004)
                continue;
            const auto before = Clock::now();
            std::vector<char> piece;
            double bytes = 0, tiles = 0;
            const auto end = [&] {
                bytes += static_cast<double>(piece.size()) + (piece.empty() ? 0 : 36 + 28); // what stands in front of it, and what the network adds
                piece.clear();
            };
            std::optional<TileWriter> writer(std::in_place, piece, kMost);
            for (int tile = 0; tile < cut.count(); ++tile) {
                const RECT place = cut.place(tile);
                bool isSame = true;
                for (LONG y = place.top; y < place.bottom && isSame; ++y) {
                    const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(cut.width) + static_cast<std::size_t>(place.left);
                    isSame = std::equal(newest.begin() + static_cast<std::ptrdiff_t>(at), newest.begin() + static_cast<std::ptrdiff_t>(at) + (place.right - place.left), one.sent.begin() + static_cast<std::ptrdiff_t>(at));
                }
                if (isSame)
                    continue;
                ++tiles;
                if (!writer->add(tile, newest.data(), cut)) {
                    end();
                    writer.emplace(piece, kMost);
                    writer->add(tile, newest.data(), cut);
                }
            }
            end();
            one.sent = newest;
            one.milliseconds += std::chrono::duration<double, std::milli>(Clock::now() - before).count();
            if (one.updates++ > 0) { // the first one is the whole picture
                one.bytes += bytes;
                one.tiles += tiles;
                one.most = std::max(one.most, bytes);
            } else {
                whole = std::max(whole, static_cast<std::size_t>(bytes));
            }
            one.last = time;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    std::printf("       %s, %d x %d. The whole picture has %.1f KB\n", page.c_str(), cut.width, cut.height, static_cast<double>(whole) / 1000);
    for (const Try& one : tries)
        std::printf("       %2.0f times per second (really %.1f): %6.1f KB per second; each %.1f KB, %.0f tiles, at most %.1f KB; %.2f ms of work\n", one.perSecond, one.updates / kSeconds, one.bytes / kSeconds / 1000,
                    one.bytes / one.updates / 1000, one.tiles / one.updates, one.most / 1000, one.milliseconds / one.updates);
    std::ofstream(pageFolder / "stream_test.raw", std::ios::binary).write(reinterpret_cast<const char*>(newest.data()), static_cast<std::streamsize>(newest.size() * 4));
}

} // namespace

int wmain(int count, wchar_t** words)
{
    timeBeginPeriod(1);
    if (count < 4) {
        openLog(std::filesystem::temp_directory_path() / L"stream_test.log");
        testPacking();
        testStream();
        finish();
    }
    const std::string page = std::filesystem::path(words[3]).string();
    const Cut cut = count > 5 ? Cut{_wtoi(words[4]), _wtoi(words[5])} : Cut{1024, 1024};
    openLog(std::filesystem::path(words[2]) / L"stream_test.log");
    measure(words[1], words[2], page, cut);
    std::fflush(stdout);
    ExitProcess(0);
}
