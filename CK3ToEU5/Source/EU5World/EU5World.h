#ifndef EU5_WORLD_H
#define EU5_WORLD_H
#include "AgeLoader/AgeLoader.h"
#include "ArmyManager/ArmyManager.h"
#include "ArtManager/ArtManager.h"
#include "BuildingTypeLoader/BuildingTypeLoader.h"
#include "CK3World/World.h"
#include "CharacterManager/CharacterManager.h"
#include "CharacterManager/EU5Character.h"
#include "CoatOfArmsManager/CoatOfArmsManager.h"
#include "Configuration.h"
#include "CountryManager/CountryManager.h"
#include "CountryManager/EU5Country.h"
#include "CountrySetupLoader/CountrySetupLoader.h"
#include "CountryTemplateMapper/CountryTemplateMapper.h"
#include "CultureManager/EU5CultureManager.h"
#include "Date.h"
#include "DefaultMapParser/DefaultMapParser.h"
#include "DevelopmentManager/DevelopmentManager.h"
#include "DiplomacyManager/DiplomacyManager.h"
#include "DiplomacyManager/EU5Agreement.h"
#include "DiscoveryManager/DiscoveryManager.h"
#include "EU5CultureLoader/CultureLoader.h"
#include "EU5LocalizationLoader/EU5LocalizationLoader.h"
#include "EU5NamedColorLoader/NamedColorLoader.h"
#include "EU5ReligionLoader/ReligionLoader.h"
#include "HeirSelectionLoader/HeirSelectionLoader.h"
#include "HolySiteLoader/HolySiteLoader.h"
#include "HolySiteManager/HolySiteManager.h"
#include "LocationManager/EU5Location.h"
#include "LocationManager/LocationManager.h"
#include "LocationMapLoader/LocationMapLoader.h"
#include "LocationTemplateLoader/LocationTemplateLoader.h"
#include "ModLoader/ModFilesystem.h"
#include "RegionManager/RegionManager.h"
#include "SetupTemplateLoader/SetupTemplateLoader.h"
#include "StartDateMapper/StartDateMapper.h"
#include "VanillaSetupLoader/VanillaSetupLoader.h"

/* The EU5 side. We load what EU5 has (map, cultures, religions, tags, the vanilla 1337 setup), then build countries, locations,
 * characters and relations from the CK3 world on top of it. What CK3's map doesn't cover stays vanilla.
 */

namespace EU5
{
class World
{
  public:
	World(const Configuration& configuration, const CK3::World& sourceWorld);

	[[nodiscard]] const auto& getStartDate() const { return startDate; }
	[[nodiscard]] const auto& getPlayerTag() const { return playerTag; }
	[[nodiscard]] const auto& getCurrentAge() const { return currentAge; }
	[[nodiscard]] const auto& getCountries() const { return countries; }
	[[nodiscard]] const auto& getLocations() const { return locations; }
	[[nodiscard]] const auto& getCharacters() const { return characters; }
	[[nodiscard]] const auto& getDynasties() const { return dynasties; }
	[[nodiscard]] const auto& getAgreements() const { return agreements; }
	[[nodiscard]] const auto& getArmies() const { return armyManager.getArmies(); }
	[[nodiscard]] const auto& getInternationalOrganizations() const { return internationalOrganizations; }
	[[nodiscard]] const auto& getWars() const { return wars; }
	[[nodiscard]] const auto& getTruces() const { return truces; }
	[[nodiscard]] const auto& getOpinions() const { return opinions; }
	[[nodiscard]] const auto& getRivalries() const { return rivalries; }
	[[nodiscard]] const auto& getWorksOfArt() const { return worksOfArt; }
	[[nodiscard]] const auto& getDevelopmentManager() const { return developmentManager; }
	[[nodiscard]] const auto& getLocalizations() const { return localizations; }
	[[nodiscard]] const auto& getVanillaSetup() const { return vanillaSetup; }
	[[nodiscard]] const auto& getNewCultures() const { return cultureManager.getNewCultures(); }
	[[nodiscard]] const auto& getNewDialects() const { return cultureManager.getNewDialects(); }
	[[nodiscard]] const auto& getNewReligions() const { return cultureManager.getNewReligions(); }
	[[nodiscard]] const auto& getReligionIcons() const { return religionIcons; }
	[[nodiscard]] const auto& getLanguageBlocks() const { return cultureLoader.getLanguageBlocks(); }
	[[nodiscard]] const auto& getLanguageFiles() const { return cultureLoader.getLanguageFiles(); }
	[[nodiscard]] const auto& getCountryDefinitions() const { return countrySetupLoader.getCountrySetups(); }
	[[nodiscard]] const auto& getCoatTexturesToCopy() const { return coatOfArmsManager.getTexturesToCopy(); }
	[[nodiscard]] const auto& getHolySites() const { return holySiteManager.getHolySites(); }
	[[nodiscard]] const auto& getChangedVanillaHolySites() const { return holySiteManager.getVanillaFiles(); }
	// Fork (plan 8, uncolonize_pops = 1): the pop countries made for the people of uncolonized land, by tag. Not in getCountries():
	// they own nothing, have no ruler or diplomacy, and are written apart (OUT::outPopCountrySetup).
	[[nodiscard]] const auto& getPopCountries() const { return popCountries; }
	// Fork (plan 2, japanese_clans = 3): the Japanese clans made from CK3's vassals, by tag. Building countries: no land, a ruler, their
	// buildings in Japan's locations; written apart (OUT::outBuildingCountrySetup).
	[[nodiscard]] const auto& getBuildingCountries() const { return buildingCountries; }

