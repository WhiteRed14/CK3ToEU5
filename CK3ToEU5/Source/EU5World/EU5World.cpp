#include "EU5World.h"
#include "CharacterManager/CK3Character.h"
#include "DevBalanceMapper/DevBalanceMapper.h"
#include "DevTerrainMapper/DevTerrainMapper.h"
#include "DevelopmentManager/DevelopmentBalance.h"
#include "LocationManager/PopulationBalance.h"
#include "PopulationWeightsMapper/PopulationWeightsMapper.h"
#include "RepublicSplit/RepublicSplit.h"
#include "RepublicsTheocraciesMapper/RepublicsTheocraciesMapper.h"
#include "Uncolonize/Uncolonize.h"
#include "BuildingCountries/BuildingCountries.h"
#include "BuildingCountriesMapper/BuildingCountriesMapper.h"
#include "UncolonizeMapper/UncolonizeMapper.h"
#include "CountyManager/CountyDetail.h"
#include "ProvinceManager/CK3Province.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "TitleManager/Title.h"
#include <algorithm>
#include <ranges>
#include <sstream>

EU5::World::World(const Configuration& configuration, const CK3::World& sourceWorld)
{
	Log(LogLevel::Info) << "*** Hello EU5, let's get painting. ***";
	Log(LogLevel::Progress) << "45 %";

	loadEU5Installation(configuration);
	loadMappers(sourceWorld, configuration.configBlock.cultures, configuration.configBlock.townRanks);
	setStartDate(configuration, sourceWorld);
	Log(LogLevel::Progress) << "55 %";

	// Here CK3's realms become countries, its baronies locations. What they take, vanilla loses.
	convertCK3World(sourceWorld, configuration.configBlock);
	const auto& convertedLocations = locationManager.getLocationNames();
	const auto& reservedTags = countryManager.getTags();
	Log(LogLevel::Progress) << "70 %";

	inheritVanillaRemnants(reservedTags); // Before discovery, so that a country also knows the vanilla land it inherits here.
	assignDiscovery(convertedLocations, configuration.configBlock.discoveredBy, sourceWorld);
	importVanillaWorld(convertedLocations, reservedTags);
	currentAge = ageLoader.getAgeForDate(startDate);
	Log(LogLevel::Info) << "<> The world starts on " << startDate << ", in " << currentAge << ".";
	Log(LogLevel::Progress) << "75 %";

	Log(LogLevel::Info) << "*** Goodbye, EU5, and enjoy the ages to come. ***";
	Log(LogLevel::Progress) << "76 %";
}

void EU5::World::loadEU5Installation(const Configuration& configuration)
{
	Log(LogLevel::Info) << "-> Loading EU5 installation.";
	eu5FS = commonItems::ModFilesystem(configuration.getEU5Path(), {});

	regionManager.loadRegions(eu5FS);
	defaultMapParser.loadDefaultMap(eu5FS);
	namedColorLoader.loadNamedColors(eu5FS);
	cultureLoader.loadCultures(eu5FS, namedColorLoader.getColorFactory());
	cultureLoader.loadNativeCultures(eu5FS);
	religionLoader.loadReligions(eu5FS, namedColorLoader.getColorFactory());
	countrySetupLoader.loadCountrySetups(eu5FS, namedColorLoader.getColorFactory());
	localizationLoader.loadLocalizations(eu5FS);
	ageLoader.loadAges(eu5FS);
	buildingTypeLoader.loadBuildingTypes(eu5FS);
	locationTemplateLoader.loadLocationTemplates(eu5FS);
	setupTemplateLoader.loadSetupTemplates(eu5FS);
	heirSelectionLoader.loadHeirSelections(eu5FS);
	holySiteLoader.loadHolySites(eu5FS);
	vanillaSetup.loadVanillaSetup(eu5FS);
	developmentManager.loadVanillaFormula(vanillaSetup.getDevelopment());
	discoveryManager.loadVanillaDiscovery(vanillaSetup.getCountries()); // before filterSetup cuts CK3's lands out of them
	{
		// Fork (guelphs_ghibellines = 2): where vanilla's Guelphs and Ghibellines stood, also before filterSetup.
		std::map<std::string, std::set<std::string>> vanillaOwnedLocations;
		for (const auto& [tag, vanillaCountry]: vanillaSetup.getCountries())
			vanillaOwnedLocations.emplace(tag, vanillaCountry.getOwnedLocations());
		vanillaFactionLand = DiplomacyManager::mapVanillaFactionLand(vanillaSetup.getOrganizationSetup("guelphs_io"),
			 vanillaSetup.getOrganizationSetup("ghibellines_io"),
			 vanillaOwnedLocations);
	}
}

void EU5::World::importVanillaWorld(const std::set<std::string>& convertedLocations, const std::set<std::string>& reservedTags)
{
	// Whatever CK3 didn't reach stays as Paradox made it.
	const auto& keptTags = vanillaSetup.filterSetup(convertedLocations, reservedTags, keptBuildingTags);
	{
		// Fork (guelphs_ghibellines): a vanilla Guelph or Ghibelline faction that survived (all its members outside CK3's map)
		// stays, and ours of the same type goes; both are unique in EU5.
		std::set<std::string> vanillaTypes;
		for (const auto& organization: vanillaSetup.getInternationalOrganizations())
			if (const auto& type = organization.getValue("type"); type)
				vanillaTypes.insert(*type);
		for (const auto& type: DiplomacyManager::yieldToVanillaFactions(internationalOrganizations, vanillaTypes))
			Log(LogLevel::Info) << "<> Vanilla's " << type << " still stands; ours gives way.";
	}
	for (const auto& [tag, vanillaCountry]: vanillaSetup.getCountries())
	{
		if (!keptTags.contains(tag) || countries.contains(tag))
			continue;
		const auto country = std::make_shared<Country>(tag);
		country->setVanillaCountry(vanillaCountry);
		country->setLocations(vanillaCountry.getLocations());
		countries.emplace(tag, country);
	}
	Log(LogLevel::Info) << "<> " << keptTags.size() << " vanilla countries stand outside CK3's map.";
}

void EU5::World::inheritVanillaRemnants(const std::set<std::string>& reservedTags)
{
	Log(LogLevel::Info) << "-> Handing out what vanilla's countries held beyond CK3's map.";
	std::map<std::string, std::string> convertedOwners; // location -> tag
	for (const auto& [tag, country]: countries)
		for (const auto& location: country->getLocations())
			convertedOwners.emplace(location, tag);
	for (const auto& [heir, locations]: vanillaSetup.inheritRemnants(convertedOwners, reservedTags, regionManager))
		if (const auto& countryItr = countries.find(heir); countryItr != countries.end())
			for (const auto& location: locations)
				countryItr->second->addLocation(location);
}

void EU5::World::assignDiscovery(const std::set<std::string>& convertedLocations, const Configuration::DISCOVEREDBY discoveredBy, const CK3::World& sourceWorld)
{
	Log(LogLevel::Info) << "-> Sharing out what the world knew.";
	discoveryManager.loadCK3Map(convertedLocations, regionManager);

	// Fork (plan 7): the extra choices. Choices 1 and 2 skip all of this, so their output is as before.
	using enum Configuration::DISCOVEREDBY;
	const bool connected = discoveredBy == Connected || discoveredBy == ConnectedLeaders || discoveredBy == ConnectedRange;
	const bool range = discoveredBy == Range || discoveredBy == ConnectedRange;
	std::map<std::string, std::set<std::string>> partners; // tag -> whose lands it learns
	if (connected)
		partners = DiscoveryManager::mapPartners(diplomacyManager.getAgreements(),
			 diplomacyManager.getWars(),
			 diplomacyManager.getInternationalOrganizations(),
			 findRulerFamilies(sourceWorld),
			 discoveredBy == ConnectedLeaders);
	if (range)
	{
		// Only now, as reading the map takes a few seconds and only these choices need it (or terrain_development = 3, which read it).
		discoveryManager.loadAreaNeighbours(loadLocationMap(false).getNeighbours(), regionManager);
		discoveryManager.loadRanges("configurables/discovery_range.txt");
	}
	// Discovery is the Vanilla choice's for these, plus the areas below.
	const auto baseChoice = connected || range ? Vanilla : discoveredBy;

	long long extraAreas = 0; // for the log: how many areas the fork's choices added in all
	for (const auto& [tag, country]: countries)
	{
		if (country->isVanilla())
			continue; // A vanilla country keeps the discoveries its own setup lists.
		country->getDetails().discovery = discoveryManager.getDiscovery(country->getLocations(), country->getDetails().capital, baseChoice);
		if (!connected && !range)
			continue;

		auto& knownAreas = country->getDetails().discovery.lists["discovered_areas"];
		const auto before = knownAreas.size();
		if (connected)
			if (const auto& itsPartners = partners.find(tag); itsPartners != partners.end())
				for (const auto& partnerTag: itsPartners->second)
					if (const auto& partner = countries.find(partnerTag); partner != countries.end())
						knownAreas.merge(discoveryManager.getAreas(partner->second->getLocations()));
		if (range)
		{
			auto ownAreas = discoveryManager.getAreas(country->getLocations());
			ownAreas.merge(discoveryManager.getAreas({country->getDetails().capital}));
			knownAreas.merge(discoveryManager.getAreasWithin(ownAreas, discoveryManager.getRange(country->getDetails().rank)));
		}
		extraAreas += static_cast<long long>(knownAreas.size() - before);
	}
	if (connected || range)
		Log(LogLevel::Info) << "<> Countries learned " << extraAreas << " more areas from their ties and their surroundings.";
	Log(LogLevel::Info) << "<> CK3's map spans " << discoveryManager.getCK3Regions().size() << " EU5 regions.";
}

