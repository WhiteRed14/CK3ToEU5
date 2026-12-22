#ifndef EU5_VANILLA_SETUP_LOADER_H
#define EU5_VANILLA_SETUP_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include "RegionManager/RegionManager.h"
#include "VanillaBlock.h"
#include "VanillaCountry.h"
#include <map>
#include <optional>
#include <set>
#include <vector>

/* EU5 starts the world from main_menu/setup/1337, one file per topic. CK3's map covers the Old World; the Americas, much of Africa,
 * Siberia and Oceania it does not. There, vanilla stays as it is, so we load the vanilla setup, cut out every location CK3 takes
 * over, and write back what's left together with what we converted.
 *
 * Files that only talk about locations (markets, roads, institutions, diseases...) we don't load at all: our setup includes
 * them as they are. Files that talk about countries and characters we load here, so we can drop what belongs to countries that
 * are gone.
 */

namespace EU5
{
class VanillaSetupLoader: commonItems::parser
{
  public:
	VanillaSetupLoader() = default;

	void loadVanillaSetup(const commonItems::ModFilesystem& modFS, const std::string& setupFolder = "main_menu/setup/1337");

	// for testing
	void loadCountries(std::istream& theStream);
	void loadCharacters(std::istream& theStream);
	void loadPops(std::istream& theStream);
	void loadCitiesAndBuildings(std::istream& theStream);
	void loadDiplomacy(std::istream& theStream);
	void loadInternationalOrganizations(std::istream& theStream);
	void loadColonies(std::istream& theStream);
	void loadArmies(std::istream& theStream);
	void loadReligiousBuildings(std::istream& theStream);
	void loadDevelopment(std::istream& theStream);
	void loadArt(std::istream& theStream);
	void loadWars(std::istream& theStream);
	void loadOpinions(std::istream& theStream);
	void loadRivals(std::istream& theStream);
	void loadAreaPreferences(std::istream& theStream);
	void loadAIPersonalities(std::istream& theStream);

	[[nodiscard]] const auto& getCountries() const { return countries; }
	[[nodiscard]] auto& getCountries() { return countries; }
	[[nodiscard]] const auto& getAbsentCountries() const { return absentCountries; }			// Lost all their land to CK3. Tag -> what is left.
	[[nodiscard]] const auto& getCharacters() const { return characters; }						// in file order, parents before children
	[[nodiscard]] const auto& getPops() const { return pops; }										// location -> define_pop block
	[[nodiscard]] const auto& getLocationSetups() const { return locationSetups; }			// location -> rank, town_setup, prosperity
	[[nodiscard]] const auto& getBuildings() const { return buildings; }							// building type -> { tag level location }
	[[nodiscard]] const auto& getReligiousBuildings() const { return religiousBuildings; } // building_manager: seats of cardinals and such
	[[nodiscard]] const auto& getDiplomacy() const { return diplomacy; }							// dependency/opinion/rival... -> { first second ... }
	[[nodiscard]] const auto& getInternationalOrganizations() const { return internationalOrganizations; }
	// The first vanilla organization of that type (hre, catholic_church...), as vanilla has it, whether or not filterSetup kept it.
	[[nodiscard]] std::optional<VanillaBlock> getOrganizationSetup(const std::string& type) const;
	[[nodiscard]] const auto& getColonies() const { return colonies; }		 // province -> { tag category reason }
	[[nodiscard]] const auto& getArmies() const { return armies; }				 // army/levy/navy -> { country location ... }
	[[nodiscard]] const auto& getDevelopment() const { return development; } // the development = { ... } formula
	[[nodiscard]] const auto& getReligions() const { return religions; }		 // religion -> { timed_modifier saint ... }
	[[nodiscard]] const auto& getArt() const { return art; }						 // painting/regalia... -> { location artist ... }
	[[nodiscard]] const auto& getWars() const { return wars; }
	[[nodiscard]] const auto& getOpinions() const { return opinions; }
	[[nodiscard]] const auto& getRivals() const { return rivals; }
	[[nodiscard]] const auto& getAreaPreferences() const { return areaPreferences; } // tag -> { area_preferences = { ... } }
	[[nodiscard]] const auto& getAIPersonalities() const { return aiPersonalities; } // tag -> { ai_personality = ... }

	// Before filterSetup. A vanilla country CK3 took most of, or whose tag a CK3 realm takes, leaves what it held beyond CK3's map to the
	// CK3 country that took the most of it, along with its buildings there. Otherwise the edges of CK3's map are left with crumbs of
	// vanilla countries, or no owner at all. Each remnant location goes by its area, though: where CK3 countries hold part of the area
	// and the heir doesn't, the one holding the most of it takes it. Vanilla's Yuan reaches past the Amur; a CK3 China shouldn't, over
	// the heads of whoever holds the river in CK3. convertedOwners: location -> the tag of the CK3 country holding it.
	// Returns heir -> locations.
	std::map<std::string, std::set<std::string>> inheritRemnants(const std::map<std::string, std::string>& convertedOwners,
		 const std::set<std::string>& reservedTags,
		 const RegionManager& regionManager);
	// Whose the remnant of tag is, if anyone's. ownedLocations: everything it owned, CK3's part included.
	[[nodiscard]] static std::optional<std::string> pickHeir(const std::string& tag,
		 const std::set<std::string>& ownedLocations,
		 const std::map<std::string, std::string>& convertedOwners,
		 bool tagTaken);

