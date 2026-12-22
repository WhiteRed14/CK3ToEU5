#include "VanillaSetupLoader.h"
#include "CommonFunctions.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <fstream>
#include <functional>
#include <ranges>
#include <sstream>

void EU5::VanillaSetupLoader::loadVanillaSetup(const commonItems::ModFilesystem& modFS, const std::string& setupFolder)
{
	Log(LogLevel::Info) << "-> Loading vanilla setup from " << setupFolder << ".";
	loadFile(modFS, setupFolder, "10_countries.txt", &VanillaSetupLoader::loadCountries);
	loadFile(modFS, setupFolder, "05_characters.txt", &VanillaSetupLoader::loadCharacters);
	loadFile(modFS, setupFolder, "06_pops.txt", &VanillaSetupLoader::loadPops);
	loadFile(modFS, setupFolder, "07_cities_and_buildings.txt", &VanillaSetupLoader::loadCitiesAndBuildings);
	loadFile(modFS, setupFolder, "12_diplomacy.txt", &VanillaSetupLoader::loadDiplomacy);
	loadFile(modFS, setupFolder, "13_religion.txt", &VanillaSetupLoader::loadReligiousBuildings);
	loadFile(modFS, setupFolder, "15_international_organizations.txt", &VanillaSetupLoader::loadInternationalOrganizations);
	loadFile(modFS, setupFolder, "23_colonies.txt", &VanillaSetupLoader::loadColonies);
	loadFile(modFS, setupFolder, "27_armies.txt", &VanillaSetupLoader::loadArmies);
	loadFile(modFS, setupFolder, "14_development.txt", &VanillaSetupLoader::loadDevelopment);
	loadFile(modFS, setupFolder, "11_art.txt", &VanillaSetupLoader::loadArt);
	loadFile(modFS, setupFolder, "16_wars.txt", &VanillaSetupLoader::loadWars);
	loadFile(modFS, setupFolder, "18_opinions.txt", &VanillaSetupLoader::loadOpinions);
	loadFile(modFS, setupFolder, "20_rivals.txt", &VanillaSetupLoader::loadRivals);
	loadFile(modFS, setupFolder, "25_area_preferences.txt", &VanillaSetupLoader::loadAreaPreferences);
	loadFile(modFS, setupFolder, "26_ai_personalities.txt", &VanillaSetupLoader::loadAIPersonalities);

	Log(LogLevel::Info) << "<> Vanilla setup has " << countries.size() << " countries, " << characters.size() << " characters, " << pops.size()
							  << " populated locations, " << buildings.size() << " buildings, " << diplomacy.size() << " diplomatic relations and "
							  << internationalOrganizations.size() << " international organizations.";
}

void EU5::VanillaSetupLoader::loadFile(const commonItems::ModFilesystem& modFS,
	 const std::string& setupFolder,
	 const std::string& fileName,
	 void (VanillaSetupLoader::*loader)(std::istream&))
{
	const auto& file = modFS.GetActualFileLocation(setupFolder + "/" + fileName);
	if (!file)
	{
		Log(LogLevel::Warning) << "There is no " << setupFolder << "/" << fileName << ". Vanilla will have none of what it should say.";
		return;
	}
	std::ifstream fileStream(*file);
	if (!fileStream.is_open())
	{
		Log(LogLevel::Warning) << "Could not open " << file->string() << ". Vanilla will have none of what it should say.";
		return;
	}
	commonItems::absorbBOM(fileStream);
	(this->*loader)(fileStream);
}

void EU5::VanillaSetupLoader::parseManager(std::istream& theStream, const std::string& managerKey)
{
	registerKeyword(managerKey, [this](std::istream& theStream) {
		entryParser.parseStream(theStream);
	});
	parseSetup(theStream);
}

void EU5::VanillaSetupLoader::parseCountries(std::istream& theStream)
{
	registerKeyword("countries", [this](std::istream& theStream) {
		countriesParser.parseStream(theStream);
	});
	countriesParser.registerKeyword("countries", [this](std::istream& theStream) {
		entryParser.parseStream(theStream);
	});
	countriesParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	parseSetup(theStream);
}