  private:
	void loadEU5Installation(const Configuration& configuration);
	void loadMappers(const CK3::World& sourceWorld, Configuration::CULTURES cultures, Configuration::TOWNRANKS townRanks);
	void setStartDate(const Configuration& configuration, const CK3::World& sourceWorld);
	void convertCK3World(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config);
	// The steps of convertCK3World, in this order.
	void convertCountries(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config);
	void convertLocations(const Configuration::ConfigBlock& config);
	void convertCharacters(const CK3::World& sourceWorld);
	void convertArt(const CK3::World& sourceWorld);
	void convertHolySites(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config);
	void convertDiplomacy(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config);
	void findPlayerTag(const CK3::World& sourceWorld);
	void importVanillaWorld(const std::set<std::string>& convertedLocations, const std::set<std::string>& reservedTags);
	void inheritVanillaRemnants(const std::set<std::string>& reservedTags);
	// Who knows what (discoveredBy). Fork: choices 3-6 also read the CK3 rulers' families from sourceWorld, the finished
	// diplomacy, and for the range choices EU5's map (LocationMapLoader) and configurables/discovery_range.txt.
	void assignDiscovery(const std::set<std::string>& convertedLocations, Configuration::DISCOVEREDBY discoveredBy, const CK3::World& sourceWorld);
	[[nodiscard]] std::vector<std::pair<std::string, std::string>> findRulerFamilies(const CK3::World& sourceWorld) const;
	// Fork (plan 6). celestial_emperor 5-7: each independent converted country's claim to the Mandate (locations in the dynastic
	// cycle's core; locations or development with its capital in China). middle_kingdom_members 2-4: what EU5's join rules ask
	// of each converted country.
	[[nodiscard]] std::map<std::string, double> measureMandateStrengths(const CK3::World& sourceWorld, Configuration::CELESTIAL celestial) const;
	[[nodiscard]] std::map<std::string, DiplomacyManager::MiddleKingdomCandidate> surveyMiddleKingdomCandidates() const;
	// Fork (plan 10): development_inputs, terrain_development, development_balance and development_thresholds. Called from
	// convertLocations once the locations and their CK3 baronies are known and before importTowns (which, like the holy cities
	// later, looks at development). For each converted location it gathers CK3's weighed value (dev_weights.txt), vanilla's
	// geographic value (14_development.txt), its EU5 province and area, its traits, port and harbour suitability
	// (location_templates.txt, ports.csv) and, for terrain choice 3, its river and lake shore (rivers.png, locations.png); then
	// balances (dev_balance.txt, DevelopmentBalance) and hands the written and threshold values to LocationManager, which
	// importDevelopment writes. With every choice at its default it does nothing at all, so the output stays as before.
	void prepareDevelopment(const Configuration::ConfigBlock& config);
	// Fork (plan 1, population, pop_types, population_factors). Called at the end of convertLocations (ranks, megalopolises and
	// development are set). With population 2-5 it fills empty converted locations from their neighbours, weighs every converted
	// location (population_weights.txt: development, rank, traits from location_templates.txt, port from ports.csv, river from
	// rivers.png), resizes the pops with EU5::PopulationBalance; with pop_types 2-3 it remixes the pop types of locations whose
	// rank changed (vanilla's 1337 pops by rank and region). Logs totals before and after.
	void resizePopulation(const Configuration::ConfigBlock& config);
	// Fork (plan 9, republics_theocracies 2-4 with its scope, ties and tick boxes): CK3's independent titles, plus the republics
	// (mayors, merchant republics) and theocracies (bishops) split off their lieges: those of county rank and up, and with 3-4 the
	// best of their baronies (configurables/republics_theocracies.txt, EU5::RepublicSplit). A split title leaves its liege and takes its
	// counties out of the realm's; a barony becomes a realm holding only its own location (LocationManager::assignLocations). Then it
	// is a free member of the Empire (in CK3's HRE), its old realm's subject, or free, as the ties say. Returns the realms to make
	// countries of; with choice 1 just CK3's independent titles.
	[[nodiscard]] std::map<std::string, std::shared_ptr<CK3::Title>> splitRepublicsTheocracies(const CK3::World& sourceWorld,
		 const Configuration::ConfigBlock& config);
	// Fork (plan 5, megalopolises): every converted country's capital, with whether it is independent (from CK3's lieges and
	// suzerains), its rank and its number of locations.
	[[nodiscard]] std::map<std::string, CapitalSeat> surveyCapitalSeats() const;
	// Fork (plan 8, uncolonize 2-5 with uncolonize_governments): takes thinly settled land away from the converted countries that
	// hold it, as vanilla leaves much of the 1337 world to pop countries and colonists. Called in convertCountries after the pops are
	// in (so their cultures were matched under the old owner) and before the countries are dressed (so capitals, cultures and
	// religions come from what they keep). Reads configurables/uncolonize.txt (governments, thresholds), each realm's CK3 holder
	// government through government_map.txt, CK3's weighed development (dev_weights.txt), the realm's CK3 capital and EU5's areas,
	// and for choice 5 the own_ lists of vanilla's 1337 countries. Picks with EU5::Uncolonize::pickUncolonized, clears the owners,
	// tells LocationManager, and drops realms left with nothing. With uncolonize = 1 it isn't called.
	void uncolonize(const Configuration::ConfigBlock& config);
	// Fork (plan 8, uncolonize_pops = 1): one pop country (type = pop) per culture and EU5 region among the uncolonized locations,
	// as vanilla has the Tavastians: a location goes to the culture most of its people belong to, and add_pops_from_locations gives
	// the country all of those locations' pops. Its religion is the one most of them follow, its template the one
	// country_template_map.txt gives a tribe there, its tag a generated one. Called at the end of convertCountries. Names come later in convertCK3World (namePopCountries).
	void makePopCountries(const mappers::CountryTemplateMapper& templateMapper, const std::map<std::string, std::string>& religionGroups);
	// Names a pop country after its culture (CK3ToEU5's new cultures, else EU5's localization, else the key), name and adjective.
	void namePopCountries();
	std::map<std::string, std::shared_ptr<Country>> popCountries; // fork (plan 8): tag -> pop country
	// Fork (plan 2, banks_hansa, banks_hansa_sites, japanese_clans): brings back vanilla's building countries that upstream drops when
	// CK3 takes their capital. Called in convertCK3World after the towns (convertLocations) and the characters, so the sites' ranks are
	// known and clan rulers can be made. Reads configurables/building_countries.txt, vanilla's 1337 setup (building countries in
	// 10_countries, their buildings in 07_cities_and_buildings, the japanese_shogunate and shinto organizations), each converted
	// location's rank, development and owner's religion, and for clans from CK3 the holders of CK3's counties and their governments.
	// banks_hansa 2 places vanilla's buildings (EU5::BuildingCountries::placeVanillaBuildings), 3 picks new sites (pickSites,
	// spreadBuildings); japanese_clans 2 keeps vanilla's clans and imperial courts, 3 makes clans of CK3's Japanese vassals
	// (planClanBuildings, CharacterManager::importRulers for their rulers). The buildings go into the locations with their tag; kept
	// vanilla tags into keptBuildingTags for filterSetup; the shogunate and shinto into japaneseOrganizations. With both options at 1
	// it does nothing.
	void convertBuildingCountries(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config);
	std::map<std::string, std::shared_ptr<Country>> buildingCountries;	// fork (plan 2): tag -> clan made from CK3
	std::set<std::string> keptBuildingTags;										// fork (plan 2): vanilla building countries kept in CK3's land
	std::vector<InternationalOrganization> japaneseOrganizations;		// fork (plan 2): japanese_shogunate and shinto
	std::set<std::string> uncolonizedLocations;						  // fork (plan 8): converted locations left without an owner
	// Fork: EU5's map read once (LocationMapLoader), with rivers.png if withRivers; later calls reuse it.
	const LocationMapLoader& loadLocationMap(bool withRivers);
	LocationMapLoader locationMapLoader;
	bool locationMapLoaded = false;
	bool locationMapHasRivers = false;

