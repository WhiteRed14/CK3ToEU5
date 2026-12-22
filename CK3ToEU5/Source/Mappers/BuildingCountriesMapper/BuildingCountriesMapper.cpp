#include "BuildingCountriesMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::BuildingCountriesMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing building country rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
}

void mappers::BuildingCountriesMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::BuildingCountriesMapper::registerKeys()
{
	const auto setOf = [](std::istream& theStream) {
		const auto& list = commonItems::getStrings(theStream);
		return std::set<std::string>{list.begin(), list.end()};
	};
	registerKeyword("hansa_tags", [this, setOf](std::istream& theStream) {
		hansaTags = setOf(theStream);
	});
	registerKeyword("bank_tags", [this, setOf](std::istream& theStream) {
		bankTags = setOf(theStream);
	});
	registerKeyword("hansa_regions", [this, setOf](std::istream& theStream) {
		hansaRegions = setOf(theStream);
	});
	registerKeyword("bank_seat_regions", [this, setOf](std::istream& theStream) {
		bankSeatRegions = setOf(theStream);
	});
	registerKeyword("religion_groups", [this, setOf](std::istream& theStream) {
		religionGroups = setOf(theStream);
	});
	registerKeyword("clan_governments", [this, setOf](std::istream& theStream) {
		clanGovernments = setOf(theStream);
	});
	registerKeyword("clan_shoen", [this](std::istream& theStream) {
		clanShoen = std::max(0, commonItems::getInt(theStream));
	});
	registerKeyword("clan_yamashiro", [this](std::istream& theStream) {
		clanYamashiro = std::max(0, commonItems::getInt(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