void EU5::VanillaSetupLoader::parseSetup(std::istream& theStream)
{
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	parseStream(theStream);
	clearRegisteredKeywords();
	countriesParser.clearRegisteredKeywords();
	entryParser.clearRegisteredKeywords();
	buildingParser.clearRegisteredKeywords();
}

std::optional<EU5::VanillaBlock> EU5::VanillaSetupLoader::readBlock(const std::string& what, const std::string& key, std::istream& theStream)
{
	VanillaBlock block(theStream);
	if (block.foundScalar())
	{
		Log(LogLevel::Warning) << "Vanilla " << what << " " << key << " is not a block (" << *block.getScalar() << "). Ignoring.";
		return std::nullopt;
	}
	return block;
}

void EU5::VanillaSetupLoader::loadCountries(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& tag, std::istream& theStream) {
		VanillaCountry country(theStream);
		if (country.foundScalar())
		{
			Log(LogLevel::Warning) << "Vanilla country " << tag << " is not a block (" << *country.getScalar() << "). Ignoring.";
			return;
		}
		countries[tag] = country;
	});
	parseCountries(theStream);
}

void EU5::VanillaSetupLoader::loadCharacters(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& key, std::istream& theStream) {
		if (const auto& block = readBlock("character", key, theStream); block)
			characters.emplace_back(key, *block);
	});
	parseManager(theStream, "character_db");
}

void EU5::VanillaSetupLoader::loadPops(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& location, std::istream& theStream) {
		if (const auto& block = readBlock("pops for", location, theStream); block)
			pops[location] = *block;
	});
	parseManager(theStream, "locations");
}

void EU5::VanillaSetupLoader::loadCitiesAndBuildings(std::istream& theStream)
{
	registerKeyword("locations", [this](std::istream& theStream) {
		entryParser.parseStream(theStream);
	});
	registerKeyword("building_manager", [this](std::istream& theStream) {
		buildingParser.parseStream(theStream);
	});
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& location, std::istream& theStream) {
		if (const auto& block = readBlock("location setup for", location, theStream); block)
			locationSetups[location] = *block;
	});
	buildingParser.registerRegex(commonItems::catchallRegex, [this](const std::string& buildingType, std::istream& theStream) {
		if (const auto& block = readBlock("building", buildingType, theStream); block)
			buildings.emplace_back(buildingType, *block);
	});
	parseSetup(theStream);
}

void EU5::VanillaSetupLoader::loadReligiousBuildings(std::istream& theStream)
{
	// building_manager has the seats of cardinals, religion_manager the timed modifiers and saints of each religion.
	registerKeyword("building_manager", [this](std::istream& theStream) {
		buildingParser.parseStream(theStream);
	});
	registerKeyword("religion_manager", [this](std::istream& theStream) {
		entryParser.parseStream(theStream);
	});
	buildingParser.registerRegex(commonItems::catchallRegex, [this](const std::string& buildingType, std::istream& theStream) {
		if (const auto& block = readBlock("building", buildingType, theStream); block)
			religiousBuildings.emplace_back(buildingType, *block);
	});
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& religion, std::istream& theStream) {
		if (const auto& block = readBlock("religion", religion, theStream); block)
			religions.emplace_back(religion, *block);
	});
	parseSetup(theStream);
}

void EU5::VanillaSetupLoader::loadDiplomacy(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& relationType, std::istream& theStream) {
		if (const auto& block = readBlock("diplomatic relation", relationType, theStream); block)
			diplomacy.emplace_back(relationType, *block);
	});
	parseManager(theStream, "diplomacy_manager");
}

void EU5::VanillaSetupLoader::loadInternationalOrganizations(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& key, std::istream& theStream) {
		if (const auto& block = readBlock("international organization", key, theStream); block)
		{
			internationalOrganizations.emplace_back(*block);
			if (const auto& type = block->getValue("type"); type)
				organizationSetups.emplace(*type, *block);
		}
	});
	parseManager(theStream, "international_organization_manager");
}

std::optional<EU5::VanillaBlock> EU5::VanillaSetupLoader::getOrganizationSetup(const std::string& type) const
{
	if (const auto& setupItr = organizationSetups.find(type); setupItr != organizationSetups.end())
		return setupItr->second;
	return std::nullopt;
}

