#ifndef EU5_LOCATION_MANAGER_H
#define EU5_LOCATION_MANAGER_H
#include "BuildingMapper/BuildingMapper.h"
#include "BuildingTypeLoader/BuildingTypeLoader.h"
#include "Configuration.h"
#include "CultureManager/EU5CultureManager.h"
#include "DefaultMapParser/DefaultMapParser.h"
#include "DevWeightsMapper/DevWeightsMapper.h"
#include "DevelopmentManager/DevelopmentManager.h"
#include "EU5Location.h"
#include "LocationRankMapper/LocationRankMapper.h"
#include "MegalopolisMapper/MegalopolisMapper.h"
#include "LocationTemplateLoader/LocationTemplateLoader.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "RegionManager/RegionManager.h"
#include "VanillaSetupLoader/VanillaBlock.h"
#include <map>
#include <memory>
#include <set>
#include <string>

/* CK3's baronies become EU5's locations. Every barony a realm holds votes for the locations its province maps onto; the realm with
 * the most votes there takes the location, and so does the county that cast them, for culture and faith. Then the location gets
 * vanilla's people in CK3's culture and faith, a rank from what was built in the barony, buildings and development.
 *
 * What CK3's map doesn't reach we never touch: vanilla keeps it.
 */

namespace CK3
{
class Province;
class Title;
} // namespace CK3

namespace EU5
{
class Country;

struct HeldLocation
{
	std::string county; // the CK3 county that took it
	std::string owner;  // the tag that owns it
};

struct TownCandidate
{
	std::string location;
	int wantedRank = 0; // 0 rural, 1 town, 2 city: what the location rank mappings make of its best barony
	int buildings = 0;  // of its best barony
	bool capital = false;
	int prosperity = 0;		// of its CK3 county, 0-100
	double development = 0; // as importDevelopment weighs it
};

// Fork (plan 5, megalopolises): a country's capital, as the megalopolis choices see it. Keyed by the capital's location.
struct CapitalSeat
{
	std::string tag;
	bool independent = false; // no CK3 liege and no suzerain: EU5 lets only a country that isn't a subject raise a megalopolis
	std::string rank;			  // rank_county ... rank_empire
	int locations = 0;		  // its converted locations
};

// Fork (plan 5): one converted location, as LocationManager::pickMegalopolises weighs it.
struct MegalopolisCandidate
{
	std::string location;
	std::string rank;						 // what importTowns made of it: "", town or city
	bool vanillaMegalopolis = false;	 // vanilla's 1337 setup has it as a megalopolis
	bool independentCapital = false;	 // the capital of an independent country
	bool empireCapital = false;		 // ... of empire rank
	int countryLocations = 0;			 // that country's converted locations (0 if it isn't a capital)
	double development = 0.0;			 // what the town ranks looked at (development_thresholds)
};

class LocationManager
{
  public:
	void assignLocations(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const mappers::ProvinceMapper& provinceMapper,
		 const RegionManager& regionManager,
		 const DefaultMapParser& defaultMap);
	// With keepVanillaPeoples, the pops keep vanilla's cultures and religions; otherwise CK3's counties decide.
	void importPops(const std::map<std::string, VanillaBlock>& vanillaPops,
		 CultureManager& cultureManager,
		 const RegionManager& regionManager,
		 bool keepVanillaPeoples = false);
	void importTowns(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
		 const mappers::LocationRankMapper& locationRankMapper,
		 const mappers::DevWeightsMapper& devWeightsMapper,
		 const std::set<std::string>& capitals,
		 Configuration::TOWNRANKS townRanks = Configuration::TOWNRANKS::Rules);
	// Fork (plan 5, megalopolises 2-6). After importTowns, before importBuildings (so that buildings are checked against the new rank)
	// and fillEmptyTowns: picks the megalopolises (pickMegalopolises) and raises them. A vanilla megalopolis keeps vanilla's town
	// setup (greek_city_port for Constantinople...); any other keeps the look importTowns gave it. Choice 3 may raise villages and
	// towns, adding up to vanilla's count to EU5's city quota; the others only raise cities. megalopolisMapper (megalopolis.txt)
	// is read by choice 5 only. capitals: capital location -> its country (from EU5World, which knows the CK3 lieges).
	void raiseMegalopolises(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
		 const std::map<std::string, CapitalSeat>& capitals,
		 const mappers::DevWeightsMapper& devWeightsMapper,
		 Configuration::MEGALOPOLIS megalopolises,
		 const mappers::MegalopolisMapper& megalopolisMapper);
	// Fork (plan 1, population and pop_types). These run at the end of convertLocations, once ranks and development are known
	// (EU5World::resizePopulation). Country culture and religion were picked earlier, on vanilla's sizes.
	// population 2-5: a converted location vanilla left without people gets share x the mean pops of the peopled locations
	// of its EU5 province (else its area), converted or not, as they stand after the conversion: same types, cultures and religions. Returns how many were filled.
	int fillEmptyLocations(const RegionManager& regionManager, double share);
	// location -> the sum of its pops' sizes (thousands), for every converted location with pops.
	[[nodiscard]] std::map<std::string, double> getPopSizes() const;
	// Every pop of a listed location is scaled alike to reach the new size.
	void resizePops(const std::map<std::string, double>& sizes);
	// pop_types 2-3: a converted location whose rank differs from vanilla's (a vanilla village made a town, say) takes the type
	// mix of vanilla's locations of its new rank in its region (else super-region, else the world), from vanilla's 1337 pops.
	// Each culture and religion keeps its share of the people. Returns how many locations were remixed.
	int mixPopTypes(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
		 const std::map<std::string, VanillaBlock>& vanillaPops,
		 const RegionManager& regionManager);
	// A country gets cores on its title's de jure land that others hold: where the county that took the location is de jure its.
	void assignDeJureCores(const std::map<std::string, std::shared_ptr<Country>>& countries) const;
	void importBuildings(const mappers::BuildingMapper& buildingMapper,
		 const BuildingTypeLoader& buildingTypes,
		 const LocationTemplateLoader& locationTemplates,
		 const DefaultMapParser& defaultMap);
	// After importBuildings: a town or city with neither buildings nor a town setup gets the look of vanilla's nearest town. EU5
	// won't have an empty town.
	void fillEmptyTowns(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
		 const RegionManager& regionManager,
		 const DefaultMapParser& defaultMap);
	void importDevelopment(const mappers::DevWeightsMapper& devWeightsMapper, DevelopmentManager& developmentManager, const RegionManager& regionManager);
	// How developed CK3 left the location: its baronies' holdings, sizes and buildings, and its county's prosperity.
	// Fork: with development_inputs set (setDevelopmentInputs), the ticked inputs use their curves.
	[[nodiscard]] double weighDevelopment(const std::string& location, const mappers::DevWeightsMapper& devWeightsMapper) const;

