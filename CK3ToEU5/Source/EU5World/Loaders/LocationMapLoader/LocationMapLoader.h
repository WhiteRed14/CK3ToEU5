#ifndef EU5_LOCATION_MAP_LOADER_H
#define EU5_LOCATION_MAP_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

/* Fork (discoveredBy = 5 and 6, the "range" choices): which EU5 locations touch which, read from the map itself.
 *
 * EU5 has no list of neighbours. It draws every location in its own colour on in_game/map_data/locations.png (16384 x 8192,
 * 8-bit RGB, about 400 MB once unpacked), and in_game/map_data/named_locations/*.txt give each location's colour, as
 * "stockholm = dda910". Two locations are neighbours when a pixel of one touches a pixel of the other, to the right or below
 * (that also covers left and above). default.map says wrap_x = yes, so the last column touches the first. On top of that,
 * in_game/map_data/adjacencies.csv lists the crossings the picture can't show (straits such as Messina), "From;To;Type;...":
 * each of those pairs is a neighbour too.
 *
 * Land, sea and lake locations are all drawn, so a coast touches its sea zone and a sea zone its neighbours.
 *
 * We read the PNG ourselves, one row at a time, so that only two rows are in memory: commonItems bundles miniz (in the zip
 * library the converter links already) for the inflating, and the rest of PNG (chunks, the five row filters) is small. Only
 * what EU5 ships is supported: 8 bits per channel, RGB or RGBA or a palette, not interlaced. Anything else is a warning
 * and an empty map: then the range choices fall back to what the country would know without them.
 *
 * This is loaded only when an option needs it (it takes a few seconds), from EU5World::assignDiscovery. Plan 10 (terrain
 * development) may reuse it for rivers.png.
 */

namespace EU5
{
class LocationMapLoader
{
  public:
	// Reads the colours, the picture and the straits, as default.map names them (provinces = "locations.png",
	// adjacencies = "adjacencies.csv", wrap_x = yes).
	void loadLocationMap(const commonItems::ModFilesystem& modFS, const std::string& imageFileName, const std::string& adjacenciesFileName, bool wrapX);

	// The pieces, for testing. Colours go first: the picture is matched against them when it is done.
	void loadColors(std::istream& theStream);								  // "name = rrggbb" lines
	bool loadImage(std::istream& theStream, bool wrapX);					  // a PNG; false if it can't be read
	void loadAdjacencies(std::istream& theStream);						  // adjacencies.csv
	void loadNeighbourPair(const std::string& first, const std::string& second); // a neighbour both ways

	[[nodiscard]] const auto& getNeighbours() const { return neighbours; } // location -> the locations that touch it
	[[nodiscard]] const auto& getColors() const { return colorNames; }		// 0xRRGGBB -> location

  private:
	void nameTouches();

	std::unordered_map<uint32_t, std::string> colorNames;
	std::unordered_set<uint64_t> touchingColors; // both colours of a touching pair, the smaller in the high bits
	std::map<std::string, std::set<std::string>> neighbours;
};
} // namespace EU5

#endif // EU5_LOCATION_MAP_LOADER_H
