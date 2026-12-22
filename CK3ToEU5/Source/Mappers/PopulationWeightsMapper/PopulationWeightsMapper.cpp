#include "PopulationWeightsMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void mappers::PopulationWeightsMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing population weights.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Population weights for " << traitValues.size() << " traits, " << riverWidths.size() << " river widths.";
}

void mappers::PopulationWeightsMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::PopulationWeightsMapper::registerKeys()
{
	registerKeyword("dev_base", [this](std::istream& theStream) {
		devBase = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerRegex("rank_(village|town|city|megalopolis)", [this](const std::string& key, std::istream& theStream) {
		rankFactors[key.substr(5)] = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerRegex("vegetation|climate|topography", [this](const std::string& trait, std::istream& theStream) {
		for (const auto& [value, number]: commonItems::assignments(theStream).getAssignments())
		{
			try
			{
				traitValues[trait][value] = std::stod(number);
			}
			catch (const std::exception&)
			{
				Log(LogLevel::Warning) << "population_weights.txt: " << trait << " " << value << " = " << number << " is not a number.";
			}
		}
	});
	registerKeyword("coastal", [this](std::istream& theStream) {
		coastal = commonItems::getDouble(theStream);
	});
	registerKeyword("river", [this](std::istream& theStream) {
		river = commonItems::getDouble(theStream);
	});
	registerKeyword("river_widths", [this](std::istream& theStream) {
		for (const auto& [index, size]: commonItems::assignments(theStream).getAssignments())
		{
			try
			{
				riverWidths[std::stoi(index)] = std::stoi(size);
			}
			catch (const std::exception&)
			{
				Log(LogLevel::Warning) << "population_weights.txt: river_widths " << index << " = " << size << " is not a number.";
			}
		}
	});
	// The limits: a share or a factor below 0 makes no sense.
	registerKeyword("share_min", [this](std::istream& theStream) {
		shareMin = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerKeyword("share_max", [this](std::istream& theStream) {
		shareMax = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerKeyword("rescale_min", [this](std::istream& theStream) {
		rescaleMin = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerKeyword("rescale_max", [this](std::istream& theStream) {
		rescaleMax = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerKeyword("empty_location_share", [this](std::istream& theStream) {
		emptyLocationShare = std::max(0.0, commonItems::getDouble(theStream));
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

double mappers::PopulationWeightsMapper::getWeight(const double development,
	 const std::string& rank,
	 const std::map<std::string, std::string>& traits,
	 const bool coastal_,
	 const int riverSize,
	 const PopulationFactors& factors) const
{
	double weight = 1.0;
	if (factors.development)
		weight *= devBase + std::max(0.0, development);
	if (factors.rank)
	{
		const auto& key = rank.empty() || rank == "rural_settlement" ? std::string("village") : rank;
		if (const auto& factor = rankFactors.find(key); factor != rankFactors.end())
			weight *= factor->second;
	}
	if (factors.terrain)
		for (const auto& [trait, value]: traits)
			if (const auto& values = traitValues.find(trait); values != traitValues.end())
				if (const auto& number = values->second.find(value); number != values->second.end())
					weight *= std::max(0.0, 1.0 + number->second); // -100% or worse: nobody
	if (factors.water)
		weight *= 1.0 + (coastal_ ? coastal : 0.0) + river * std::max(0, riverSize);
	return weight;
}

int mappers::PopulationWeightsMapper::getRiverSize(const int paletteIndex) const
{
	if (const auto& size = riverWidths.find(paletteIndex); size != riverWidths.end())
		return size->second;
	return 0;
}
