#include "CK3HolySite.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

CK3::HolySite::HolySite(std::istream& theStream, const long long theID): ID(theID)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void CK3::HolySite::registerKeys()
{
	registerKeyword("holy_site_type", [this](std::istream& theStream) {
		type = commonItems::getString(theStream);
	});
	registerKeyword("barony", [this](std::istream& theStream) {
		baronyID = commonItems::getLlong(theStream);
	});
	registerKeyword("faiths", [this](std::istream& theStream) {
		faithIDs = commonItems::getLlongs(theStream);
	});
	registerKeyword("total_artifact_rarity", [this](std::istream& theStream) {
		relicRarity = commonItems::getInt(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
