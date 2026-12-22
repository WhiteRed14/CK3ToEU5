#include "MegalopolisMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::MegalopolisMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing megalopolis thresholds.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Megalopolises: development " << minDevelopment << "+, " << minLocations << "+ locations, at most " << maxCount << ".";
}

void mappers::MegalopolisMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::MegalopolisMapper::registerKeys()
{
	registerKeyword("min_development", [this](std::istream& theStream) {
		minDevelopment = commonItems::getDouble(theStream);
	});
	registerKeyword("min_locations", [this](std::istream& theStream) {
		minLocations = std::max(0, commonItems::getInt(theStream));
	});
	registerKeyword("max_count", [this](std::istream& theStream) {
		maxCount = std::max(0, commonItems::getInt(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