std::vector<std::pair<std::string, std::string>> EU5::World::findRulerFamilies(const CK3::World& sourceWorld) const
{
	// Fork (plan 7): which converted countries' rulers are family, for the Connected choices. The ruler is the CK3 holder of
	// the country's source title.
	std::map<long long, std::set<std::string>> rulerTags;
	for (const auto& [tag, country]: countries)
		if (!country->isVanilla() && country->getSourceTitle() && country->getSourceTitle()->getHolder())
			rulerTags[country->getSourceTitle()->getHolder()->getID()].emplace(tag);

	std::map<long long, long long> spouses;
	std::map<long long, std::vector<long long>> children;
	for (const auto& [characterID, character]: sourceWorld.getCharacterManager().getCharacters())
	{
		if (!character)
			continue;
		if (character->getSpouseID())
			spouses.emplace(characterID, *character->getSpouseID());
		if (!character->getChildrenIDs().empty())
			children.emplace(characterID, character->getChildrenIDs());
	}
	auto ties = DiscoveryManager::findFamilyTies(rulerTags, spouses, children);
	Log(LogLevel::Info) << "<> " << ties.size() << " pairs of countries have rulers of one family.";
	return ties;
}

void EU5::World::loadMappers(const CK3::World& sourceWorld, const Configuration::CULTURES cultures, const Configuration::TOWNRANKS townRanks)
{
	Log(LogLevel::Info) << "-> Loading the mappings.";
	provinceMapper.loadProvinceMappings(mappers::ProvinceMapper::getMappingsFileForMods("configurables", sourceWorld.getMods()));
	titleTagMapper.loadMappingRules("configurables/tag_mappings.txt");
	countryRankMapper.loadMappingRules("configurables/country_rank_map.txt");
	governmentMapper.loadMappingRules("configurables/government_map.txt");
	successionMapper.loadMappingRules("configurables/succession_map.txt");
	mappers::CultureMapper cultureMapper;
	// With the Vanilla option only the pops keep vanilla's cultures. Rulers and their families are CK3 people, and are mapped all the same.
	cultureMapper.loadMappingRules(cultures == Configuration::CULTURES::Regional ? "configurables/culture_map_regional.txt" : "configurables/culture_map.txt");
	mappers::ReligionMapper religionMapper;
	religionMapper.loadMappingRules("configurables/religion_map.txt");
	mappers::LanguageMapper languageMapper;
	languageMapper.loadMappingRules("configurables/language_map.txt");
	mappers::HeritageMapper heritageMapper;
	heritageMapper.loadMappingRules("configurables/cultureGroups_map.txt");
	cultureManager.loadMappers(cultureMapper, religionMapper, languageMapper, heritageMapper);
	cultureManager.loadEU5Cultures(cultureLoader);
	mappers::ReligionGroupMapper religionGroupMapper;
	religionGroupMapper.loadMappingRules("configurables/religion_group_map.txt");
	cultureManager.loadEU5Religions(religionLoader, religionGroupMapper);
	cultureManager.loadNameLists(sourceWorld.getNameListLoader());
	// First match wins, so the extra rules go first.
	if (townRanks == Configuration::TOWNRANKS::RulesByDevelopmentBigCastles)
		locationRankMapper.loadMappingRules("configurables/location_rank_map_big_castles.txt");
	locationRankMapper.loadMappingRules("configurables/location_rank_map.txt");
	buildingMapper.loadMappingRules("configurables/building_map.txt");
	devWeightsMapper.loadMappingRules("configurables/dev_weights.txt");
	traitMapper.loadMappingRules("configurables/trait_map.txt");
	regnalNameMapper.loadMappingRules("configurables/regnal_name_map.txt");
	mappers::NicknameMapper nicknameMapper;
	nicknameMapper.loadMappingRules("configurables/nickname_map.txt");
	characterManager.loadMappers(nicknameMapper);

	// New tags must not be anything EU5 already knows.
	const auto& eu5Tags = countrySetupLoader.getCountrySetups() | std::views::keys;
	titleTagMapper.registerReservedTags({eu5Tags.begin(), eu5Tags.end()});
	// And a realm called what an EU5 country is called becomes that country.
	std::map<std::string, std::string> tagsByName;
	for (const auto& tag: eu5Tags)
		if (const auto& name = localizationLoader.getTextForKey(tag, "english"); name && !name->empty() && name->find_first_of("$[") == std::string::npos)
			tagsByName.emplace(*name, tag);
	titleTagMapper.registerTagNames(tagsByName);
}

void EU5::World::setStartDate(const Configuration& configuration, const CK3::World& sourceWorld)
{
	switch (configuration.configBlock.startDate)
	{
		case Configuration::STARTDATE::EU:
			startDate = mappers::StartDateMapper::EU5_START_DATE;
			break;
		case Configuration::STARTDATE::CK:
			startDate = mappers::StartDateMapper::startOnSaveDate(sourceWorld.getConversionDate());
			break;
		case Configuration::STARTDATE::Manual: {
			mappers::StartDateMapper startDateMapper;
			startDateMapper.loadMappingRules("configurables/start_date.txt");
			startDate = startDateMapper.getStartDate();
			break;
		}
	}
}

void EU5::World::convertCK3World(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	convertCountries(sourceWorld, config);
	convertLocations(config);
	convertCharacters(sourceWorld);

	coatOfArmsManager.importCoats(countryManager.getCountries(), sourceWorld.getModFS(), eu5FS);
	religionIcons = cultureManager.getReligionIcons(sourceWorld.getModFS(), eu5FS);
	Log(LogLevel::Info) << "<> " << cultureManager.getNewReligions().size() << " CK3 faiths became EU5 religions of their own.";

	countries = countryManager.getCountries();
	locations = locationManager.getLocations();
	for (const auto& [key, texts]: countryManager.getLocalizations())
		localizations[key] = texts;
	for (const auto& [key, texts]: characterManager.getLocalizations())
		localizations[key] = texts;
	for (const auto& [key, texts]: cultureManager.getLocalizations())
		localizations[key] = texts;
	namePopCountries(); // fork (plan 8): after the cultures' names, which it borrows
	convertBuildingCountries(sourceWorld, config); // fork (plan 2): after the towns and the characters

	convertArt(sourceWorld);
	convertHolySites(sourceWorld, config);
	convertDiplomacy(sourceWorld, config);
	// Fork (plan 2): the shogunate and shinto of the Japanese clans; none unless japanese_clans made them.
	internationalOrganizations.insert(internationalOrganizations.end(), japaneseOrganizations.begin(), japaneseOrganizations.end());
	armyManager.importArmies(countryManager.getCountries(), sourceWorld.getMilitaryManager());
	characters = characterManager.getCharacters();
	dynasties = characterManager.getDynasties();

	findPlayerTag(sourceWorld);
}

void EU5::World::convertCountries(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	// Countries need their locations and pops before they are dressed: the capital comes from them, and so do culture and religion
	// where the ruler has none.
	// Fork (plan 9): republics and theocracies split off first, so that they become countries with the realms.
	countryManager.importCK3Realms(splitRepublicsTheocracies(sourceWorld, config), titleTagMapper, provinceMapper);
	locationManager.assignLocations(countryManager.getCountries(), provinceMapper, regionManager, defaultMapParser);
	countryManager.dropLandless();
	locationManager.importPops(vanillaSetup.getPops(), cultureManager, regionManager, config.cultures == Configuration::CULTURES::Vanilla);
	// Fork (plan 8): after the pops, whose cultures were matched for the old owner; before the countries pick capitals and cultures.
	if (config.uncolonize != Configuration::UNCOLONIZE::None)
		uncolonize(config);
	countryManager.convertCountries(locationManager,
		 countryRankMapper,
		 governmentMapper,
		 successionMapper,
		 cultureManager,
		 regionManager,
		 config.countryCulture,
		 config.countryReligion);

	mappers::CountryTemplateMapper templateMapper;
	templateMapper.loadMappingRules("configurables/country_template_map.txt");
	std::map<std::string, std::string> religionGroups;
	for (const auto& [name, religion]: religionLoader.getAllReligions())
		religionGroups.emplace(name, religion.group);
	for (const auto& religion: cultureManager.getNewReligions())
		religionGroups.emplace(religion.key, religion.group);
	countryManager.applyTemplates(templateMapper, religionGroups, regionManager, defaultMapParser);
	countryManager.applyLaws(setupTemplateLoader, heirSelectionLoader, religionGroups);
	countryManager.undoubleDynasticNames(religionGroups);
	if (!uncolonizedLocations.empty() && config.uncolonizePops == Configuration::UNCOLONIZEPOPS::PopCountries)
		makePopCountries(templateMapper, religionGroups); // fork (plan 8)

	std::map<std::string, std::string> vanillaReligions;
	for (const auto& [tag, definition]: countrySetupLoader.getCountrySetups())
		if (!definition.getReligion().empty())
			vanillaReligions.emplace(tag, definition.getReligion());
	countryManager.assignReligiousSchools(vanillaSetup.getCountries(), vanillaReligions);
}

void EU5::World::convertLocations(const Configuration::ConfigBlock& config)
{
	if (config.dejure == Configuration::DEJURE::Enabled)
		locationManager.assignDeJureCores(countryManager.getCountries());
	else
		Log(LogLevel::Info) << "<> No cores on de jure land, per configuration.";
	if (config.development == Configuration::DEVELOPMENT::Import)
		prepareDevelopment(config); // fork (plan 10): before the towns, which may look at the balanced development
	locationManager.importTowns(vanillaSetup.getLocationSetups(), locationRankMapper, devWeightsMapper, countryManager.getCapitals(), config.townRanks);
	if (config.megalopolises != Configuration::MEGALOPOLIS::None) // fork (plan 5): after the towns, before the buildings check the rank
	{
		mappers::MegalopolisMapper megalopolisMapper;
		if (config.megalopolises == Configuration::MEGALOPOLIS::Thresholds)
			megalopolisMapper.loadMappingRules("configurables/megalopolis.txt");
		locationManager.raiseMegalopolises(vanillaSetup.getLocationSetups(), surveyCapitalSeats(), devWeightsMapper, config.megalopolises, megalopolisMapper);
	}
	locationManager.importBuildings(buildingMapper, buildingTypeLoader, locationTemplateLoader, defaultMapParser);
	locationManager.fillEmptyTowns(vanillaSetup.getLocationSetups(), regionManager, defaultMapParser);
	if (config.development == Configuration::DEVELOPMENT::Import)
		locationManager.importDevelopment(devWeightsMapper, developmentManager, regionManager);
	else
		Log(LogLevel::Info) << "<> Development stays as EU5 has it, per configuration.";
	// Fork (plan 1): last, as it looks at the ranks and the development.
	if (config.population != Configuration::POPULATION::Vanilla || config.popTypes == Configuration::POPTYPES::RankMix)
		resizePopulation(config);
}

