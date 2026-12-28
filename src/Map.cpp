#include "Map.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace blurcef {
namespace {

bool isSame(std::string_view a, std::string_view b)
{
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

/// Goes through such a file from its beginning to its end, and keeps what it is looking for. All numbers have four bytes.
class ShapeReader {
public:
    ShapeReader(std::string_view file, std::string_view name) : m_file(file), m_name(name) {}

    std::vector<Piece> read()
    {
        constexpr std::uint32_t kVersion = 0x0010; // and a smaller one behind it
        if (number() >> 16 != kVersion)
            throw std::runtime_error("another kind of file");
        for (std::uint32_t left = number(); left > 0; --left)
            readAny(false, 0);
        const float width = m_right - m_left, height = m_bottom - m_top;
        if (!m_found.empty() && (width <= 0 || height <= 0))
            throw std::runtime_error("it has no size");
        for (Piece& piece : m_found)
            for (Corner& corner : piece)
                corner = {(corner.x - m_left) / width, (corner.y - m_top) / height};
        return std::move(m_found);
    }

private:
    enum Kind : std::uint32_t { kShape = 1, kGroup = 3 };
    enum Fill : std::uint32_t { kNothing = 0, kColour = 1 };

    std::string_view take(std::size_t count, std::size_t size = 1)
    {
        if (count > m_file.size() / size)
            throw std::runtime_error("it ends too early");
        const std::string_view taken = m_file.substr(0, count * size);
        m_file.remove_prefix(taken.size());
        return taken;
    }
    template <class Value>
    Value next()
    {
        Value value;
        std::memcpy(&value, take(sizeof(value)).data(), sizeof(value));
        return value;
    }
    std::uint32_t number() { return next<std::uint32_t>(); }

    /// `isWanted`: a group around it has the name.
    void readAny(bool isWanted, int depth)
    {
        constexpr int kDeepest = 32;
        const std::uint32_t kind = number();
        if ((kind != kShape && kind != kGroup) || depth > kDeepest)
            throw std::runtime_error("something unknown is in it");
        number();
        const std::string_view name = take(number());
        isWanted = isWanted || isSame(name, m_name);
        if (kind == kShape) {
            readShape(isWanted);
            return;
        }
        for (std::uint32_t left = number(); left > 0; --left)
            readAny(isWanted, depth + 1);
    }

    void readShape(bool isWanted)
    {
        const std::uint32_t fill = number();
        if (fill != kNothing && fill != kColour)
            throw std::runtime_error("a fill of an unknown kind");
        take(fill == kColour ? 3 : 0, sizeof(float));
        take(4, sizeof(float)); // the colour of the line around it, and how wide that is
        take(2);                // how much one sees of it, and whether two layers of it cover each other
        const Corner low = next<Corner>(); // its box
        next<float>();
        const Corner high = next<Corner>();
        next<float>();
        take(4, sizeof(float)); // the same in a picture
        m_left = std::min(m_left, low.x);
        m_top = std::min(m_top, low.y);
        m_right = std::max(m_right, high.x);
        m_bottom = std::max(m_bottom, high.y);
        for (std::uint32_t pieces = number(); pieces > 0; --pieces) {
            Piece piece;
            for (std::uint32_t corners = number(); corners > 0; --corners) {
                const Corner corner = next<Corner>();
                take(4, sizeof(float)); // where it is in a picture
                if (isWanted)
                    piece.push_back(corner);
            }
            if (piece.size() > 2)
                m_found.push_back(std::move(piece));
        }
        // The same once more, cut into triangles: which corners they have, and then the line around it.
        for (const std::size_t size : {sizeof(std::uint16_t), 8 * sizeof(float)})
            for (std::uint32_t lists = number(); lists > 0; --lists)
                take(number(), size);
    }

    std::string_view m_file, m_name;
    std::vector<Piece> m_found;
    float m_left = 1e9f, m_top = 1e9f, m_right = -1e9f, m_bottom = -1e9f; ///< of everything in the file: that is the whole map
};

std::string listOf(const std::vector<Piece>& pieces, const MapEdges& edges)
{
    std::string list = "[";
    for (const Piece& piece : pieces) {
        list += list.size() > 1 ? ",[" : "[";
        for (const Corner& corner : piece)
            std::format_to(std::back_inserter(list), "{}{:.1f},{:.1f}", &corner == piece.data() ? "" : ",", edges.left + corner.x * (edges.right - edges.left),
                           edges.top - corner.y * (edges.top - edges.bottom));
        list += ']';
    }
    return list + ']';
}

} // namespace

std::vector<Piece> piecesOf(std::string_view file, std::string_view name)
{
    try {
        return ShapeReader(file, name).read();
    } catch (const std::runtime_error&) {
        return {};
    }
}

std::string mapForPages(std::string_view file, std::string_view route, const MapEdges& edges)
{
    const std::vector<Piece> roads = piecesOf(file, route);
    if (roads.empty())
        return "null";
    std::string name(route);
    std::erase_if(name, [](unsigned char letter) { return letter < ' ' || letter == '"' || letter == '\\'; });
    return std::format(R"({{"name":"{}","roads":{},"start":{}}})", name, listOf(roads, edges), listOf(piecesOf(file, std::string(route) + "_alt"), edges));
}

} // namespace blurcef
