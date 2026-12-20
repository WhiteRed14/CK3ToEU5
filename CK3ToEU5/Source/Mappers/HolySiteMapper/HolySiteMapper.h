#ifndef HOLY_SITE_MAPPER_H
#define HOLY_SITE_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

/* HolySiteMapper reads holy_sites.txt: how CK3's holy sites become EU5's.
 *
 * - importance: what a holy site is worth (EU5's 1-5) for a religion: more if the religion's faith holds it eminent in CK3, more
 *   again for the relics enshrined there.
 * - holy_city: which holy sites also become "city" holy sites (the launcher's holy_site_cities option picks which kinds count).
 * - link: the EU5 holy site type a religion gets at a CK3 holy site. First match wins; a link matches when each of its kinds of
 *   conditions it has matches one of its values: ck3 (CK3 holy site types, * is a wildcard), religion (EU5 religions; a religion
 *   CK3 made matches as the EU5 religion it looks like, too), group (EU5 religion groups). Nothing matches: the default type.
 * - shared: religions of different types that share a holy site all take one type (Orthodox and Miaphysite: an episcopal see).
 * - location: the EU5 location of a CK3 holy site or building, where the barony's own isn't it (the Vatican is Rome's, not
 *   Bracciano's).
 * - building: a CK3 building (a grand cathedral, a famous mosque or temple) that makes a lesser holy site of the faith of the county
 *   it stands in, if that faith's religion is of one of its groups (any, if none are listed). "everywhere" marks buildings many
 *   counties have (the top temple holding), taken only with the launcher's widest holy_site_buildings choice.
 * - building_name: what a building's holy site is called if the building has no name of its own (a grand cathedral is no one
 *   building): by its EU5 type, or the one with no types for the rest.
 */

namespace mappers
{
struct HolySiteTypeLink
{
	std::string eu5Type;
	std::vector<std::string> ck3Sites; // patterns
	std::set<std::string> religions;
	std::set<std::string> groups;
};

struct SharedHolySiteType
{
	std::string eu5Type;
	std::set<std::string> types;
};

struct HolySiteBuilding
{
	std::string ck3Building;
	int importance = 1;
	std::set<std::string> groups; // EU5 religion groups whose holy site it may be; empty for all
	std::string eu5Type;				// empty: the type links decide
	bool named = false;				// called what CK3 calls the building
	bool everywhere = false;
};

struct HolySiteBuildingName
{
	std::set<std::string> types; // empty: for all other types
	std::map<std::string, std::string> names; // language -> name, with $LOCATION$
};

class HolySiteMapper: commonItems::parser
{
  public:
	HolySiteMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	// 1-5. Relic bonuses add up, as each threshold is passed.
	[[nodiscard]] int getImportance(bool eminent, int relicRarity) const;
	// lookalike: for a religion CK3 made, the EU5 religion it looks like. Empty for EU5's own.
	[[nodiscard]] std::string getType(const std::string& ck3Site,
		 const std::string& religion,
		 const std::string& lookalike,
		 const std::string& group) const;
	// religion -> type, for all the religions of one holy site. Where several of a shared rule's types meet, they become its type.
	void applySharedTypes(std::map<std::string, std::string>& religionTypes) const;
	[[nodiscard]] std::optional<std::string> getLocation(const std::string& ck3Site) const;

	[[nodiscard]] const auto& getCityRanks() const { return cityRanks; }
	[[nodiscard]] auto getEminentCityDevelopment() const { return eminentCityDevelopment; }
	[[nodiscard]] auto getHolySiteCityDevelopment() const { return holySiteCityDevelopment; }
	[[nodiscard]] const auto& getCityNames() const { return cityNames; } // language -> name, with $LOCATION$ for the location
	[[nodiscard]] auto keepsGods() const { return keepGods; }
	[[nodiscard]] const auto& getLinks() const { return links; }
	[[nodiscard]] std::optional<HolySiteBuilding> getBuilding(const std::string& ck3Building) const;
	[[nodiscard]] const auto& getBuildings() const { return buildings; }
	// language -> name with $LOCATION$, for a building's holy site of this type. Empty if no building_name fits.
	[[nodiscard]] std::map<std::string, std::string> getBuildingName(const std::string& eu5Type) const;

	[[nodiscard]] static bool matchesPattern(const std::string& text, const std::string& pattern); // * matches anything, even nothing

  private:
	void registerKeys();

	int holySiteImportance = 2;
	int eminentImportance = 3;
	std::vector<std::pair<int, int>> relicBonuses; // rarity -> what it adds
	std::set<std::string> cityRanks;
	double eminentCityDevelopment = 45;
	double holySiteCityDevelopment = 50;
	std::map<std::string, std::string> cityNames;
	bool keepGods = true;
	std::vector<HolySiteTypeLink> links;
	std::vector<SharedHolySiteType> sharedTypes;
	std::string defaultType = "temple";
	std::map<std::string, std::string> locations; // CK3 holy site type -> EU5 location
	std::map<std::string, HolySiteBuilding> buildings;
	std::vector<HolySiteBuildingName> buildingNames;
};
} // namespace mappers

#endif // HOLY_SITE_MAPPER_H