	// Fork (plan 10, development_inputs). Call before importTowns. With "empty_baronies" this also measures every county's holding
	// baronies (countyHoldingMeans): each barony with a holding once, however many locations it covers.
	void setDevelopmentInputs(const mappers::DevInputs& inputs, const mappers::DevWeightsMapper& devWeightsMapper);
	// Fork (plan 10, terrain_development, development_balance, development_thresholds): what importDevelopment writes for a location
	// (written: its geographic development, region + area + province + location terms), and what importTowns, the holy cities and
	// the Mandate look at (thresholds, kept with Location::setDevelopment). A location in neither map keeps weighDevelopment's value
	// for both, as before. Call before importTowns.
	void setDevelopmentOverrides(const std::map<std::string, double>& written, const std::map<std::string, double>& thresholds)
	{
		writtenDevelopments = written;
		thresholdDevelopments = thresholds;
	}
	[[nodiscard]] const auto& getSourceProvinces() const { return sourceProvinces; } // location -> its CK3 baronies
	// Fork (plan 8, uncolonize): the converted locations EU5World::uncolonize left without an owner. importTowns makes no town of
	// them (they still count toward vanilla's quota of towns and cities), assignDeJureCores claims none of them. Call before both.
	void setUncolonized(const std::set<std::string>& names) { uncolonized = names; }
	[[nodiscard]] const auto& getUncolonized() const { return uncolonized; }

	[[nodiscard]] const auto& getLocations() const { return locations; }
	[[nodiscard]] std::set<std::string> getLocationNames() const;
	[[nodiscard]] const auto& getSourceCounties() const { return sourceCounties; }
	[[nodiscard]] std::shared_ptr<CK3::Title> getSourceCounty(const std::string& location) const;
	[[nodiscard]] int getProsperity(const std::string& location) const; // its CK3 county's, 0 if it has none