void EU5::World::resizePopulation(const Configuration::ConfigBlock& config)
{
	Log(LogLevel::Info) << "-> Settling the people.";
	using enum Configuration::POPULATION;
	const auto before = locationManager.getPopSizes();
	double totalBefore = 0.0;
	for (const auto& size: before | std::views::values)
		totalBefore += size;

	if (config.population != Vanilla)
	{
		mappers::PopulationWeightsMapper weightsMapper;
		weightsMapper.loadMappingRules("configurables/population_weights.txt");
		mappers::PopulationFactors factors;
		factors.development = config.populationFactors.contains("development");
		factors.rank = config.populationFactors.contains("rank");
		factors.terrain = config.populationFactors.contains("terrain");
		factors.water = config.populationFactors.contains("water");

		const auto filled = locationManager.fillEmptyLocations(regionManager, weightsMapper.getEmptyLocationShare());
		const auto sizes = locationManager.getPopSizes();
		const LocationMapLoader* map = factors.water ? &loadLocationMap(true) : nullptr; // rivers, only if water counts

		// Each converted location's weight, and its area and region.
		PopulationBalance::Values weights;
		PopulationBalance::Groups areas;
		PopulationBalance::Groups regions;
		const auto& locationParents = regionManager.getLocationParents();
		for (const auto& name: sizes | std::views::keys)
		{
			const auto& location = locationManager.getLocations().at(name);
			// What the town ranks looked at (development_thresholds), or CK3's weighed value if development isn't imported.
			const auto development = location->getDevelopment().value_or(locationManager.weighDevelopment(name, devWeightsMapper));
			auto riverSize = 0;
			if (map)
				if (const auto& index = map->getRiverIndices().find(name); index != map->getRiverIndices().end())
					riverSize = weightsMapper.getRiverSize(index->second);
			weights.emplace(name,
				 weightsMapper.getWeight(development,
					  location->getRank(),
					  locationTemplateLoader.getTraits(name).value_or(std::map<std::string, std::string>{}),
					  defaultMapParser.isCoastal(name),
					  riverSize,
					  factors));
			if (const auto& parents = locationParents.find(name); parents != locationParents.end())
			{
				if (!parents->second.area.empty())
					areas.emplace(name, parents->second.area);
				if (!parents->second.region.empty())
					regions.emplace(name, parents->second.region);
			}
		}

		PopulationBalance::Values resized;
		switch (config.population)
		{
			case Vanilla:
				break;
			case AreaShares:
				resized = PopulationBalance::share(sizes, weights, areas, weightsMapper.getShareMin(), weightsMapper.getShareMax());
				break;
			case RegionShares:
				resized = PopulationBalance::share(sizes, weights, regions, weightsMapper.getShareMin(), weightsMapper.getShareMax());
				break;
			case Rescale:
				resized = PopulationBalance::rescale(sizes, weights, regions, weightsMapper.getRescaleMin(), weightsMapper.getRescaleMax());
				break;
			case Model:
				resized = PopulationBalance::model(sizes, weights);
				break;
		}
		locationManager.resizePops(resized);
		Log(LogLevel::Info) << "<> " << filled << " converted locations vanilla left empty took in people from their neighbours.";
	}

	// pop_types: the rank's mix where the rank changed.
	if (config.popTypes == Configuration::POPTYPES::RankMix ||
		 (config.popTypes == Configuration::POPTYPES::RankMixWithSizes && config.population != Vanilla))
	{
		const auto mixed = locationManager.mixPopTypes(vanillaSetup.getLocationSetups(), vanillaSetup.getPops(), regionManager);
		Log(LogLevel::Info) << "<> " << mixed << " converted locations took the pop types of their new rank.";
	}

	// For the log: totals, the biggest, and how many burghers the towns and cities have.
	const auto after = locationManager.getPopSizes();
	double totalAfter = 0.0;
	std::string biggest;
	double biggestSize = 0.0;
	for (const auto& [name, size]: after)
	{
		totalAfter += size;
		if (size > biggestSize)
		{
			biggestSize = size;
			biggest = name;
		}
	}
	double townPeople = 0.0;
	double townBurghers = 0.0;
	for (const auto& location: locationManager.getLocations() | std::views::values)
		if (const auto rank = LocationManager::rankName(location->getRank()); rank != "village")
			for (const auto& pop: location->getPops())
			{
				townPeople += pop.size;
				townBurghers += pop.type == "burghers" ? pop.size : 0.0;
			}
	Log(LogLevel::Info) << "<> Converted population " << totalBefore << " thousand before, " << totalAfter << " after; the biggest " << biggest << " at "
							  << biggestSize << "; burghers " << (townPeople > 0.0 ? 100.0 * townBurghers / townPeople : 0.0) << "% of towns and cities.";
}

