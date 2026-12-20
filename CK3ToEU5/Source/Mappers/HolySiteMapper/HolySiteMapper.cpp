#include "HolySiteMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "StringUtils.h"
#include <algorithm>
#include <ranges>

void mappers::HolySiteMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing holy site rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << links.size() << " holy site type rules and " << buildings.size() << " holy building rules loaded.";
}

void mappers::HolySiteMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::HolySiteMapper::registerKeys()
{
	registerKeyword("importance", [this](std::istream& theStream) {
		parser importanceParser;
		importanceParser.registerKeyword("holy_site", [this](std::istream& stream) {
			holySiteImportance = commonItems::getInt(stream);
		});
		importanceParser.registerKeyword("eminent", [this](std::istream& stream) {
			eminentImportance = commonItems::getInt(stream);
		});
		importanceParser.registerKeyword("relics", [this](std::istream& stream) {
			int rarity = 0;
			int bonus = 0;
			parser relicParser;
			relicParser.registerKeyword("rarity", [&rarity](std::istream& relicStream) {
				rarity = commonItems::getInt(relicStream);
			});
			relicParser.registerKeyword("add", [&bonus](std::istream& relicStream) {
				bonus = commonItems::getInt(relicStream);
			});
			relicParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
			relicParser.parseStream(stream);
			if (rarity > 0 && bonus != 0)
				relicBonuses.emplace_back(rarity, bonus);
		});
		importanceParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		importanceParser.parseStream(theStream);
	});
	registerKeyword("holy_city", [this](std::istream& theStream) {
		parser cityParser;
		cityParser.registerKeyword("rank", [this](std::istream& stream) {
			cityRanks.insert(commonItems::getString(stream));
		});
		cityParser.registerKeyword("eminent_development", [this](std::istream& stream) {
			eminentCityDevelopment = commonItems::getDouble(stream);
		});
		cityParser.registerKeyword("holy_site_development", [this](std::istream& stream) {
			holySiteCityDevelopment = commonItems::getDouble(stream);
		});
		cityParser.registerKeyword("name", [this](std::istream& stream) {
			for (const auto& [language, name]: commonItems::assignments(stream).getAssignments())
				cityNames[language] = commonItems::remQuotes(name);
		});
		cityParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		cityParser.parseStream(theStream);
	});
	registerKeyword("keep_gods", [this](std::istream& theStream) {
		keepGods = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("location", [this](std::istream& theStream) {
		std::string ck3Site;
		std::string eu5Location;
		parser locationParser;
		locationParser.registerKeyword("ck3", [&ck3Site](std::istream& stream) {
			ck3Site = commonItems::getString(stream);
		});
		locationParser.registerKeyword("eu5", [&eu5Location](std::istream& stream) {
			eu5Location = commonItems::getString(stream);
		});
		locationParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		locationParser.parseStream(theStream);
		if (!ck3Site.empty() && !eu5Location.empty())
			locations[ck3Site] = eu5Location;
	});
	registerKeyword("link", [this](std::istream& theStream) {
		HolySiteTypeLink link;
		parser linkParser;
		linkParser.registerKeyword("eu5", [&link](std::istream& stream) {
			link.eu5Type = commonItems::getString(stream);
		});
		linkParser.registerKeyword("ck3", [&link](std::istream& stream) {
			link.ck3Sites.emplace_back(commonItems::getString(stream));
		});
		linkParser.registerKeyword("religion", [&link](std::istream& stream) {
			link.religions.insert(commonItems::getString(stream));
		});
		linkParser.registerKeyword("group", [&link](std::istream& stream) {
			link.groups.insert(commonItems::getString(stream));
		});
		linkParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		linkParser.parseStream(theStream);
		if (!link.eu5Type.empty())
			links.emplace_back(link);
	});
	registerKeyword("shared", [this](std::istream& theStream) {
		SharedHolySiteType shared;
		parser sharedParser;
		sharedParser.registerKeyword("eu5", [&shared](std::istream& stream) {
			shared.eu5Type = commonItems::getString(stream);
		});
		sharedParser.registerKeyword("type", [&shared](std::istream& stream) {
			shared.types.insert(commonItems::getString(stream));
		});
		sharedParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		sharedParser.parseStream(theStream);
		if (!shared.eu5Type.empty() && shared.types.size() > 1)
			sharedTypes.emplace_back(shared);
	});
	registerKeyword("building", [this](std::istream& theStream) {
		HolySiteBuilding building;
		parser buildingParser;
		buildingParser.registerKeyword("ck3", [&building](std::istream& stream) {
			building.ck3Building = commonItems::getString(stream);
		});
		buildingParser.registerKeyword("importance", [&building](std::istream& stream) {
			building.importance = std::clamp(commonItems::getInt(stream), 1, 5);
		});
		buildingParser.registerKeyword("group", [&building](std::istream& stream) {
			building.groups.insert(commonItems::getString(stream));
		});
		buildingParser.registerKeyword("type", [&building](std::istream& stream) {
			building.eu5Type = commonItems::getString(stream);
		});
		buildingParser.registerKeyword("named", [&building](std::istream& stream) {
			building.named = commonItems::getString(stream) == "yes";
		});
		buildingParser.registerKeyword("everywhere", [&building](std::istream& stream) {
			building.everywhere = commonItems::getString(stream) == "yes";
		});
		buildingParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		buildingParser.parseStream(theStream);
		if (!building.ck3Building.empty())
			buildings[building.ck3Building] = building;
	});
	registerKeyword("building_name", [this](std::istream& theStream) {
		HolySiteBuildingName name;
		parser nameParser;
		nameParser.registerKeyword("type", [&name](std::istream& stream) {
			name.types.insert(commonItems::getString(stream));
		});
		nameParser.registerRegex(commonItems::catchallRegex, [&name](const std::string& language, std::istream& stream) {
			name.names[language] = commonItems::remQuotes(commonItems::getString(stream));
		});
		nameParser.parseStream(theStream);
		if (!name.names.empty())
			buildingNames.emplace_back(name);
	});
	registerKeyword("default", [this](std::istream& theStream) {
		defaultType = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

int mappers::HolySiteMapper::getImportance(const bool eminent, const int relicRarity) const
{
	auto importance = eminent ? eminentImportance : holySiteImportance;
	for (const auto& [rarity, bonus]: relicBonuses)
		if (relicRarity >= rarity)
			importance += bonus;
	return std::clamp(importance, 1, 5);
}

std::string mappers::HolySiteMapper::getType(const std::string& ck3Site,
	 const std::string& religion,
	 const std::string& lookalike,
	 const std::string& group) const
{
	for (const auto& link: links)
	{
		if (!link.ck3Sites.empty() && std::ranges::none_of(link.ck3Sites, [&ck3Site](const std::string& pattern) {
				 return matchesPattern(ck3Site, pattern);
			 }))
			continue;
		if (!link.religions.empty() && !link.religions.contains(religion) && (lookalike.empty() || !link.religions.contains(lookalike)))
			continue;
		if (!link.groups.empty() && !link.groups.contains(group))
			continue;
		return link.eu5Type;
	}
	return defaultType;
}

void mappers::HolySiteMapper::applySharedTypes(std::map<std::string, std::string>& religionTypes) const
{
	for (const auto& shared: sharedTypes)
	{
		std::set<std::string> present;
		for (const auto& type: religionTypes | std::views::values)
			if (shared.types.contains(type))
				present.insert(type);
		if (present.size() < 2)
			continue;
		for (auto& type: religionTypes | std::views::values)
			if (shared.types.contains(type))
				type = shared.eu5Type;
	}
}

std::optional<std::string> mappers::HolySiteMapper::getLocation(const std::string& ck3Site) const
{
	if (const auto& locationItr = locations.find(ck3Site); locationItr != locations.end())
		return locationItr->second;
	return std::nullopt;
}

std::optional<mappers::HolySiteBuilding> mappers::HolySiteMapper::getBuilding(const std::string& ck3Building) const
{
	if (const auto& buildingItr = buildings.find(ck3Building); buildingItr != buildings.end())
		return buildingItr->second;
	return std::nullopt;
}

std::map<std::string, std::string> mappers::HolySiteMapper::getBuildingName(const std::string& eu5Type) const
{
	for (const auto& name: buildingNames)
		if (name.types.contains(eu5Type))
			return name.names;
	for (const auto& name: buildingNames)
		if (name.types.empty())
			return name.names;
	return {};
}

bool mappers::HolySiteMapper::matchesPattern(const std::string& text, const std::string& pattern)
{
	// Classic wildcard matching, * only.
	size_t textPos = 0;
	size_t patternPos = 0;
	std::optional<size_t> starPos;
	size_t starText = 0;
	while (textPos < text.size())
	{
		if (patternPos < pattern.size() && pattern[patternPos] != '*' && pattern[patternPos] == text[textPos])
		{
			++textPos;
			++patternPos;
		}
		else if (patternPos < pattern.size() && pattern[patternPos] == '*')
		{
			starPos = patternPos++;
			starText = textPos;
		}
		else if (starPos)
		{
			patternPos = *starPos + 1;
			textPos = ++starText;
		}
		else
			return false;
	}
	while (patternPos < pattern.size() && pattern[patternPos] == '*')
		++patternPos;
	return patternPos == pattern.size();
}
