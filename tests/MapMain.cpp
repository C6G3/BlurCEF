// map_test: the roads of a race, out of a file as the game has it: one that is made here, and all of the game's own, when there is a folder with them.
//
//   map_test [a folder with the *_game.ipf from ui\data\ipf\minimap in the game's cache\root.pak]

#include "Help.hpp"
#include "Map.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <initializer_list>
#include <string_view>

using namespace blurcef;

namespace {

/// Writes a file of flat shapes.
class ShapeWriter {
public:
    void number(std::uint32_t value) { m_bytes.append(reinterpret_cast<const char*>(&value), sizeof(value)); }
    void numbers(std::initializer_list<float> values)
    {
        for (const float value : values)
            number(std::bit_cast<std::uint32_t>(value));
    }
    void begin(std::uint32_t kind, std::string_view name)
    {
        number(kind);
        number(0);
        number(static_cast<std::uint32_t>(name.size()));
        m_bytes += name;
    }
    void shape(std::string_view name, bool hasColour, std::initializer_list<float> box, std::initializer_list<std::vector<Corner>> pieces)
    {
        begin(1, name);
        number(hasColour);
        if (hasColour)
            numbers({1, 1, 1});
        numbers({0, 0, 0, 1});
        m_bytes += "\xFF\x01";
        numbers(box);
        numbers({0, 0, 1, 1});
        number(static_cast<std::uint32_t>(pieces.size()));
        for (const std::vector<Corner>& piece : pieces) {
            number(static_cast<std::uint32_t>(piece.size()));
            for (const Corner& corner : piece)
                numbers({corner.x, corner.y, 0, 0, 1, 0});
        }
        number(1); // one list of triangles, with three corners
        number(3);
        m_bytes.append(6, '\0');
        number(1); // one line, with two
        number(2);
        m_bytes.append(64, '\0');
    }
    const std::string& bytes() const { return m_bytes; }

private:
    std::string m_bytes;
};

std::string cityFile()
{
    ShapeWriter file;
    file.number(0x00100000);
    file.number(1);
    file.begin(3, "game");
    file.number(1);
    file.begin(3, "<group>");
    file.number(4);
    file.shape("bounds", false, {0, 0, 0, 2, 1, 0}, {});
    file.shape("city_2_alt", true, {1, 0.5f, 0, 1.1f, 0.6f, 0}, {{{1, 0.5f}, {1.1f, 0.5f}, {1.1f, 0.6f}}});
    file.shape("city_2", true, {0, 0, 0, 2, 1, 0}, {{{0, 0}, {1, 0}, {1, 0.5f}}, {{1, 0.5f}, {2, 1}, {0, 1}, {0.5f, 0.75f}}});
    file.shape("city_1", true, {0, 0, 0, 1, 1, 0}, {});
    return file.bytes();
}

void made()
{
    const std::string file = cityFile();
    constexpr MapEdges kWorld{100, -50, 300, 50};
    check(mapForPages(file, "City_2", kWorld) == R"({"name":"City_2","roads":[[100.0,50.0,200.0,50.0,200.0,0.0],[200.0,0.0,300.0,-50.0,100.0,-50.0,150.0,-25.0]],)"
                                                 R"("start":[[200.0,0.0,210.0,0.0,210.0,-10.0]]})",
          "the roads of a route are where they are in the world");
    check(piecesOf(file, "<GROUP>").size() == 3 && piecesOf(file, "game").size() == 3, "a group has the pieces of all its shapes");
    check(mapForPages(file, "city_3", kWorld) == "null" && mapForPages(file, "city_1", kWorld) == "null", "a route without a road has no map");
    bool isSafe = true;
    for (std::size_t size = 0; size < file.size(); ++size)
        isSafe = isSafe && piecesOf(std::string_view(file).substr(0, size), "city_2").empty();
    check(isSafe, "half a file has none, wherever it ends");
}

void ofTheGame(const std::filesystem::path& folder)
{
    int cities = 0, routes = 0;
    std::size_t largest = 0;
    for (const std::filesystem::path& path : std::filesystem::directory_iterator(folder)) {
        constexpr std::string_view kEnd = "_game";
        std::string name = path.stem().string();
        if (path.extension() != ".ipf" || !name.ends_with(kEnd))
            continue;
        name.resize(name.size() - kEnd.size());
        const std::string file = contentOf(path).value_or("");
        int found = 0;
        for (int number = 1; number < 10; ++number) {
            const std::string map = mapForPages(file, std::format("{}_{}", name, number), {0, 0, 1600, 900});
            found += map != "null";
            largest = std::max(largest, map.size());
        }
        routes += found;
        cities += found > 0;
    }
    check(cities >= 12 && routes >= 30, std::format("the game has {} routes in {} cities, and the longest map has {} KB", routes, cities, largest / 1024));
}

} // namespace

int main(int argc, char** argv)
{
    made();
    if (argc > 1)
        ofTheGame(argv[1]);
    finish();
}
