#include "EU5World.h"
#include "CharacterManager/CK3Character.h"
#include "DevBalanceMapper/DevBalanceMapper.h"
#include "DevTerrainMapper/DevTerrainMapper.h"
#include "DevelopmentManager/DevelopmentBalance.h"
#include "LocationManager/PopulationBalance.h"
#include "PopulationWeightsMapper/PopulationWeightsMapper.h"
#include "Log.h"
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
	const auto& keptTags = vanillaSetup.filterSetup(convertedLocations, reservedTags);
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

	convertArt(sourceWorld);
	convertHolySites(sourceWorld, config);
	convertDiplomacy(sourceWorld, config);
	armyManager.importArmies(countryManager.getCountries(), sourceWorld.getMilitaryManager());
	characters = characterManager.getCharacters();
	dynasties = characterManager.getDynasties();

	findPlayerTag(sourceWorld);
}

void EU5::World::convertCountries(const CK3::World& sourceWorld, const Configuration::ConfigBlock& config)
{
	// Countries need their locations and pops before they are dressed: the capital comes from them, and so do culture and religion
	// where the ruler has none.
	countryManager.importCK3Realms(sourceWorld.getIndependentTitles(), titleTagMapper, provinceMapper);
	locationManager.assignLocations(countryManager.getCountries(), provinceMapper, regionManager, defaultMapParser);
	countryManager.dropLandless();
	locationManager.importPops(vanillaSetup.getPops(), cultureManager, regionManager, config.cultures == Configuration::CULTURES::Vanilla);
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