void EU5::World::convertBuildingCountries(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	using BuildingCountries::PlacedBuilding;
	using BuildingCountries::Site;
	const bool banks = config.banksHansa != Configuration::BANKSHANSA::None;
	const bool clans = config.japaneseClans != Configuration::JAPANESECLANS::None;
	if (!banks && !clans)
		return;
	Log(LogLevel::Info) << "-> Bringing back the building countries.";
	mappers::BuildingCountriesMapper rules;
	rules.loadMappingRules("configurables/building_countries.txt");

	// Every converted location as a site: its area and region, CK3's development as the towns saw it, its rank, and whether its owner's
	// religion is of religion_groups (only banks_hansa = 3 looks at that, and at the region).
	std::map<std::string, std::string> religionGroups;
	for (const auto& [name, religion]: religionLoader.getAllReligions())
		religionGroups.emplace(name, religion.group);
	for (const auto& religion: cultureManager.getNewReligions())
		religionGroups.emplace(religion.key, religion.group);
	std::map<std::string, Site> sites;
	std::map<std::string, std::string> regions;
	for (const auto& [name, location]: locationManager.getLocations())
	{
		Site site{name, regionManager.getParentAreaName(name).value_or("")};
		site.development = location->getDevelopment().value_or(locationManager.weighDevelopment(name, devWeightsMapper));
		site.town = !location->getRank().empty() && location->getRank() != "rural_settlement";
		site.fits = false;
		if (const auto& owner = countryManager.getCountries().find(location->getOwner()); owner != countryManager.getCountries().end())
			if (const auto& group = religionGroups.find(owner->second->getDetails().religion); group != religionGroups.end())
				site.fits = rules.getReligionGroups().contains(group->second);
		sites.emplace(name, site);
		regions.emplace(name, regionManager.getParentRegionName(name).value_or(""));
	}
	// Vanilla's buildings of building countries in CK3's land, by tag: these filterSetup would drop.
	std::map<std::string, std::vector<PlacedBuilding>> vanillaBuildings;
	for (const auto& [type, block]: vanillaSetup.getBuildings())
	{
		const auto &tag = block.getValue("tag"), location = block.getValue("location"), level = block.getValue("level");
		if (!tag || !location || !sites.contains(*location))
			continue;
		auto value = 1;
		try
		{
			value = level ? std::stoi(*level) : 1;
		}
		catch (const std::exception&)
		{
		}
		vanillaBuildings[*tag].emplace_back(PlacedBuilding{type, value, *tag, *location});
	}
	auto& vanillaCountries = vanillaSetup.getCountries();
	const auto isBuildingCountry = [](const VanillaCountry& country) {
		return std::ranges::any_of(country.getItems(), [](const auto& item) {
			return item.first == "type" && item.second == "= building";
		});
	};
	const auto isClan = [](const VanillaCountry& country) {
		return std::ranges::any_of(country.getItems(), [](const auto& item) {
			return item.first == "include" && item.second == "= \"japanese_clan\"";
		});
	};
	std::vector<PlacedBuilding> placed;
	// A vanilla building country whose capital CK3 took stays (filterSetup keeps it); one whose capital lies beyond CK3's map stays
	// anyway, and only its buildings in CK3's land are placed here.
	const auto keep = [&](const std::string& tag) {
		if (const auto& country = vanillaCountries.find(tag); country != vanillaCountries.end() && sites.contains(country->second.getCapital()))
			keptBuildingTags.insert(tag);
	};

	// The Hansa and the banks.
	if (banks)
	{
		auto bankPlaced = 0;
		std::set<std::string> takenOffices; // banks_hansa = 3: one banking office per location
		std::set<std::string> takenSeats;
		for (const auto* tags: {&rules.getHansaTags(), &rules.getBankTags()})
			for (const auto& tag: *tags)
			{
				const auto& countryItr = vanillaCountries.find(tag);
				if (countryItr == vanillaCountries.end() || !isBuildingCountry(countryItr->second))
					continue;
				auto& country = countryItr->second;
				const auto& own = vanillaBuildings[tag];
				std::vector<PlacedBuilding> these;
				if (config.banksHansa == Configuration::BANKSHANSA::Vanilla)
				{
					these = BuildingCountries::placeVanillaBuildings(own, config.banksHansaSites, sites);
					std::vector<std::string> locations;
					for (const auto& building: these)
						locations.emplace_back(building.location);
					if (const auto& capital = BuildingCountries::pickCapital(country.getCapital(), locations, sites); capital != country.getCapital())
					{
						Log(LogLevel::Debug) << tag << " moves from " << country.getCapital() << " to " << capital << ", a town.";
						country.setCapital(capital);
					}
				}
				else
				{
					// As many of each building as vanilla has here, at the most developed fitting towns: the Hansa's in its regions, a
					// bank's anywhere, with its seat in the seat regions first.
					size_t wanted = 0;
					std::map<std::string, size_t> perType;
					for (const auto& building: own)
						wanted = std::max(wanted, ++perType[building.type]);
					std::vector<Site> candidates;
					std::vector<Site> seats;
					const bool hansa = rules.getHansaTags().contains(tag);
					for (const auto& site: sites | std::views::values)
					{
						if (!hansa || rules.getHansaRegions().contains(regions.at(site.name)))
							candidates.emplace_back(site);
						if (!hansa && rules.getBankSeatRegions().contains(regions.at(site.name)))
							seats.emplace_back(site);
					}
					// The seat: vanilla's capital if it is still a fitting town (Lübeck, Florence for two banks), else the best fitting
					// town of the Hansa's regions or the banks' seat regions that no other bank sits in. Its buildings come first there.
					std::string seat;
					const auto& vanillaSeat = sites.find(country.getCapital());
					if (vanillaSeat != sites.end() && vanillaSeat->second.town && vanillaSeat->second.fits &&
						 (!hansa || rules.getHansaRegions().contains(regions.at(vanillaSeat->first))))
						seat = vanillaSeat->first;
					else if (const auto& best = BuildingCountries::pickSites(hansa ? candidates : seats, 1, takenSeats); !best.empty())
						seat = best.front();
					std::vector<std::string> ordered;
					auto excluded = takenOffices; // a location holds one banking office, whichever bank's
					if (!seat.empty() && !excluded.contains(seat))
						ordered.emplace_back(seat);
					if (!seat.empty())
						excluded.insert(seat);
					if (wanted > ordered.size())
					{
						const auto& more = BuildingCountries::pickSites(candidates, wanted - ordered.size(), excluded);
						ordered.insert(ordered.end(), more.begin(), more.end());
					}
					if (!hansa)
					{
						takenOffices.insert(ordered.begin(), ordered.end());
						if (!seat.empty() && seat != country.getCapital())
							takenSeats.insert(seat); // a new seat is one bank's; vanilla's shared Florence stays open to both
					}
					these = BuildingCountries::spreadBuildings(tag, own, ordered);
					if (sites.contains(country.getCapital()))
					{
						if (!seat.empty())
							country.setCapital(seat);
						else if (!ordered.empty())
							country.setCapital(ordered.front());
					}
				}
				if (these.empty() && sites.contains(country.getCapital()))
					continue; // nowhere to stand: dropped, as upstream does
				keep(tag);
				bankPlaced += static_cast<int>(these.size());
				placed.insert(placed.end(), these.begin(), these.end());
				Log(LogLevel::Debug) << tag << " keeps " << these.size() << " buildings of " << own.size() << " in CK3's land; its capital is "
											<< country.getCapital() << ".";
			}
		Log(LogLevel::Info) << "<> The Hansa and the banks: " << bankPlaced << " buildings in CK3's land.";
	}

	// The Japanese clans, and who leads them: the converted owner of vanilla JAP's capital (Kyoto), the shogun of vanilla's setup.
	if (clans)
	{
		std::vector<std::string> members;
		std::vector<std::string> emperors;
		std::vector<std::string> daimyos;
		auto clanBuildings = 0;
		const auto& organization = vanillaSetup.getOrganizationSetup("japanese_shogunate");
		const auto listOf = [](const VanillaBlock& block, const std::string& key) {
			std::vector<std::string> values;
			for (const auto& [itemKey, raw]: block.getItems())
				if (itemKey == key)
				{
					std::stringstream stream(raw);
					for (const auto& value: commonItems::getStrings(stream))
						values.emplace_back(value);
				}
			return values;
		};
		if (config.japaneseClans == Configuration::JAPANESECLANS::Vanilla)
		{
			for (const auto& [tag, country]: vanillaCountries)
			{
				if (!isBuildingCountry(country) || !isClan(country) || !sites.contains(country.getCapital()))
					continue;
				keep(tag);
				members.emplace_back(tag);
				const auto& own = vanillaBuildings[tag];
				clanBuildings += static_cast<int>(own.size());
				placed.insert(placed.end(), own.begin(), own.end());
			}
			if (organization)
			{
				for (const auto& tag: listOf(*organization, "japanese_emperor"))
					if (keptBuildingTags.contains(tag))
						emperors.emplace_back(tag);
				for (const auto& tag: listOf(*organization, "shugo_daimyo"))
					if (keptBuildingTags.contains(tag))
						daimyos.emplace_back(tag);
			}
		}
		else
		{
			// Each holder of CK3 land of a clan government under a liege, once, with all the converted locations of the counties they hold.
			std::set<long long> rulers;
			for (const auto& country: countryManager.getCountries() | std::views::values)
				if (const auto& title = country->getSourceTitle(); title && title->getHolder())
					rulers.insert(title->getHolder()->getID());
			std::map<long long, std::vector<Site>> holdings;
			std::map<long long, std::shared_ptr<CK3::Title>> primaries;
			for (const auto& [location, county]: locationManager.getSourceCounties())
			{
				if (!county || !county->getHolder() || county->getHolder()->isDead() || rulers.contains(county->getHolder()->getID()))
					continue;
				const auto& holder = county->getHolder();
				const auto& primary = holder->getPrimaryTitle();
				if (!primary || !primary->getDFLiege() || !rules.getClanGovernments().contains(county->getHolderGovernment()))
					continue;
				holdings[holder->getID()].emplace_back(sites.at(location));
				primaries.emplace(holder->getID(), primary);
			}
			for (const auto& [holderID, locations]: holdings)
			{
				const auto& primary = primaries.at(holderID);
				const auto& tag = titleTagMapper.getTagForTitle("clan_" + primary->getName()); // always a generated tag
				if (!tag)
					continue;
				auto seat = locations.front().name;
				if (const auto& capital = CountryManager::getCapitalLocation(*primary, provinceMapper);
					 capital && std::ranges::any_of(locations, [&capital](const Site& site) {
						 return site.name == *capital;
					 }))
					seat = *capital;
				else
					seat = std::ranges::max_element(locations, {}, &Site::development)->name;
				const auto country = std::make_shared<Country>(*tag);
				country->setSourceTitle(primary);
				auto& details = country->getDetails();
				details.isNewTag = true;
				details.capital = seat;
				details.rank = "rank_county";
				details.includes = {"japanese_clan"};
				details.reforms = {"japanese_clan"};
				details.names = primary->getLocalizedNames();
				details.adjectives = primary->getLocalizedAdjectives();
				details.color = commonItems::Color(Uncolonize::pickColor(*tag + primary->getName()));
				const auto& buildings = BuildingCountries::planClanBuildings(*tag, seat, locations, rules.getClanShoen(), rules.getClanYamashiro());
				clanBuildings += static_cast<int>(buildings.size());
				placed.insert(placed.end(), buildings.begin(), buildings.end());
				buildingCountries.emplace(*tag, country);
				members.emplace_back(*tag);
				if (primary->getLevel() >= CK3::LEVEL::DUCHY) // the great lords are the shugo daimyo
					daimyos.emplace_back(*tag);
			}
			// Their rulers, as for any country, then their culture and faith from them.
			characterManager.importRulers(buildingCountries, cultureManager, traitMapper, regionManager, localizationLoader, sourceWorld.getConversionDate(), startDate);
			for (const auto& [tag, country]: buildingCountries)
			{
				auto& details = country->getDetails();
				if (const auto& ruler = characterManager.getCharacter(details.ruler))
				{
					details.culture = ruler->getDetails().culture;
					details.religion = ruler->getDetails().religion;
				}
				if (!details.names.empty())
					localizations[tag] = details.names;
				if (!details.adjectives.empty())
					localizations[tag + "_ADJ"] = details.adjectives;
			}
		}

		// The shogun: whoever holds vanilla JAP's capital now.
		std::string shogun;
		if (const auto& japan = vanillaCountries.find("JAP"); japan != vanillaCountries.end())
			if (const auto& capital = locationManager.getLocations().find(japan->second.getCapital()); capital != locationManager.getLocations().end())
				shogun = capital->second->getOwner();
		if (!shogun.empty() && !members.empty() && organization)
		{
			InternationalOrganization shogunate{"japanese_shogunate"};
			shogunate.leader = shogun;
			shogunate.members = {shogun};
			shogunate.members.insert(shogunate.members.end(), members.begin(), members.end());
			if (const auto& creation = organization->getValue("creation_date"))
				shogunate.creationDate = date(*creation);
			if (!emperors.empty())
				shogunate.roles.emplace_back("japanese_emperor", emperors);
			if (!daimyos.empty())
				shogunate.roles.emplace_back("shugo_daimyo", daimyos);
			shogunate.laws = listOf(*organization, "laws");
			shogunate.areas = listOf(*organization, "areas");
			japaneseOrganizations.emplace_back(shogunate);
			InternationalOrganization shinto{"shinto"};
			shinto.members = shogunate.members;
			if (const auto& vanillaShinto = vanillaSetup.getOrganizationSetup("shinto"))
				if (const auto& creation = vanillaShinto->getValue("creation_date"))
					shinto.creationDate = date(*creation);
			japaneseOrganizations.emplace_back(shinto);
		}
		Log(LogLevel::Info) << "<> " << members.size() << " Japanese clans with " << clanBuildings << " buildings"
								  << (shogun.empty() ? ", and no shogun: no shogunate." : ", under the shogun " + shogun + ".");
	}

	for (const auto& building: placed)
		if (const auto& location = locationManager.getLocations().find(building.location); location != locationManager.getLocations().end())
			location->second->addBuilding(Building{building.type, building.level, building.tag});
}