	// Cuts out every location CK3 took over and every country that is gone with them, or whose tag we reuse for a CK3 realm. Then
	// everything that talks about those countries: their characters, buildings, relations, organizations, armies. What is left is
	// vanilla as it stands outside CK3's map. Returns the tags that survived.
	// Fork (plan 2, banks_hansa and japanese_clans): keptBuildingTags are building countries that stay although CK3 took their capital,
	// with that capital; their buildings in CK3's land EU5World places itself. Empty by default, so nothing changes then.
	std::set<std::string> filterSetup(const std::set<std::string>& convertedLocations,
		 const std::set<std::string>& reservedTags,
		 const std::set<std::string>& keptBuildingTags = {});

  private:
	// The steps of filterSetup, in this order.
	[[nodiscard]] std::set<std::string> filterCountries(const std::set<std::string>& convertedLocations,
		 const std::set<std::string>& reservedTags,
		 const std::set<std::string>& keptBuildingTags);
	void filterLocations(const std::set<std::string>& convertedLocations);
	void filterPossessions(const std::set<std::string>& keptTags, const std::set<std::string>& convertedLocations);
	void filterDiplomacy(const std::set<std::string>& keptTags);
	void filterCharacters(const std::set<std::string>& keptTags);
	// A block with no location, or with one CK3 didn't take.
	[[nodiscard]] static bool isOutsideCK3(const VanillaBlock& block, const std::set<std::string>& convertedLocations);
	// Its country (under tagKey) is kept, and it is outside CK3.
	[[nodiscard]] static bool belongsToKept(const VanillaBlock& block,
		 const std::string& tagKey,
		 const std::set<std::string>& keptTags,
		 const std::set<std::string>& convertedLocations);
	[[nodiscard]] static bool bothSidesKept(const VanillaBlock& relation, const std::set<std::string>& keptTags);

	// manager = { entry = { ... } entry = { ... } } - most setup files look like this, under different names. Whoever loads one
	// tells entryParser what to do with an entry first.
	void parseManager(std::istream& theStream, const std::string& managerKey);
	// countries = { countries = { SWE = { ... } } }. Yes, twice.
	void parseCountries(std::istream& theStream);
	void parseSetup(std::istream& theStream);
	[[nodiscard]] static std::optional<VanillaBlock> readBlock(const std::string& what, const std::string& key, std::istream& theStream);

	void loadFile(const commonItems::ModFilesystem& modFS,
		 const std::string& setupFolder,
		 const std::string& fileName,
		 void (VanillaSetupLoader::*loader)(std::istream&));

	parser countriesParser;
	parser entryParser;
	parser buildingParser; // for the files that have a building_manager next to another one

	std::map<std::string, VanillaCountry> countries;
	std::set<std::string> bequeathedTags; // Those that left their remnants to a CK3 country. They had land, and are gone.
	std::set<std::string> heirTags;		  // The CK3 countries that inherited them, and with them vanilla's buildings there.
	std::map<std::string, VanillaCountry> absentCountries;
	std::vector<std::pair<std::string, VanillaBlock>> characters;
	std::map<std::string, VanillaBlock> pops;
	std::map<std::string, VanillaBlock> locationSetups;
	std::vector<std::pair<std::string, VanillaBlock>> buildings;
	std::vector<std::pair<std::string, VanillaBlock>> religiousBuildings;
	std::vector<std::pair<std::string, VanillaBlock>> diplomacy;
	std::vector<VanillaBlock> internationalOrganizations;
	std::map<std::string, VanillaBlock> organizationSetups; // type -> the first vanilla organization of it, untouched by filterSetup.
	std::vector<std::pair<std::string, VanillaBlock>> colonies;
	std::vector<std::pair<std::string, VanillaBlock>> armies;
	VanillaBlock development;
	std::vector<std::pair<std::string, VanillaBlock>> religions;
	std::vector<std::pair<std::string, VanillaBlock>> art;
	std::vector<std::pair<std::string, VanillaBlock>> wars;
	std::vector<std::pair<std::string, VanillaBlock>> opinions;
	std::vector<std::pair<std::string, VanillaBlock>> rivals;
	std::map<std::string, VanillaBlock> areaPreferences;
	std::map<std::string, VanillaBlock> aiPersonalities;
};
} // namespace EU5

#endif // EU5_VANILLA_SETUP_LOADER_H
