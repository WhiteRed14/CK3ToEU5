#include "CK3House.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

namespace
{
constexpr long long noneID = 4294967295;
}

CK3::House::House(std::istream& theStream, const long long theID): ID(theID)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void CK3::House::registerKeys()
{
	registerKeyword("key", [this](std::istream& theStream) {
		key = commonItems::getString(theStream);
	});
	registerKeyword("name", [this](std::istream& theStream) {
		nameKey = commonItems::getString(theStream);
	});
	registerKeyword("localized_name", [this](std::istream& theStream) {
		typedName = commonItems::getString(theStream);
	});
	registerKeyword("prefix", [this](std::istream& theStream) {
		prefixKey = commonItems::getString(theStream);
	});
	registerKeyword("dynasty", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			dynastyID = theID;
	});
	registerKeyword("parent_dynasty_house", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			parentHouseID = theID;
	});
	registerKeyword("head_of_house", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			headID = theID;
	});
	registerKeyword("coat_of_arms_id", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			coatID = theID;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::string CK3::House::getLocalizedName(const std::string& language) const
{
	if (const auto& nameItr = localizedNames.find(language); nameItr != localizedNames.end())
		return nameItr->second;
	if (const auto& nameItr = localizedNames.find("english"); nameItr != localizedNames.end())
		return nameItr->second;
	return {};
}