void EU5::World::uncolonize(const Configuration::ConfigBlock& config)
{
	using enum Configuration::UNCOLONIZE;
	Log(LogLevel::Info) << "-> Leaving thinly settled land to its own people.";
	mappers::UncolonizeMapper rules;
	rules.loadMappingRules("configurables/uncolonize.txt");

	// Choice 5: what vanilla's 1337 countries own (the own_ lists; a pop country's add_pops_from_locations owns nothing). Read before
	// filterSetup cuts CK3's land out of vanilla's setup.
	std::set<std::string> vanillaOwned;
	if (config.uncolonize == VanillaEmpty)
		for (const auto& vanillaCountry: vanillaSetup.getCountries() | std::views::values)
			for (const auto& location: vanillaCountry.getOwnedLocations())
				vanillaOwned.insert(location);
	// uncolonize_governments = 2 lets any government's realm lose vanilla's empty land; elsewhere only the governments listed in
	// uncolonize.txt (tribes and hordes) lose land.
	const bool anyGovernment = config.uncolonize == VanillaEmpty && config.uncolonizeGovernments == Configuration::UNCOLONIZEGOVERNMENTS::AnyForVanillaEmpty;

	std::vector<Uncolonize::RealmLand> realms;
	for (const auto& [tag, country]: countryManager.getCountries())
	{
		const auto& title = country->getSourceTitle();
		if (!title || country->isVanilla() || country->getLocations().empty())
			continue;
		Uncolonize::RealmLand realm{tag};
		const auto& government = governmentMapper.getEU5GovernmentType(title->getHolderGovernment(), title->getName());
		realm.eligible = anyGovernment || (government && rules.getGovernments().contains(*government));
		if (!realm.eligible)
			continue;
		std::map<std::string, int> areaSizes;
		for (const auto& name: country->getLocations())
		{
			// Development as the town ranks see it before development_inputs and the balance (prepareDevelopment comes later).
			Uncolonize::LandLocation location{name,
				 regionManager.getParentAreaName(name).value_or(""),
				 locationManager.weighDevelopment(name, devWeightsMapper),
				 config.uncolonize != VanillaEmpty || vanillaOwned.contains(name)};
			++areaSizes[location.area];
			realm.locations.emplace_back(location);
		}
		// The capital's area is the heartland that stays. The CK3 capital's location if the realm holds it, else the area it holds most of.
		if (const auto& capital = CountryManager::getCapitalLocation(*title, provinceMapper); capital && country->getLocations().contains(*capital))
			realm.capitalArea = regionManager.getParentAreaName(*capital).value_or("");
		else if (!areaSizes.empty())
			realm.capitalArea = std::ranges::max_element(areaSizes, {}, [](const auto& area) {
				return area.second;
			})->first;
		realms.emplace_back(realm);
	}

	const Uncolonize::Rules thresholds{rules.getOutskirtsMaxDevelopment(), rules.getRealmMaxDevelopment(), rules.getRealmMaxLocations()};
	uncolonizedLocations = Uncolonize::pickUncolonized(realms, config.uncolonize, thresholds);
	auto losers = 0;
	for (const auto& realm: realms)
	{
		const auto& country = countryManager.getCountries().at(realm.tag);
		auto kept = country->getLocations();
		const auto lost = std::erase_if(kept, [this](const std::string& name) {
			return uncolonizedLocations.contains(name);
		});
		if (lost == 0)
			continue;
		++losers;
		Log(LogLevel::Debug) << realm.tag << " (" << country->getSourceTitle()->getName() << ") leaves " << lost << " of " << realm.locations.size()
									<< " locations unowned.";
		country->setLocations(kept);
	}
	for (const auto& name: uncolonizedLocations)
		if (const auto& location = locationManager.getLocations().find(name); location != locationManager.getLocations().end())
			location->second->setOwner("");
	locationManager.setUncolonized(uncolonizedLocations);
	Log(LogLevel::Info) << "<> " << uncolonizedLocations.size() << " locations of " << losers << " of " << realms.size()
							  << " eligible realms are nobody's now.";
	countryManager.dropLandless(); // realms that lost everything
}

void EU5::World::makePopCountries(const mappers::CountryTemplateMapper& templateMapper, const std::map<std::string, std::string>& religionGroups)
{
	// Group the locations by the culture most of their people belong to and by EU5 region, so that one culture spread over two
	// corners of the world makes two countries.
	struct Group
	{
		std::string culture;
		std::vector<std::string> locations;
		std::map<std::string, double> religions; // religion -> people of the culture following it
	};
	std::map<std::string, Group> groups; // "culture region" -> group
	auto peopleless = 0;
	for (const auto& name: uncolonizedLocations)
	{
		const auto& location = locationManager.getLocations().at(name);
		std::map<std::string, double> cultures;
		for (const auto& pop: location->getPops())
			cultures[pop.culture] += pop.size;
		const auto& culture = Uncolonize::dominant(cultures);
		if (culture.empty())
		{
			++peopleless; // nobody lives there: no pop country needed
			continue;
		}
		auto& group = groups[culture + " " + regionManager.getParentRegionName(name).value_or("")];
		group.culture = culture;
		group.locations.emplace_back(name);
		for (const auto& pop: location->getPops())
			if (pop.culture == culture)
				group.religions[pop.religion] += pop.size;
	}

	for (const auto& [key, group]: groups)
	{
		// A generated tag (Z.., as for CK3 titles without a vanilla tag); the key is never a CK3 title, so it maps to nothing else.
		const auto& tag = titleTagMapper.getTagForTitle("pop_" + key);
		if (!tag)
			continue;
		const auto country = std::make_shared<Country>(*tag);
		country->setLocations({group.locations.begin(), group.locations.end()});
		auto& details = country->getDetails();
		details.isNewTag = true;
		details.culture = group.culture;
		details.religion = Uncolonize::dominant(group.religions);
		details.governmentType = "tribe"; // as vanilla's pop countries: a tribe under its oldest man, ruler = random
		details.heirSelection = "tribal_oldest_male";
		details.startingTechnologyLevel = 0;
		details.color = commonItems::Color(Uncolonize::pickColor(*tag + group.culture));
		details.capital = group.locations.front(); // only for the template's geography; a pop country writes no capital
		if (const auto& countryTemplate = templateMapper.getTemplate(CountryManager::getTemplateProfile(*country, religionGroups, regionManager, defaultMapParser)))
			details.includes = {*countryTemplate};
		// It knows its own areas, as vanilla's pop countries know their surroundings.
		for (const auto& location: group.locations)
			if (const auto& area = regionManager.getParentAreaName(location))
				details.discovery.lists["discovered_areas"].insert(*area);
		popCountries.emplace(*tag, country);
	}
	Log(LogLevel::Info) << "<> " << popCountries.size() << " pop countries hold the people of unowned land; " << peopleless
							  << " unowned locations have nobody living there.";
}

void EU5::World::namePopCountries()
{
	for (const auto& [tag, country]: popCountries)
	{
		const auto& culture = country->getDetails().culture;
		std::map<std::string, std::string> texts{{"english", culture}};
		if (const auto& ours = localizations.find(culture); ours != localizations.end()) // a culture CK3ToEU5 made
			texts = ours->second;
		else if (const auto& eu5Texts = localizationLoader.getTextInEachLanguage(culture))
			texts = *eu5Texts;
		localizations[tag] = texts;
		localizations[tag + "_ADJ"] = texts;
	}
}