	// The most votes win; a tie goes to the alphabetically first, so that two runs give the same map.
	[[nodiscard]] static std::optional<std::string> pickWinner(const std::map<std::string, int>& votes);
	// Vanilla's people, every last one of them, but in CK3's culture and faith where we know those.
	[[nodiscard]] static std::vector<Pop> convertPops(const VanillaBlock& vanillaPops, const std::string& culture, const std::string& religion);
	// The best candidates take the cities, then the towns, as far as the quotas go. A would-be city past the quota still makes a town.
	[[nodiscard]] static std::map<std::string, std::string> allotRanks(std::vector<TownCandidate> candidates, int cities, int towns);
	// The same quotas, filled by development: the most developed who want a city take the cities; then capitals, and the most
	// developed of the rest who want a town or a city, take the towns. Being a capital makes a town, not a city.
	[[nodiscard]] static std::map<std::string, std::string> allotRanksByDevelopment(std::vector<TownCandidate> candidates, int cities, int towns);
	// Fork (plan 5): which candidates become megalopolises, sorted. 2: vanilla's, if a city and an independent capital. 3: vanilla's,
	// all of them. 4: the most developed independent city capitals, as many as vanilla's among the candidates. 5: independent city
	// capitals with min_development and min_locations, the most developed first, up to max_count. 6: independent city capitals of
	// empire rank. Ties in development go to the alphabetically first. 1: nobody.
	[[nodiscard]] static std::vector<std::string> pickMegalopolises(std::vector<MegalopolisCandidate> candidates,
		 Configuration::MEGALOPOLIS megalopolises,
		 const mappers::MegalopolisMapper& megalopolisMapper);
	// Fork (plan 1): pops with each culture-and-religion group's people spread over the types by shares (type -> share, summing
	// to 1). Pops smaller than 0.001 (one person) are dropped.
	[[nodiscard]] static std::vector<Pop> applyTypeMix(const std::vector<Pop>& pops, const std::map<std::string, double>& shares);
	// "", rural_settlement -> village; the rest as they are.
	[[nodiscard]] static std::string rankName(const std::string& rank);
	// Each EU5 building CK3 built here, with the highest CK3 level behind it. One-of-a-kind buildings beat any level.
	[[nodiscard]] static std::map<std::string, int> tallyBuildings(const std::vector<std::shared_ptr<CK3::Province>>& provinces,
		 const mappers::BuildingMapper& buildingMapper);
	// What CK3 built the highest, as many as we allow.
	[[nodiscard]] static std::vector<std::string> pickBuildings(const std::map<std::string, int>& built, size_t maxBuildings);
	// The held locations whose county is de jure the tag's, and that the tag doesn't own itself.
	[[nodiscard]] static std::set<std::string> pickDeJureCores(const std::string& tag,
		 const std::map<std::string, std::shared_ptr<CK3::Title>>& deJureCounties,
		 const std::map<std::string, HeldLocation>& heldLocations);
	// The town setup most vanilla towns around the location have. We look in its province, then its area, region and super-region:
	// first among towns of its rank (those on the coast or inland like it before the others), then among towns of any rank. An inland
	// location takes a setup that only ports have (one with a wharf) when it finds nothing else.
	// vanillaTowns: location -> its rank and town setup.
	[[nodiscard]] static std::optional<std::string> pickTownSetup(const std::string& location,
		 const std::string& rank,
		 const std::map<std::string, std::pair<std::string, std::string>>& vanillaTowns,
		 const RegionManager& regionManager,
		 const DefaultMapParser& defaultMap);
	[[nodiscard]] static std::set<std::string> getGeography(const std::string& location, const RegionManager& regionManager);
	// 0 rural, 1 town, 2 city, for vanilla's ranks and the location rank mappings' alike.
	[[nodiscard]] static int getRankOrder(const std::optional<std::string>& rank);
	// How far a vanilla town is: 0 in the location's province, 1 in its area, 2 in its region, 3 in its super-region. Nothing if farther.
	[[nodiscard]] static std::optional<int> getDistance(const std::string& location, const std::string& town, const RegionManager& regionManager);

  private:
	std::map<std::string, std::shared_ptr<Location>> locations;
	std::map<std::string, std::shared_ptr<CK3::Title>> sourceCounties;						// location -> the county that took it
	std::map<std::string, std::vector<std::shared_ptr<CK3::Province>>> sourceProvinces; // location -> baronies of its owner there

	// Fork (plan 10).
	mappers::DevInputs devInputs;								  // development_inputs; none ticked: today's formula
	std::map<std::string, double> countyHoldingMeans;	  // CK3 county -> mean development of its baronies with a holding
	std::map<std::string, double> writtenDevelopments;	  // location -> geographic development importDevelopment writes
	std::map<std::string, double> thresholdDevelopments; // location -> development town ranks and holy cities look at

	// Fork (plan 8): locations with no owner after uncolonize; empty with uncolonize = 1, so nothing changes then.
	std::set<std::string> uncolonized;
};
} // namespace EU5

#endif // EU5_LOCATION_MANAGER_H
