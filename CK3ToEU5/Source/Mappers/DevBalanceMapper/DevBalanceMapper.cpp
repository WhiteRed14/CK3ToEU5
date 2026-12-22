#include "DevBalanceMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::DevBalanceMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing development balance.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Development balance: own share " << ownShare << ", deviation factor " << deviationFactor << ", floor " << floor << ", cap "
							  << cap << ".";
}

void mappers::DevBalanceMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::DevBalanceMapper::registerKeys()
{
	// Shares are clamped to 0-1: anything else would turn a blend into an extrapolation.
	registerKeyword("own_share", [this](std::istream& theStream) {
		ownShare = std::clamp(commonItems::getDouble(theStream), 0.0, 1.0);
	});
	registerKeyword("deviation_factor", [this](std::istream& theStream) {
		deviationFactor = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerKeyword("floor", [this](std::istream& theStream) {
		floor = std::clamp(commonItems::getDouble(theStream), 0.0, 1.0);
	});
	registerKeyword("cap", [this](std::istream& theStream) {
		cap = commonItems::getDouble(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