std::map<std::string, std::shared_ptr<CK3::Title>> EU5::World::splitRepublicsTheocracies(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	// The realms to make countries of: CK3's independent titles, and whatever this adds. CK3's own list stays as it was; the titles
	// themselves change (a split title leaves its liege, its counties leave the realm's).
	auto realms = sourceWorld.getIndependentTitles();
	using enum Configuration::REPUBLICS;
	using enum Configuration::REPUBLICSCOPE;
	using enum Configuration::REPUBLICTIES;
	if (config.republicsTheocracies == None)
		return realms;
	Log(LogLevel::Info) << "-> Splitting off republics and theocracies.";
	mappers::RepublicsTheocraciesMapper rules;
	rules.loadMappingRules("configurables/republics_theocracies.txt");

	// "republic", "theocracy" or "": the holder's CK3 government, if its kind is ticked (republics_theocracies_kinds).
	const auto kindOf = [&rules, &config](const CK3::Title& title) -> std::string {
		const auto kind = rules.getKind(title.getHolderGovernment());
		if ((kind == "republic" && config.republicsKinds.contains("republics")) || (kind == "theocracy" && config.republicsKinds.contains("theocracies")))
			return kind;
		return {};
	};
	// The realm a title lies in: up its de facto lieges to the first one that is a realm.
	const auto realmOf = [&realms](const std::shared_ptr<CK3::Title>& title) -> std::shared_ptr<CK3::Title> {
		std::set<long long> seen;
		for (auto current = title->getDFLiege(); current && seen.emplace(current->getID()).second; current = current->getDFLiege())
			if (const auto& realm = realms.find(current->getName()); realm != realms.end() && realm->second == current)
				return current;
		return nullptr;
	};
	// In CK3's HRE: the realm, or an overlord it was split off from, is a member, the emperor's, or the unshattered Empire itself.
	const auto& hreTitle = sourceWorld.getHRETitle();
	const auto inCK3HRE = [&hreTitle](std::shared_ptr<CK3::Title> realm) {
		std::set<long long> seen;
		for (; realm && seen.emplace(realm->getID()).second; realm = realm->getGeneratedLiege())
			if (realm->isInHRE() || realm->isHREEmperor() || (hreTitle && realm->getID() == hreTitle->getID()))
				return true;
		return false;
	};
	// Scope 2: the locations vanilla's 1337 HRE members own (read before filterSetup cuts them), and the configured Italian region.
	std::set<std::string> vanillaHRELand;
	if (config.republicsScope == VanillaHREItaly)
		for (const auto& tag: DiplomacyManager::getVanillaMembers(vanillaSetup.getOrganizationSetup("hre")))
			if (const auto& country = vanillaSetup.getCountries().find(tag); country != vanillaSetup.getCountries().end())
				for (const auto& location: country->second.getOwnedLocations())
					vanillaHRELand.insert(location);
	// republics_theocracies_scope: CK3's HRE by the realm left; the others by the new country's location (its capital).
	const auto inScope = [&](const std::shared_ptr<CK3::Title>& realm, const std::optional<std::string>& location) {
		switch (config.republicsScope)
		{
			case CK3HRE:
				return inCK3HRE(realm);
			case VanillaHREItaly:
				return location && (vanillaHRELand.contains(*location) || regionManager.getParentRegionName(*location) == rules.getItaly());
			case Europe:
				return location && regionManager.getParentContinentName(*location) == rules.getEurope();
			case Everywhere:
				return true;
		}
		return false;
	};

	// Splitting one off: its counties (none for a barony) leave the realm's, it leaves its liege, and the ties make it a free member of
	// the Empire, its old realm's subject or free.
	std::map<std::string, int> made; // "republic county", "theocracy barony"...
	auto members = 0;
	auto subjects = 0;
	const auto split = [&](const std::shared_ptr<CK3::Title>& title, const std::shared_ptr<CK3::Title>& realm, const std::string& kind) {
		const auto counties = title->coalesceDFCounties();
		if (!counties.empty())
		{
			auto left = realm->getOwnedDFCounties();
			for (const auto& county: counties | std::views::keys)
				left.erase(county);
			realm->setOwnedDFCounties(left);
		}
		title->grantIndependence();
		if (!counties.empty())
		{
			title->setOwnedDFCounties(counties);
			for (const auto& county: counties | std::views::values)
				if (county)
					county->setHoldingTitle(title);
		}
		std::string tie = "free";
		if (inCK3HRE(realm) && config.republicsTies != Subjects)
		{
			title->setInHRE(); // a free city or prince-bishopric of the Empire
			tie = "a member of the Empire";
			++members;
		}
		else if (config.republicsTies != Independent)
		{
			title->setGeneratedLiege(realm);
			realm->addGeneratedVassal(title);
			tie = "a subject";
			++subjects;
		}
		realms.emplace(title->getName(), title);
		++made[kind + " " + CountryManager::getTier(*title)];
		Log(LogLevel::Debug) << title->getName() << " (" << kind << ") leaves " << realm->getName() << ", " << tie << ".";
	};

	// 1. Counts and up (every choice): each held title of county rank or more whose holder is a ticked kind, under someone else's
	// realm. Landless titles (cardinals', archbishoprics) and family titles don't count.
	std::set<long long> rulers; // a ruler of a realm gets no second country
	for (const auto& realm: realms | std::views::values)
		if (realm && realm->getHolder())
			rulers.insert(realm->getHolder()->getID());
	std::vector<std::shared_ptr<CK3::Title>> candidates;
	for (const auto& [name, title]: sourceWorld.getTitleManager().getTitles())
	{
		if (!title || !title->getHolder() || title->getLevel() < CK3::LEVEL::COUNTY || realms.contains(name) || rulers.contains(title->getHolder()->getID()))
			continue;
		if (CK3::isVirtualCounty(name) || CK3::isCardinalTitle(name) || title->coalesceDFCounties().empty() || kindOf(*title).empty())
			continue;
		// Under another title of the same holder: it comes along with that one.
		if (const auto& liege = title->getDFLiege(); liege && liege->getHolder() && liege->getHolder()->getID() == title->getHolder()->getID())
			continue;
		candidates.emplace_back(title);
	}
	// The highest first, so that a republic duke goes before a republic count under him (who then leaves the duke's new country).
	std::ranges::sort(candidates, [](const std::shared_ptr<CK3::Title>& a, const std::shared_ptr<CK3::Title>& b) {
		if (a->getLevel() != b->getLevel())
			return a->getLevel() > b->getLevel();
		return a->getName() < b->getName();
	});
	std::set<std::pair<long long, long long>> done; // holder, realm
	for (const auto& title: candidates)
	{
		const auto holderID = title->getHolder()->getID();
		const auto realm = realmOf(title);
		if (!realm || !realm->getHolder() || realm->getHolder()->getID() == holderID || !done.emplace(holderID, realm->getID()).second)
			continue;
		// A republic's patricians and a theocracy's bishops stay: only those under a realm of another kind (a feudal king's) go.
		if (rules.getKind(realm->getHolderGovernment()) == kindOf(*title))
			continue;
		// One person, one country: the holder's other titles in the same realm go under the one that becomes it.
		std::vector<std::shared_ptr<CK3::Title>> own;
		for (const auto& other: candidates)
			if (other->getHolder()->getID() == holderID && realmOf(other) == realm)
				own.emplace_back(other);
		const auto subject = CK3::TitleManager::pickSubjectTitle(own);
		if (!inScope(realm, CountryManager::getCapitalLocation(*subject, provinceMapper)))
			continue;
		for (const auto& other: own)
		{
			if (other == subject)
				continue;
			if (const auto& liege = other->getDFLiege())
				liege->dropTitleFromDFVassals(other->getID());
			other->setDFLiege(subject);
			subject->addDFVassal(other);
		}
		split(subject, realm, kindOf(*subject));
		rulers.insert(holderID);
	}

	// 2. Baronies (choices 3 and 4): one per mayor or bishop (the best developed he holds), in someone else's county.
	if (config.republicsTheocracies == LeadingBaronies || config.republicsTheocracies == VanillaCount)
	{
		std::map<long long, RepublicSplit::BaronyCandidate> best; // holder -> his best barony
		std::map<std::string, std::shared_ptr<CK3::Title>> baronyRealms; // barony -> the realm it would leave
		for (const auto& [name, title]: sourceWorld.getTitleManager().getTitles())
		{
			if (!title || title->getLevel() != CK3::LEVEL::BARONY || !title->getHolder() || !title->getProvince())
				continue;
			const auto holderID = title->getHolder()->getID();
			const auto kind = kindOf(*title);
			if (kind.empty() || rulers.contains(holderID))
				continue;
			const auto& county = title->getDJLiege();
			if (!county || !county->getHolder() || county->getHolder()->getID() == holderID)
				continue;
			const auto& realm = county->getHoldingTitle();
			if (!realm || !realms.contains(realm->getName()) || (realm->getHolder() && realm->getHolder()->getID() == holderID))
				continue;
			if (rules.getKind(realm->getHolderGovernment()) == kind) // as for the counts: a republic keeps its mayors
				continue;
			// Its EU5 locations, land only (as assignLocations takes them).
			const auto& province = title->getProvince();
			std::vector<std::string> locations;
			for (const auto& location: provinceMapper.getEU5Locations(static_cast<int>(province->getID())))
				if (regionManager.locationIsValid(location) && !defaultMapParser.isSea(location) && !defaultMapParser.isLake(location) &&
					 !defaultMapParser.isImpassable(location) && !defaultMapParser.isNonOwnable(location))
					locations.emplace_back(location);
			if (locations.empty() || !inScope(realm, locations.front()))
				continue;
			const auto ownLocation = std::ranges::all_of(locations, [this](const std::string& location) {
				return provinceMapper.getCK3Provinces(location).size() == 1;
			});
			// Development as the town ranks weigh one barony (dev_weights.txt), with its county's prosperity.
			auto development = devWeightsMapper.getBaronyDevelopment(province->getProvinceSize(), province->countBuildings());
			if (province->getHoldingType().empty())
				development -= devWeightsMapper.getDevFromHolding();
			if (county->getCountyDetail())
				development += std::clamp(county->getCountyDetail()->getProsperity(), 0, 100) * devWeightsMapper.getDevFromProsperity();
			RepublicSplit::BaronyCandidate candidate{name, kind, realm->getName(), development, province->countBuildings(), ownLocation};
			Log(LogLevel::Debug) << "Candidate " << name << " (" << kind << ", " << realm->getName() << "): development " << development << ", "
										<< candidate.buildings << " building levels" << (ownLocation ? "" : ", shares its location") << ".";
			if (auto& held = best[holderID]; held.barony.empty() || candidate.development > held.development ||
														(candidate.development == held.development && candidate.barony < held.barony))
				held = candidate;
			baronyRealms.emplace(name, realm);
		}

		RepublicSplit::BaronyRules baronyRules;
		if (config.republicBaronyLimits.contains("per_liege"))
			baronyRules.perLiegeMax = rules.getPerLiegeMax();
		baronyRules.ownLocationOnly = config.republicBaronyLimits.contains("own_location");
		if (config.republicsTheocracies == LeadingBaronies)
		{
			baronyRules.minDevelopment = rules.getMinBaronyDevelopment();
			baronyRules.minBuildings = rules.getMinBaronyBuildings();
		}
		else
		{
			// Choice 4: vanilla's republics and theocracies whose capital lies on land CK3's realms take, in the scope, less those the
			// conversion has there already (the realms' and the counts' just split off).
			std::map<std::string, std::shared_ptr<CK3::Title>> landRealms; // EU5 location -> a realm that takes it
			for (const auto& realm: realms | std::views::values)
				for (const auto& county: realm->getOwnedDFCounties() | std::views::values)
					if (county)
						for (const auto& barony: county->getDJVassals() | std::views::values)
							if (barony && barony->getProvince())
								for (const auto& location: provinceMapper.getEU5Locations(static_cast<int>(barony->getProvince()->getID())))
									landRealms.emplace(location, realm);
			std::map<std::string, int> vanillaCount;
			for (const auto& country: vanillaSetup.getCountries() | std::views::values)
			{
				const auto& capital = country.getCapital();
				const auto& landRealm = landRealms.find(capital);
				if (landRealm == landRealms.end())
					continue;
				const auto& type = RepublicSplit::vanillaGovernmentType(country, setupTemplateLoader);
				if (!type || (*type != "republic" && *type != "theocracy"))
					continue;
				if ((*type == "republic" && !config.republicsKinds.contains("republics")) || (*type == "theocracy" && !config.republicsKinds.contains("theocracies")))
					continue;
				if (inScope(landRealm->second, capital))
					++vanillaCount[*type];
			}
			std::map<std::string, int> convertedCount;
			for (const auto& realm: realms | std::views::values)
				if (const auto kind = kindOf(*realm); !kind.empty() && inScope(realm, CountryManager::getCapitalLocation(*realm, provinceMapper)))
					++convertedCount[kind];
			std::map<std::string, int> quota;
			for (const auto& kind: {std::string("republic"), std::string("theocracy")})
				quota[kind] = std::max(0, vanillaCount[kind] - convertedCount[kind]);
			Log(LogLevel::Info) << "<> In the scope vanilla has " << vanillaCount["republic"] << " republics and " << vanillaCount["theocracy"]
									  << " theocracies, the conversion " << convertedCount["republic"] << " and " << convertedCount["theocracy"] << ": up to "
									  << quota["republic"] << " and " << quota["theocracy"] << " baronies.";
			baronyRules.quota = quota;
		}
		std::vector<RepublicSplit::BaronyCandidate> baronyCandidates;
		for (const auto& candidate: best | std::views::values)
			baronyCandidates.emplace_back(candidate);
		Log(LogLevel::Info) << "<> " << baronyCandidates.size() << " baronies of mayors and bishops are candidates.";
		for (const auto& barony: RepublicSplit::pickBaronies(baronyCandidates, baronyRules))
		{
			const auto& title = sourceWorld.getTitleManager().getTitles().at(barony);
			split(title, baronyRealms.at(barony), kindOf(*title));
		}
	}

	std::string summary;
	for (const auto& [what, count]: made)
		summary += " " + std::to_string(count) + " " + what + ",";
	if (!summary.empty())
		summary.pop_back();
	Log(LogLevel::Info) << "<> Split off:" << (summary.empty() ? " none" : summary) << "; " << members << " join the Empire, " << subjects << " are subjects.";
	return realms;
}

