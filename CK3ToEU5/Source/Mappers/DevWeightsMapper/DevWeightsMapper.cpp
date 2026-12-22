#include "DevWeightsMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <cmath>

void mappers::DevWeightsMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing development weights.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Development weights: holding " << devFromHolding << ", size " << devFromSize << ", building " << devFromBuilding
							  << ", prosperity " << devFromProsperity << ".";
}

void mappers::DevWeightsMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::DevWeightsMapper::registerKeys()
{
	registerKeyword("dev_from_holding", [this](std::istream& theStream) {
		devFromHolding = commonItems::getDouble(theStream);
	});
	registerKeyword("dev_from_size", [this](std::istream& theStream) {
		devFromSize = commonItems::getDouble(theStream);
	});
	registerKeyword("dev_from_building", [this](std::istream& theStream) {
		devFromBuilding = commonItems::getDouble(theStream);
	});
	registerKeyword("dev_from_prosperity", [this](std::istream& theStream) {
		devFromProsperity = commonItems::getDouble(theStream);
	});
	registerKeyword("dev_from_size_root", [this](std::istream& theStream) {
		devFromSizeRoot = commonItems::getDouble(theStream);
	});
	registerKeyword("dev_from_building_root", [this](std::istream& theStream) {
		devFromBuildingRoot = commonItems::getDouble(theStream);
	});
	registerKeyword("empty_barony_share", [this](std::istream& theStream) {
		emptyBaronyShare = std::clamp(commonItems::getDouble(theStream), 0.0, 1.0);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

double mappers::DevWeightsMapper::getBaronyDevelopment(const int provinceSizeLevel, const int buildingLevels) const
{
	// A size 0 or negative province is a broken save; treat it as size 1.
	return devFromHolding + std::max(provinceSizeLevel - 1, 0) * devFromSize + std::max(buildingLevels, 0) * devFromBuilding;
}

double mappers::DevWeightsMapper::getBaronyDevelopment(const int provinceSizeLevel, const int buildingLevels, const DevInputs& inputs) const
{
	const auto sizeLevels = static_cast<double>(std::max(provinceSizeLevel - 1, 0));
	const auto levels = static_cast<double>(std::max(buildingLevels, 0));
	const auto fromSize = inputs.sizeRoot ? std::sqrt(sizeLevels) * devFromSizeRoot : sizeLevels * devFromSize;
	const auto fromBuildings = inputs.buildingRoot ? std::sqrt(levels) * devFromBuildingRoot : levels * devFromBuilding;
	return devFromHolding + fromSize + fromBuildings;
}
