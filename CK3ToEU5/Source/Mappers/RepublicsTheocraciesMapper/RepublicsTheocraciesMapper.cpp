#include "RepublicsTheocraciesMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::RepublicsTheocraciesMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing republic and theocracy rules.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << republicGovernments.size() << " republic and " << theocracyGovernments.size() << " theocracy governments; baronies "
							  << minBaronyDevelopment << "+ development, " << minBaronyBuildings << "+ building levels, at most " << perLiegeMax << " per liege.";
}

void mappers::RepublicsTheocraciesMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::RepublicsTheocraciesMapper::registerKeys()
{
	registerKeyword("republic_governments", [this](std::istream& theStream) {
		const auto& governments = commonItems::getStrings(theStream);
		republicGovernments = {governments.begin(), governments.end()};
	});
	registerKeyword("theocracy_governments", [this](std::istream& theStream) {
		const auto& governments = commonItems::getStrings(theStream);
		theocracyGovernments = {governments.begin(), governments.end()};
	});
	registerKeyword("min_barony_development", [this](std::istream& theStream) {
		minBaronyDevelopment = commonItems::getDouble(theStream);
	});
	registerKeyword("min_barony_buildings", [this](std::istream& theStream) {
		minBaronyBuildings = std::max(0, commonItems::getInt(theStream));
	});
	registerKeyword("per_liege_max", [this](std::istream& theStream) {
		perLiegeMax = std::max(0, commonItems::getInt(theStream));
	});
	registerKeyword("italy", [this](std::istream& theStream) {
		italy = commonItems::getString(theStream);
	});
	registerKeyword("europe", [this](std::istream& theStream) {
		europe = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::string mappers::RepublicsTheocraciesMapper::getKind(const std::string& government) const
{
	if (republicGovernments.contains(government))
		return "republic";
	if (theocracyGovernments.contains(government))
		return "theocracy";
	return {};
}