std::map<std::string, EU5::CapitalSeat> EU5::World::surveyCapitalSeats() const
{
	// Subjects aren't converted yet (convertDiplomacy comes later), so independence comes from CK3 as importSubjects reads it: a
	// CK3 liege makes a vassal, a holder's suzerain a tributary.
	std::map<std::string, CapitalSeat> seats;
	for (const auto& [tag, country]: countryManager.getCountries())
	{
		const auto& details = country->getDetails();
		if (country->isVanilla() || details.capital.empty())
			continue;
		CapitalSeat seat{tag, true, details.rank, static_cast<int>(country->getLocations().size())};
		if (const auto& title = country->getSourceTitle())
			seat.independent = !title->getGeneratedLiege() && !(title->getHolder() && title->getHolder()->getSuzerain());
		seats.emplace(details.capital, seat);
	}
	return seats;
}

const EU5::LocationMapLoader& EU5::World::loadLocationMap(const bool withRivers)
{
	if (locationMapLoaded && (locationMapHasRivers || !withRivers))
		return locationMapLoader;
	locationMapLoader.loadLocationMap(eu5FS,
		 defaultMapParser.getLocationsImageFileName(),
		 defaultMapParser.getAdjacenciesFileName(),
		 defaultMapParser.wrapsX(),
		 withRivers ? defaultMapParser.getRiversFileName() : "");
	locationMapLoaded = true;
	locationMapHasRivers = withRivers;
	return locationMapLoader;
}

void EU5::World::prepareDevelopment(const Configuration::ConfigBlock& config)
{
	// development_inputs: change weighDevelopment itself, so the towns, holy cities and everything after see them.
	mappers::DevInputs inputs;
	inputs.sizeRoot = config.developmentInputs.contains("size");
	inputs.buildingRoot = config.developmentInputs.contains("buildings");
	inputs.emptyBaronies = config.developmentInputs.contains("empty_baronies");
	if (inputs.any())
		locationManager.setDevelopmentInputs(inputs, devWeightsMapper);

	using enum Configuration::TERRAINDEV;
	using enum Configuration::DEVBALANCE;
	if (config.terrainDevelopment == Vanilla && config.developmentBalance == AsNow && config.developmentThresholds == Configuration::DEVTHRESHOLDS::Weighed)
		return; // nothing else to do: importTowns and importDevelopment weigh as before

	mappers::DevTerrainMapper terrainMapper;
	if (config.terrainDevelopment != Vanilla)
		terrainMapper.loadMappingRules("configurables/dev_terrain.txt");
	if (config.terrainDevelopment == Everywhere)
		developmentManager.overrideLandTerms(terrainMapper);
	const LocationMapLoader* map = config.terrainDevelopment == ConvertedOnly ? &loadLocationMap(true) : nullptr;
	mappers::DevBalanceMapper balanceMapper;
	if (config.developmentBalance != AsNow)
		balanceMapper.loadMappingRules("configurables/dev_balance.txt");

	// Every converted location with CK3 baronies: CK3's weighed value, vanilla's geographic value (nothing is written yet, so
	// that's vanilla's region + area + province + location terms), its province and area, and its lay of the land.
	DevelopmentBalance::Values weighed;
	DevelopmentBalance::Values vanilla;
	DevelopmentBalance::Values otherTerms; // its development in game besides the geographic terms (base, terrain, coast, rivers)
	DevelopmentBalance::Values landTerms;	 // the same, by the formula's terms only (without terrain choice 3's difference)
	DevelopmentBalance::Values terrainDifference; // terrain_development = 3
	DevelopmentBalance::Groups provinces;
	DevelopmentBalance::Groups areas;
	auto rivers = 0;
	auto lakeShores = 0;
	const auto& locationParents = regionManager.getLocationParents();
	for (const auto& [name, provincesThere]: locationManager.getSourceProvinces())
	{
		if (provincesThere.empty())
			continue;
		weighed.emplace(name, locationManager.weighDevelopment(name, devWeightsMapper));
		vanilla.emplace(name, developmentManager.getGeographicDevelopment(name, regionManager));
		if (const auto& parents = locationParents.find(name); parents != locationParents.end())
		{
			if (!parents->second.province.empty())
				provinces.emplace(name, parents->second.province);
			if (!parents->second.area.empty())
				areas.emplace(name, parents->second.area);
		}

		const auto traits = locationTemplateLoader.getTraits(name).value_or(std::map<std::string, std::string>{});
		const auto coastal = defaultMapParser.isCoastal(name);
		const auto harbor = locationTemplateLoader.getHarborSuitability(name);
		auto riverSize = 0;
		auto lakeShore = false;
		if (map)
		{
			if (const auto& index = map->getRiverIndices().find(name); index != map->getRiverIndices().end())
				riverSize = terrainMapper.getRiverSize(index->second);
			if (const auto& neighbours = map->getNeighbours().find(name); neighbours != map->getNeighbours().end())
				lakeShore = std::ranges::any_of(neighbours->second, [this](const std::string& neighbour) {
					return defaultMapParser.isLake(neighbour);
				});
			rivers += riverSize > 0;
			lakeShores += lakeShore;
		}
		double difference = 0.0;
		if (config.terrainDevelopment == ConvertedOnly)
		{
			difference = developmentManager.getTerrainDifference(terrainMapper, traits, coastal, harbor, riverSize, lakeShore);
			terrainDifference.emplace(name, difference);
		}
		landTerms.emplace(name, developmentManager.getLandTerms(traits, coastal, harbor, riverSize));
		otherTerms.emplace(name, landTerms.at(name) + difference);
	}

	// development_balance.
	DevelopmentBalance::Values balanced = weighed;
	switch (config.developmentBalance)
	{
		case AsNow:
			break;
		case Smooth:
			balanced = DevelopmentBalance::smooth(weighed, provinces, balanceMapper.getOwnShare());
			break;
		case VanillaBased:
			balanced = DevelopmentBalance::vanillaBased(weighed, vanilla, areas, balanceMapper.getDeviationFactor());
			break;
		case SmoothFloorCap:
			balanced = DevelopmentBalance::smooth(weighed, provinces, balanceMapper.getOwnShare());
			balanced = DevelopmentBalance::applyFloor(balanced, vanilla, balanceMapper.getFloor());
			balanced = DevelopmentBalance::capAndShare(balanced, otherTerms, areas, balanceMapper.getCap());
			break;
		case VanillaBasedCap:
			balanced = DevelopmentBalance::vanillaBased(weighed, vanilla, areas, balanceMapper.getDeviationFactor());
			balanced = DevelopmentBalance::capAndShare(balanced, otherTerms, areas, balanceMapper.getCap());
			break;
	}

	// What's written: the balanced value, and terrain choice 3's difference folded in. What the thresholds see: development_thresholds.
	std::map<std::string, double> written;
	std::map<std::string, double> thresholds;
	for (const auto& [name, value]: balanced)
	{
		const auto& difference = terrainDifference.find(name);
		written.emplace(name, value + (difference == terrainDifference.end() ? 0.0 : difference->second));
		thresholds.emplace(name, config.developmentThresholds == Configuration::DEVTHRESHOLDS::Written ? written.at(name) : weighed.at(name));
	}
	locationManager.setDevelopmentOverrides(written, thresholds);

	// For the log: before and after, in game terms (geographic + land terms), as tools/devstats.py measures it.
	// (written already holds terrain choice 3's difference, so both go on top of the formula's own land terms.)
	const auto describe = [&landTerms](const std::map<std::string, double>& values) {
		double sum = 0.0;
		double highest = 0.0;
		auto low = 0;
		for (const auto& [name, value]: values)
		{
			const auto inGame = std::max(0.0, value + landTerms.at(name));
			sum += inGame;
			highest = std::max(highest, inGame);
			low += inGame <= 1.0;
		}
		std::stringstream text;
		text << "mean " << (values.empty() ? 0.0 : sum / static_cast<double>(values.size())) << ", " << low << " at 1 or below, highest " << highest;
		return text.str();
	};
	if (map)
		Log(LogLevel::Info) << "<> " << rivers << " converted locations have a river, " << lakeShores << " lie on a lake shore.";
	Log(LogLevel::Info) << "<> Development of " << written.size() << " converted locations (before roads and rank): CK3's " << describe(weighed) << "; written "
							  << describe(written) << ".";
}

void EU5::World::convertCharacters(const CK3::World& sourceWorld)
{
	characterManager
		 .importRulers(countryManager.getCountries(), cultureManager, traitMapper, regionManager, localizationLoader, sourceWorld.getConversionDate(), startDate);
	characterManager.importRulerHistory(countryManager.getCountries(),
		 cultureManager,
		 traitMapper,
		 regnalNameMapper,
		 regionManager,
		 localizationLoader,
		 sourceWorld.getConversionDate(),
		 startDate);
	characterManager.importFamilies(countryManager.getCountries(),
		 sourceWorld.getCharacterManager(),
		 cultureManager,
		 traitMapper,
		 regionManager,
		 localizationLoader,
		 sourceWorld.getConversionDate(),
		 startDate);
}

void EU5::World::convertArt(const CK3::World& sourceWorld)
{
	mappers::ArtMapper artMapper;
	artMapper.loadMappingRules("configurables/art_map.txt");
	ArtManager artManager;
	artManager.importArtifacts(countryManager.getCountries(), sourceWorld.getArtifactManager(), artMapper, sourceWorld.getConversionDate(), startDate);
	worksOfArt = artManager.getWorksOfArt();
	for (const auto& [key, texts]: artManager.getLocalizations())
		localizations[key] = texts;
}

void EU5::World::convertHolySites(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	if (config.holySites == Configuration::HOLYSITES::Off)
	{
		Log(LogLevel::Info) << "<> EU5 keeps its own holy sites, per configuration.";
		return;
	}
	mappers::HolySiteMapper holySiteMapper;
	holySiteMapper.loadMappingRules("configurables/holy_sites.txt");

	// How developed CK3 left each place, whether we import development or not.
	std::map<std::string, double> developments;
	for (const auto& [name, location]: locationManager.getLocations())
		developments.emplace(name, location->getDevelopment().value_or(locationManager.weighDevelopment(name, devWeightsMapper)));

	std::map<std::string, HolySiteReligion> religions;
	for (const auto& [name, religion]: religionLoader.getAllReligions())
		religions.emplace(name, HolySiteReligion{religion.group, {}});
	for (const auto& religion: cultureManager.getNewReligions())
		religions.emplace(religion.key, HolySiteReligion{religion.group, religion.lookalike});

	holySiteManager.importHolySites(sourceWorld.getReligionManager(),
		 sourceWorld.getTitleManager(),
		 sourceWorld.getLocalizationLoader(),
		 provinceMapper,
		 locationManager.getLocations(),
		 developments,
		 cultureManager,
		 religions,
		 holySiteLoader,
		 holySiteMapper,
		 config.holySites,
		 config.holySiteCities,
		 config.holySiteBuildings);
	for (const auto& [key, texts]: holySiteManager.getLocalizations())
		localizations[key] = texts;
}

