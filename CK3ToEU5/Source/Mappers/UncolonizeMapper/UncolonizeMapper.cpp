#include "UncolonizeMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::UncolonizeMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing uncolonization rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Uncolonizing " << governments.size() << " governments' land: outskirts below " << outskirtsMaxDevelopment
							  << ", realms below " << realmMaxDevelopment << " with at most " << realmMaxLocations << " locations.";
}

void mappers::UncolonizeMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::UncolonizeMapper::registerKeys()
{
	registerKeyword("governments", [this](std::istream& theStream) {
		const auto& list = commonItems::getStrings(theStream);
		governments = {list.begin(), list.end()};
	});
	registerKeyword("outskirts_max_development", [this](std::istream& theStream) {
		outskirtsMaxDevelopment = commonItems::getDouble(theStream);
	});
	registerKeyword("realm_max_development", [this](std::istream& theStream) {
		realmMaxDevelopment = commonItems::getDouble(theStream);
	});
	registerKeyword("realm_max_locations", [this](std::istream& theStream) {
		realmMaxLocations = std::max(0, commonItems::getInt(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
