#include "LocationTemplate.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

EU5::LocationTemplate::LocationTemplate(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU5::LocationTemplate::registerKeys()
{
	registerRegex("topography|vegetation|climate|raw_material", [this](const std::string& trait, std::istream& theStream) {
		traits[trait] = commonItems::getString(theStream);
	});
	registerKeyword("natural_harbor_suitability", [this](std::istream& theStream) {
		harborSuitability = commonItems::getDouble(theStream);
	});
	registerKeyword("culture", [this](std::istream& theStream) {
		culture = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
