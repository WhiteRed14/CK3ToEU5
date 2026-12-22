#include "ItalianFactionMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <ranges>

void mappers::ItalianFactionMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing Guelph and Ghibelline weights.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << weights.size() << " ties weighed, threshold " << getThreshold() << ".";
}

void mappers::ItalianFactionMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::ItalianFactionMapper::registerKeys()
{
	registerKeyword("threshold", [this](std::istream& theStream) {
		threshold = commonItems::getInt(theStream);
	});
	registerKeyword("weights", [this](std::istream& theStream) {
		for (const auto& [tie, value]: commonItems::assignments(theStream).getAssignments())
			try
			{
				weights[tie] = std::stoi(value);
			}
			catch (const std::exception&)
			{
				Log(LogLevel::Warning) << "Guelph and Ghibelline weight " << value << " for " << tie << " isn't a number.";
			}
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

int mappers::ItalianFactionMapper::getWeight(const std::string& tie) const
{
	if (const auto& weight = weights.find(tie); weight != weights.end())
		return weight->second;
	return 0;
}

int mappers::ItalianFactionMapper::score(const std::set<std::string>& ties) const
{
	auto total = 0;
	for (const auto& tie: ties)
		total += getWeight(tie);
	return total;
}