void EU5::World::convertDiplomacy(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	diplomacyManager.importSubjects(countryManager.getCountries(), startDate);
	// The hre_subjects option may bring a member's vassals and personal-union crowns into the Empire too; the choices that look at
	// land need to know how much of each country was the Empire's land in CK3. Not surveyed when nobody joins: nothing changes then.
	std::map<std::string, HRELand> hreLand;
	if (config.hreSubjects == Configuration::HRESUBJECTS::DeJure || config.hreSubjects == Configuration::HRESUBJECTS::DeJureHoles)
		hreLand = DiplomacyManager::surveyHRELand(countryManager.getCountries(), locationManager.getSourceCounties(), regionManager);
	diplomacyManager.importHRE(sourceWorld.getHRETitle(), countryManager.getCountries(), vanillaSetup.getOrganizationSetup("hre"), config.hreSubjects, hreLand);
	diplomacyManager.importCatholicChurch(countryManager.getCountries());
	switch (config.celestial)
	{
		case Configuration::CELESTIAL::Beijing:
			diplomacyManager.importMiddleKingdom(sourceWorld.getCelestialTitle(), countryManager.getCountries(), "dadu");
			break;
		case Configuration::CELESTIAL::Nanjing:
			diplomacyManager.importMiddleKingdom(sourceWorld.getCelestialTitle(), countryManager.getCountries(), "shangyuan");
			break;
		case Configuration::CELESTIAL::Canton:
			diplomacyManager.importMiddleKingdom(sourceWorld.getCelestialTitle(), countryManager.getCountries(), "guangzhou");
			break;
		case Configuration::CELESTIAL::Destroy: // No fallback location: without a CK3 emperor nobody gets the Mandate.
			diplomacyManager.importMiddleKingdom(sourceWorld.getCelestialTitle(), countryManager.getCountries());
			break;
		case Configuration::CELESTIAL::CycleCore: // Fork: the strongest takes it, measured three ways.
		case Configuration::CELESTIAL::MostLocations:
		case Configuration::CELESTIAL::MostDevelopment:
		{
			std::string strongest;
			if (!sourceWorld.getCelestialTitle()) // only measured when it's needed: a CK3 emperor goes first anyway
				strongest = DiplomacyManager::pickMandateHolder(measureMandateStrengths(sourceWorld, config.celestial));
			diplomacyManager.importMiddleKingdom(sourceWorld.getCelestialTitle(), countryManager.getCountries(), "", strongest);
			break;
		}
	}
	if (config.tribalConfederations == Configuration::TRIBALCONFEDERATIONS::Keep)
		diplomacyManager.importTribalConfederations(sourceWorld.getConfederationManager(), countryManager.getCountries(), startDate);
	diplomacyManager.importWars(countryManager.getCountries(),
		 sourceWorld.getMilitaryManager(),
		 locationManager.getSourceCounties(),
		 sourceWorld.getConversionDate(),
		 startDate);
	// Fork: middle_kingdom_members 2-4, after the wars, as nobody at war with the emperor may join.
	if (config.middleKingdom != Configuration::MIDDLEKINGDOM::Subjects)
		diplomacyManager.expandMiddleKingdom(surveyMiddleKingdomCandidates(), config.middleKingdom, startDate);
	diplomacyManager.importAlliances(countryManager.getCountries(), sourceWorld.getMilitaryManager());
	diplomacyManager.importTruces(countryManager.getCountries(), sourceWorld.getMilitaryManager(), sourceWorld.getConversionDate(), startDate);
	agreements = diplomacyManager.getAgreements();
	internationalOrganizations = diplomacyManager.getInternationalOrganizations();
	wars = diplomacyManager.getWars();
	{
		mappers::RelationMapper relationMapper;
		relationMapper.loadMappingRules("configurables/relation_map.txt");
		diplomacyManager.importRelations(countryManager.getCountries(), sourceWorld.getMilitaryManager(), relationMapper);
	}
	if (config.guelphs != Configuration::GUELPHS::None)
	{
		// Fork: the Guelphs and Ghibellines, last, as they read the HRE, subjects, alliances and relations made above.
		std::map<std::string, std::string> religionGroups;
		for (const auto& [name, religion]: religionLoader.getAllReligions())
			religionGroups.emplace(name, religion.group);
		for (const auto& religion: cultureManager.getNewReligions())
			religionGroups.emplace(religion.key, religion.group);
		mappers::ItalianFactionMapper weights;
		if (config.guelphs == Configuration::GUELPHS::Politics)
			weights.loadMappingRules("configurables/guelphs_ghibellines.txt");
		diplomacyManager.importItalianFactions(countryManager.getCountries(),
			 regionManager,
			 religionGroups,
			 vanillaFactionLand,
			 config.guelphs,
			 weights);
		internationalOrganizations = diplomacyManager.getInternationalOrganizations();
	}
	truces = diplomacyManager.getTruces();
	opinions = diplomacyManager.getOpinions();
	rivalries = diplomacyManager.getRivalries();
}

std::map<std::string, double> EU5::World::measureMandateStrengths(const CK3::World& sourceWorld, const Configuration::CELESTIAL celestial) const
{
	// Only independent converted countries may take the Mandate: EU5's leader isn't anyone's subject, and vanilla countries outside
	// CK3's map are none of CK3's business.
	const auto& overlords = diplomacyManager.getOverlords();
	const auto& core = sourceWorld.getSituationManager().getDynasticCycleCounties();
	const auto& sourceCounties = locationManager.getSourceCounties(); // location -> its CK3 county
	const auto& locations = locationManager.getLocations();
	if (celestial == Configuration::CELESTIAL::CycleCore && core.empty())
		Log(LogLevel::Warning) << "The save has no dynastic cycle with core counties. Nobody takes the Mandate of Heaven.";

	std::map<std::string, double> strengths;
	for (const auto& [tag, country]: countryManager.getCountries())
	{
		if (country->isVanilla() || overlords.contains(tag) || country->getLocations().empty())
			continue;
		double strength = 0.0;
		if (celestial == Configuration::CELESTIAL::CycleCore)
		{
			// Locations whose CK3 county is in the cycle's core: "counties held there", in EU5's finer grain.
			for (const auto& location: country->getLocations())
				if (const auto& county = sourceCounties.find(location); county != sourceCounties.end() && county->second && core.contains(county->second->getName()))
					strength += 1.0;
		}
		else
		{
			const auto& region = regionManager.getParentRegionName(country->getDetails().capital);
			if (!region || !DiplomacyManager::CHINA_REGIONS.contains(*region))
				continue;
			if (celestial == Configuration::CELESTIAL::MostLocations)
				strength = static_cast<double>(country->getLocations().size());
			else // MostDevelopment: the same development the holy sites and town ranks use, imported or not
				for (const auto& name: country->getLocations())
					if (const auto& location = locations.find(name); location != locations.end())
						strength += location->second->getDevelopment().value_or(locationManager.weighDevelopment(name, devWeightsMapper));
		}
		if (strength > 0.0)
			strengths.emplace(tag, strength);
	}
	if (const auto& strongest = DiplomacyManager::pickMandateHolder(strengths); !strongest.empty())
		Log(LogLevel::Info) << "<> " << strengths.size() << " countries could claim the Mandate; " << strongest << " is the strongest, at " << strengths.at(strongest)
								  << ".";
	return strengths;
}

std::map<std::string, EU5::DiplomacyManager::MiddleKingdomCandidate> EU5::World::surveyMiddleKingdomCandidates() const
{
	std::map<std::string, std::string> religionGroups;
	for (const auto& [name, religion]: religionLoader.getAllReligions())
		religionGroups.emplace(name, religion.group);
	for (const auto& religion: cultureManager.getNewReligions())
		religionGroups.emplace(religion.key, religion.group);
	std::map<std::string, std::vector<std::string>> cultureGroups;
	for (const auto& [name, culture]: cultureLoader.getCultures())
		cultureGroups.emplace(name, culture.getCultureGroups());
	for (const auto& culture: cultureManager.getNewCultures())
		cultureGroups.emplace(culture.key, culture.cultureGroups);

	const auto& overlords = diplomacyManager.getOverlords();
	std::map<std::string, DiplomacyManager::MiddleKingdomCandidate> candidates;
	for (const auto& [tag, country]: countryManager.getCountries())
	{
		if (country->isVanilla() || country->getLocations().empty())
			continue; // Vanilla countries outside CK3's map keep vanilla's memberships, if any survive.
		const auto& details = country->getDetails();
		DiplomacyManager::MiddleKingdomCandidate candidate;
		candidate.capitalRegion = regionManager.getParentRegionName(details.capital).value_or("");
		candidate.capitalContinent = regionManager.getParentContinentName(details.capital).value_or("");
		candidate.independent = !overlords.contains(tag);
		candidate.rank = details.rank;
		if (const auto& groups = cultureGroups.find(details.culture); groups != cultureGroups.end())
			candidate.cultureGroups.insert(groups->second.begin(), groups->second.end());
		if (const auto& group = religionGroups.find(details.religion); group != religionGroups.end())
			candidate.religionGroup = group->second;
		candidates.emplace(tag, candidate);
	}
	return candidates;
}

void EU5::World::findPlayerTag(const CK3::World& sourceWorld)
{
	if (const auto& playerTitle = sourceWorld.getPlayerTitle())
		if (const auto& tag = titleTagMapper.getRegisteredTitleTags().find(*playerTitle);
			 tag != titleTagMapper.getRegisteredTitleTags().end() && countries.contains(tag->second))
		{
			playerTag = tag->second;
			Log(LogLevel::Info) << "<> The player's " << *playerTitle << " is " << playerTag << ".";
		}
}
