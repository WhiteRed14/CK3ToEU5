#ifndef EU5_DEFAULT_MAP_PARSER_H
#define EU5_DEFAULT_MAP_PARSER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <map>
#include <set>

/* in_game/map_data/default.map tells us which locations are water, which are impassable and which can never be owned, by name.
 * It also names the ports file (ports.csv), which lists every land location that has a port and the sea zone it opens to.
 * That's our "coastal".
 */

namespace EU5
{
class DefaultMapParser: commonItems::parser
{
  public:
	DefaultMapParser() = default;

	void loadDefaultMap(const commonItems::ModFilesystem& modFS);
	void loadDefaultMap(std::istream& theStream);
	void loadPorts(std::istream& theStream);

	[[nodiscard]] const auto& getSeas() const { return seas; }
	[[nodiscard]] const auto& getLakes() const { return lakes; }
	[[nodiscard]] const auto& getImpassables() const { return impassables; }
	[[nodiscard]] const auto& getNonOwnables() const { return nonOwnables; }
	[[nodiscard]] const auto& getPorts() const { return ports; }
	[[nodiscard]] const auto& getPortsFileName() const { return portsFileName; }
	// Fork (discoveredBy range choices): the picture of the locations, the list of straits, and whether the map wraps around
	// east to west. LocationMapLoader reads them; nothing else does.
	[[nodiscard]] const auto& getLocationsImageFileName() const { return locationsImageFileName; }
	[[nodiscard]] const auto& getAdjacenciesFileName() const { return adjacenciesFileName; }
	[[nodiscard]] const auto& getRiversFileName() const { return riversFileName; } // fork (plan 10): terrain_development = 3
	[[nodiscard]] auto wrapsX() const { return wrapX; }

	[[nodiscard]] bool isSea(const std::string& location) const { return seas.contains(location); }
	[[nodiscard]] bool isLake(const std::string& location) const { return lakes.contains(location); }
	[[nodiscard]] bool isImpassable(const std::string& location) const { return impassables.contains(location); }
	[[nodiscard]] bool isNonOwnable(const std::string& location) const { return nonOwnables.contains(location); }
	[[nodiscard]] bool isCoastal(const std::string& location) const { return ports.contains(location); }

  private:
	void registerKeys();

	std::set<std::string> seas;
	std::set<std::string> lakes;
	std::set<std::string> impassables;						 // impassable_mountains, which are mostly not mountains but wastelands of all kinds.
	std::set<std::string> nonOwnables;						 // non_ownable, desert corridors and trails and such.
	std::map<std::string, std::set<std::string>> ports; // land location -> sea zones it has ports to

	std::string portsFileName = "ports.csv";
	std::string locationsImageFileName = "locations.png"; // provinces = "locations.png"
	std::string adjacenciesFileName = "adjacencies.csv";	// adjacencies = "adjacencies.csv"
	std::string riversFileName = "rivers.png";				// rivers = "rivers.png"
	bool wrapX = false;												// wrap_x = yes
};
} // namespace EU5

#endif // EU5_DEFAULT_MAP_PARSER_H