void EU5::VanillaSetupLoader::loadColonies(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& province, std::istream& theStream) {
		if (const auto& block = readBlock("colony claim on", province, theStream); block)
			colonies.emplace_back(province, *block);
	});
	parseManager(theStream, "colony_manager");
}

void EU5::VanillaSetupLoader::loadArmies(std::istream& theStream)
{
	// Only the units. 27_armies also has siege_manager and the sieged locations; the one vanilla siege is at Tlemcen, which is in
	// CK3's map, so whatever CK3 says goes there instead.
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& unitType, std::istream& theStream) {
		if (const auto& block = readBlock("unit", unitType, theStream); block)
			armies.emplace_back(unitType, *block);
	});
	parseManager(theStream, "unit_manager");
}

std::map<std::string, std::set<std::string>> EU5::VanillaSetupLoader::inheritRemnants(const std::map<std::string, std::string>& convertedOwners,
	 const std::set<std::string>& reservedTags,
	 const RegionManager& regionManager)
{
	// Who holds how much of each area in CK3.
	std::map<std::string, std::map<std::string, int>> areaHolders; // area -> CK3 country -> locations
	for (const auto& [location, owner]: convertedOwners)
		if (const auto& area = regionManager.getParentAreaName(location))
			++areaHolders[*area][owner];

	std::map<std::string, std::set<std::string>> inheritances;
	for (auto& [tag, country]: countries)
	{
		const auto& owned = country.getOwnedLocations();
		std::set<std::string> remnant;
		for (const auto& location: owned)
			if (!convertedOwners.contains(location))
				remnant.emplace(location);
		if (remnant.empty())
			continue;
		const auto& heir = pickHeir(tag, owned, convertedOwners, reservedTags.contains(tag));
		if (!heir)
			continue;

		// The heir takes what lies in its own areas, and in areas CK3 has nobody in. The rest goes to whoever holds most of its area.
		std::map<std::string, std::set<std::string>> bequests; // CK3 country -> locations
		for (const auto& location: remnant)
		{
			auto taker = *heir;
			if (const auto& area = regionManager.getParentAreaName(location); area)
				if (const auto& holdersItr = areaHolders.find(*area); holdersItr != areaHolders.end() && !holdersItr->second.contains(*heir))
					taker = std::ranges::max_element(holdersItr->second, {}, [](const auto& entry) {
						return entry.second;
					})->first;
			bequests[taker].emplace(location);
		}

		country.removeLocations(remnant);
		bequeathedTags.emplace(tag);
		for (const auto& [taker, locations]: bequests)
		{
			Log(LogLevel::Debug) << tag << " leaves " << locations.size() << " locations beyond CK3's map to " << taker << ".";
			heirTags.emplace(taker);
			inheritances[taker].insert(locations.begin(), locations.end());
		}
		// Its buildings on a remnant location pass to whoever took the location.
		for (auto& building: buildings | std::views::values)
			if (const auto& location = building.getValue("location");
				 location && remnant.contains(*location) && building.getValue("tag") && *building.getValue("tag") == tag)
				for (const auto& [taker, locations]: bequests)
					if (locations.contains(*location))
						building.setValue("tag", taker);
	}
	auto inherited = 0;
	for (const auto& locations: inheritances | std::views::values)
		inherited += static_cast<int>(locations.size());
	Log(LogLevel::Info) << "<> " << bequeathedTags.size() << " vanilla countries leave " << inherited << " locations beyond CK3's map to " << inheritances.size()
							  << " CK3 countries.";
	return inheritances;
}

