#include "VassalSplitoffMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void mappers::VassalSplitoffMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing vassal splitoff sensitivity.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Vassal splitoff sensitivity is " << sensitivity << ".";
}

void mappers::VassalSplitoffMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::VassalSplitoffMapper::registerKeys()
{
	registerKeyword("sensitivity", [this](std::istream& theStream) {
		sensitivity = commonItems::getInt(theStream);
	});
	// Fork: read only by split_vassals = 6 (counts with enough land).
	registerKeyword("count_min_counties", [this](std::istream& theStream) {
		countMinCounties = commonItems::getInt(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

int mappers::VassalSplitoffMapper::getCountMinCounties() const
{
	// Below 1 means nothing; 1 makes choice 6 the same as choice 4.
	return countMinCounties < 1 ? 1 : countMinCounties;
}

double mappers::VassalSplitoffMapper::getFactor() const
{
	// 100 is neutral. Out of range values are ignored.
	if (sensitivity > 1 && sensitivity < 1000)
		return 100.0 / static_cast<double>(sensitivity);
	return 1;
}
