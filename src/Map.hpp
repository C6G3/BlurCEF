#pragma once
// The roads of a race, out of the file that the game draws the map in its corner from: flat shapes, one file for each city, such as
// "Ui\Data\ipf\MiniMap\usa_la_longbeachdocks_game.ipf". In there, "usa_la_longbeachdocks_2" is the road of a route, cut into pieces, and
// "usa_la_longbeachdocks_2_alt" the line where a lap begins.

#include <string>
#include <string_view>
#include <vector>

namespace blurcef {

/// From 0 to 1 on the whole map: from the left to the right, and from the top to the bottom.
struct Corner {
    float x, y;
};
using Piece = std::vector<Corner>;

/// The pieces of the shape with this name, or of all shapes in the group that is called like that; capitals don't matter. None when there is
/// neither, or when the file isn't whole.
std::vector<Piece> piecesOf(std::string_view file, std::string_view name);

/// The part of the world on such a map, in metres. z is highest at its top.
struct MapEdges {
    float left, bottom, right, top;
};

/// What the pages get, as JSON: {"name": "usa_la_longbeachdocks_2", "roads": [[x, z, x, z, ...], ...], "start": [[...]]}, in metres in the world.
/// "null" when there is no road.
std::string mapForPages(std::string_view file, std::string_view route, const MapEdges& edges);

} // namespace blurcef