std::optional<std::string> EU5::VanillaSetupLoader::pickHeir(const std::string& tag,
	 const std::set<std::string>& ownedLocations,
	 const std::map<std::string, std::string>& convertedOwners,
	 const bool tagTaken)
{
	std::map<std::string, int> takenBy; // CK3 country -> how much of it
	auto taken = 0;
	for (const auto& location: ownedLocations)
		if (const auto& ownerItr = convertedOwners.find(location); ownerItr != convertedOwners.end())
		{
			++takenBy[ownerItr->second];
			++taken;
		}
	// A vanilla country CK3 took no more than half of stands on the rest, and has no heir. One that lost more leaves the rest to an
	// heir, and so does one whose tag a CK3 realm takes, whatever it lost.
	if (!tagTaken && taken * 2 <= static_cast<int>(ownedLocations.size()))
		return std::nullopt;
	if (takenBy.empty()) // Its tag went to a CK3 realm that holds none of its land. That realm is its heir all the same: it is that country now.
		return tagTaken ? std::optional(tag) : std::nullopt;
	return std::ranges::max_element(takenBy, {}, [](const auto& entry) {
		return entry.second;
	})->first;
}

std::set<std::string> EU5::VanillaSetupLoader::filterSetup(const std::set<std::string>& convertedLocations,
	 const std::set<std::string>& reservedTags,
	 const std::set<std::string>& keptBuildingTags)
{
	Log(LogLevel::Info) << "-> Cutting CK3's lands out of the vanilla setup.";

	const auto& keptTags = filterCountries(convertedLocations, reservedTags, keptBuildingTags);
	filterLocations(convertedLocations);
	filterPossessions(keptTags, convertedLocations);
	filterDiplomacy(keptTags);
	filterCharacters(keptTags);

	Log(LogLevel::Info) << "<> " << countries.size() << " vanilla countries, " << characters.size() << " characters, " << pops.size()
							  << " populated locations and " << internationalOrganizations.size() << " international organizations remain outside CK3's map.";
	return keptTags;
}

std::set<std::string> EU5::VanillaSetupLoader::filterCountries(const std::set<std::string>& convertedLocations,
	 const std::set<std::string>& reservedTags,
	 const std::set<std::string>& keptBuildingTags)
{
	// Whoever owned land and owns nothing outside CK3's map is gone, and so is whoever's tag a CK3 realm takes.
	// Land merely controlled or claimed doesn't keep a country alive.
	std::set<std::string> keptTags;
	for (auto countryItr = countries.begin(); countryItr != countries.end();)
	{
		auto& [tag, country] = *countryItr;
		// A country that never owned land (mercenaries, banks and such) isn't gone for owning none now. One that left its remnant to an
		// heir did own some.
		const auto hadLand = country.hasOwnedLocations() || bequeathedTags.contains(tag);
		// A landless country of the building type (a bank, a Japanese clan) lives in its capital, and goes when CK3 takes that. The
		// other landless ones stay wherever their capital is.
		const auto isBuilding = std::ranges::any_of(country.getItems(), [](const auto& item) {
			return item.first == "type" && item.second == "= building";
		});
		// Fork (plan 2): a building country EU5World keeps (banks_hansa, japanese_clans) stays at home in CK3's land.
		const auto keptBuilding = isBuilding && !hadLand && keptBuildingTags.contains(tag) && !reservedTags.contains(tag);
		const auto homeTaken = isBuilding && !hadLand && !keptBuilding && convertedLocations.contains(country.getCapital());
		const auto capital = country.getCapital();
		country.removeLocations(convertedLocations);
		if (keptBuilding)
			country.setCapital(capital); // removeLocations dropped it with CK3's land
		if (reservedTags.contains(tag) || homeTaken || (hadLand && !country.hasOwnedLocations()))
		{
			// Gone from the map, but EU5 still knows the tag and wants a government for it. A CK3 realm with the tag sets it up itself.
			if (!reservedTags.contains(tag))
			{
				country.makeAbsent();
				absentCountries.emplace(tag, country);
			}
			countryItr = countries.erase(countryItr);
		}
		else
		{
			keptTags.emplace(tag);
			++countryItr;
		}
	}
	return keptTags;
}

void EU5::VanillaSetupLoader::filterLocations(const std::set<std::string>& convertedLocations)
{
	// Locations CK3 took over get their pops and towns from CK3.
	std::erase_if(pops, [&convertedLocations](const auto& pop) {
		return convertedLocations.contains(pop.first);
	});
	std::erase_if(locationSetups, [&convertedLocations](const auto& locationSetup) {
		return convertedLocations.contains(locationSetup.first);
	});
}

