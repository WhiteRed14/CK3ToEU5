#ifndef EU5_BUILDING_COUNTRIES_H
#define EU5_BUILDING_COUNTRIES_H
#include "Configuration.h"
#include <map>
#include <set>
#include <string>
#include <vector>

/* Fork (plan 2, launcher options banks_hansa, banks_hansa_sites and japanese_clans): the pure choices behind
 * EU5World::convertBuildingCountries. Building countries (the Hansa, the banks, the Japanese clans) own buildings in other countries'
 * locations; these functions decide where those buildings stand in the converted land.
 *
 * A Site is a converted location as the placement sees it: its EU5 area, CK3's weighed development, whether it is a town or city
 * (EU5's foreign buildings are for towns and cities, though vanilla puts many clan buildings in villages), and whether it fits the
 * choice (from CK3: the region and the owner's religion group).
 */

namespace EU5::BuildingCountries
{
struct PlacedBuilding
{
	std::string type;
	int level = 1;
	std::string tag;
	std::string location;
	bool operator==(const PlacedBuilding& rhs) const = default;
};

struct Site
{
	std::string name;
	std::string area;
	double development = 0.0;
	bool town = false; // town, city or megalopolis
	bool fits = true;
};

// banks_hansa = 2: vanilla's buildings in converted land, as banks_hansa_sites says. AllVanilla keeps them all; TownsOnly drops those
// whose site is no town; NearestTown moves those to the most developed town of the site's area that holds no building of that type
// yet (the ones that stay come first), and drops them if there is none. A building whose site isn't in sites stays as it is.
[[nodiscard]] std::vector<PlacedBuilding> placeVanillaBuildings(const std::vector<PlacedBuilding>& buildings,
	 Configuration::BANKSHANSASITES choice,
	 const std::map<std::string, Site>& sites);

// The most developed fitting towns (ties by name), up to count, leaving out the excluded locations.
[[nodiscard]] std::vector<std::string> pickSites(const std::vector<Site>& sites, size_t count, const std::set<std::string>& excluded);

// banks_hansa = 3: a tag's vanilla buildings spread over sites in order: per building type, the biggest level at the first site, the
// next at the second... A type with more buildings than sites loses the smallest.
[[nodiscard]] std::vector<PlacedBuilding> spreadBuildings(const std::string& tag,
	 const std::vector<PlacedBuilding>& vanillaBuildings,
	 const std::vector<std::string>& orderedSites);

// A building country's capital: the old one if it is a town (or unknown to sites), else the most developed town among locations,
// else the old one.
[[nodiscard]] std::string pickCapital(const std::string& capital, const std::vector<std::string>& locations, const std::map<std::string, Site>& sites);

// japanese_clans = 3: a yakata at the seat, then shoen and then yamashiro at the clan's other locations, most developed first (ties
// by name), up to shoen and yamashiro of each, each location one building.
[[nodiscard]] std::vector<PlacedBuilding> planClanBuildings(const std::string& tag, const std::string& seat, std::vector<Site> locations, int shoen, int yamashiro);
} // namespace EU5::BuildingCountries

#endif // EU5_BUILDING_COUNTRIES_H