	commonItems::ModFilesystem eu5FS;
	RegionManager regionManager;
	DefaultMapParser defaultMapParser;
	NamedColorLoader namedColorLoader;
	CultureLoader cultureLoader;
	ReligionLoader religionLoader;
	CountrySetupLoader countrySetupLoader;
	EU5LocalizationLoader localizationLoader;
	AgeLoader ageLoader;
	BuildingTypeLoader buildingTypeLoader;
	LocationTemplateLoader locationTemplateLoader;
	SetupTemplateLoader setupTemplateLoader;
	HeirSelectionLoader heirSelectionLoader;
	HolySiteLoader holySiteLoader;
	VanillaSetupLoader vanillaSetup;
	DevelopmentManager developmentManager;
	DiscoveryManager discoveryManager;
	// Fork, guelphs_ghibellines = 2: location -> the faction of the vanilla 1337 country that owned it, read before filterSetup
	// cuts CK3's lands out of vanilla's countries.
	std::map<std::string, ItalianSide> vanillaFactionLand;
	CountryManager countryManager;
	LocationManager locationManager;
	CultureManager cultureManager;
	CharacterManager characterManager;
	CoatOfArmsManager coatOfArmsManager;
	DiplomacyManager diplomacyManager;
	ArmyManager armyManager;
	HolySiteManager holySiteManager;