bool EU5::VanillaSetupLoader::isOutsideCK3(const VanillaBlock& block, const std::set<std::string>& convertedLocations)
{
	const auto& location = block.getValue("location");
	return !location || !convertedLocations.contains(*location);
}

bool EU5::VanillaSetupLoader::belongsToKept(const VanillaBlock& block,
	 const std::string& tagKey,
	 const std::set<std::string>& keptTags,
	 const std::set<std::string>& convertedLocations)
{
	const auto& tag = block.getValue(tagKey);
	return tag && keptTags.contains(*tag) && isOutsideCK3(block, convertedLocations);
}

void EU5::VanillaSetupLoader::filterPossessions(const std::set<std::string>& keptTags, const std::set<std::string>& convertedLocations)
{
	// Buildings, colonies and armies need both their country and their place. An heir is no vanilla country, but the buildings it
	// inherited beyond CK3's map stay as well.
	std::erase_if(buildings, [this, &keptTags, &convertedLocations](const auto& building) {
		if (const auto& tag = building.second.getValue("tag"); tag && heirTags.contains(*tag))
			return !isOutsideCK3(building.second, convertedLocations);
		return !belongsToKept(building.second, "tag", keptTags, convertedLocations);
	});
	std::erase_if(religiousBuildings, [&keptTags, &convertedLocations](const auto& building) {
		return !belongsToKept(building.second, "tag", keptTags, convertedLocations);
	});
	std::erase_if(colonies, [&keptTags, &convertedLocations](const auto& colony) {
		return !belongsToKept(colony.second, "tag", keptTags, convertedLocations);
	});
	std::erase_if(armies, [&keptTags, &convertedLocations](const auto& army) {
		return !belongsToKept(army.second, "country", keptTags, convertedLocations);
	});
}

bool EU5::VanillaSetupLoader::bothSidesKept(const VanillaBlock& relation, const std::set<std::string>& keptTags)
{
	const auto& first = relation.getValue("first");
	const auto& second = relation.getValue("second");
	return first && second && keptTags.contains(*first) && keptTags.contains(*second);
}

void EU5::VanillaSetupLoader::filterDiplomacy(const std::set<std::string>& keptTags)
{
	// Relations, opinions and rivalries need both sides. Wars need everyone who fights in them.
	for (auto* relations: {&diplomacy, &opinions, &rivals})
		std::erase_if(*relations, [&keptTags](const auto& relation) {
			return !bothSidesKept(relation.second, keptTags);
		});
	std::erase_if(wars, [&keptTags](const auto& war) {
		return std::ranges::any_of(war.second.findValuesDeep({"country"}), [&keptTags](const std::string& participant) {
			return !keptTags.contains(participant);
		});
	});
	std::erase_if(areaPreferences, [&keptTags](const auto& preference) {
		return !keptTags.contains(preference.first);
	});
	std::erase_if(aiPersonalities, [&keptTags](const auto& personality) {
		return !keptTags.contains(personality.first);
	});

	// Organizations we keep only if all of their members and their leader are still around. Half an organization is worse than none,
	// and the ones that matter in CK3's lands (HRE, the Church, the Middle Kingdom) we build ourselves anyway.
	std::erase_if(internationalOrganizations, [&keptTags](const VanillaBlock& organization) {
		auto members = organization.findValuesDeep({"leader"});
		for (const auto& [key, raw]: organization.getItems())
			if (key == "members")
			{
				std::stringstream membersStream(raw);
				for (const auto& member: commonItems::getStrings(membersStream))
					members.emplace_back(member);
			}
		return std::ranges::any_of(members, [&keptTags](const std::string& member) {
			return !keptTags.contains(member);
		});
	});
}

void EU5::VanillaSetupLoader::filterCharacters(const std::set<std::string>& keptTags)
{
	// Who of the survivors needs whom? A ruler from a dynasty whose homeland CK3 took (Magnus of Sweden ruling Greenland) stays,
	// and serves the country that needs him. So do the leaders of surviving armies.
	std::map<std::string, std::string> neededBy; // character -> tag
	const std::set<std::string> characterKeys{"ruler", "heir", "consort", "regent", "character"};
	for (const auto& [tag, country]: countries)
		for (const auto& character: VanillaBlock::findValuesDeep(country.getItems(), characterKeys))
			neededBy.emplace(character, tag);
	for (const auto& army: armies | std::views::values)
		if (const auto& country = army.getValue("country"); country)
			for (const auto& leader: army.findValuesDeep({"leader"}))
				neededBy.emplace(leader, *country);
	for (const auto& organization: internationalOrganizations)
		if (const auto& leader = organization.getValue("leader"); leader)
			for (const auto& character: organization.findValuesDeep(characterKeys))
				neededBy.emplace(character, *leader);

	std::set<std::string> droppedCharacters;
	std::erase_if(characters, [&keptTags, &neededBy, &droppedCharacters](auto& character) {
		const auto& tag = character.second.getValue("tag");
		if (tag && keptTags.contains(*tag))
			return false;
		if (const auto& needed = neededBy.find(character.first); needed != neededBy.end())
		{
			character.second.setValue("tag", needed->second);
			return false;
		}
		droppedCharacters.emplace(character.first);
		return true;
	});

	// Whoever stays must not name a father, mother or spouse we dropped.
	for (auto& character: characters | std::views::values)
		for (const auto& relation: {"father", "mother", "spouse"})
			for (const auto& relative: character.getValues(relation))
				if (droppedCharacters.contains(relative))
					character.removeItemsWithValue(relation, relative);

	// A work of art stays, without its artist if we dropped them.
	for (auto& work: art | std::views::values)
		for (const auto& artist: work.getValues("artist"))
			if (droppedCharacters.contains(artist))
				work.removeItemsWithValue("artist", artist);

	// Saints need both their person and the country that venerates them. The religions' timed modifiers stay as they are.
	for (auto& religion: religions | std::views::values)
		religion.removeItemsIf([&keptTags, &droppedCharacters](const std::string& key, const VanillaBlock& saint) {
			if (key != "saint")
				return false;
			const auto& character = saint.getValue("character");
			const auto& country = saint.getValue("country");
			return !character || droppedCharacters.contains(*character) || !country || !keptTags.contains(*country);
		});
}

void EU5::VanillaSetupLoader::loadDevelopment(std::istream& theStream)
{
	registerKeyword("development", [this](const std::string& key, std::istream& theStream) {
		if (const auto& block = readBlock("development", key, theStream); block)
			development = *block;
	});
	parseSetup(theStream);
}

void EU5::VanillaSetupLoader::loadArt(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& artType, std::istream& theStream) {
		if (const auto& block = readBlock("work of art", artType, theStream); block)
			art.emplace_back(artType, *block);
	});
	parseManager(theStream, "work_of_art_manager");
}

void EU5::VanillaSetupLoader::loadWars(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& warType, std::istream& theStream) {
		if (const auto& block = readBlock("war", warType, theStream); block)
			wars.emplace_back(warType, *block);
	});
	parseManager(theStream, "war_manager");
}

void EU5::VanillaSetupLoader::loadOpinions(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& opinionType, std::istream& theStream) {
		if (const auto& block = readBlock("opinion", opinionType, theStream); block)
			opinions.emplace_back(opinionType, *block);
	});
	parseManager(theStream, "diplomacy_manager");
}

void EU5::VanillaSetupLoader::loadRivals(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& rivalType, std::istream& theStream) {
		if (const auto& block = readBlock("rivalry", rivalType, theStream); block)
			rivals.emplace_back(rivalType, *block);
	});
	parseManager(theStream, "diplomacy_manager");
}

void EU5::VanillaSetupLoader::loadAreaPreferences(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& tag, std::istream& theStream) {
		if (const auto& block = readBlock("area preferences for", tag, theStream); block)
			areaPreferences[tag] = *block;
	});
	parseCountries(theStream);
}

void EU5::VanillaSetupLoader::loadAIPersonalities(std::istream& theStream)
{
	entryParser.registerRegex(commonItems::catchallRegex, [this](const std::string& tag, std::istream& theStream) {
		if (const auto& block = readBlock("AI personality for", tag, theStream); block)
			aiPersonalities[tag] = *block;
	});
	parseCountries(theStream);
}