	mappers::ProvinceMapper provinceMapper;
	mappers::TitleTagMapper titleTagMapper;
	mappers::CountryRankMapper countryRankMapper;
	mappers::GovernmentMapper governmentMapper;
	mappers::SuccessionMapper successionMapper;
	mappers::LocationRankMapper locationRankMapper;
	mappers::BuildingMapper buildingMapper;
	mappers::DevWeightsMapper devWeightsMapper;
	mappers::TraitMapper traitMapper;
	mappers::RegnalNameMapper regnalNameMapper;

	date startDate = date("1337.4.1");
	std::string playerTag;
	std::string currentAge = "age_1_traditions";
	std::map<std::string, std::shared_ptr<Country>> countries;
	std::map<std::string, std::shared_ptr<Location>> locations;
	std::vector<std::shared_ptr<Character>> characters; // parents before children
	std::vector<Dynasty> dynasties;
	std::vector<Agreement> agreements;
	std::vector<InternationalOrganization> internationalOrganizations;
	std::vector<War> wars;
	std::vector<Truce> truces;
	std::vector<Opinion> opinions;
	std::vector<Rivalry> rivalries;
	std::vector<WorkOfArt> worksOfArt;
	std::map<std::string, std::map<std::string, std::string>> localizations; // key -> language -> text
	std::map<std::filesystem::path, std::filesystem::path> religionIcons;	 // mod path -> CK3 or EU5 icon
};
} // namespace EU5

#endif // EU5_WORLD_H
