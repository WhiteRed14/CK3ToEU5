#include "DevTerrainMapper.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void mappers::DevTerrainMapper::loadMappingRules(const std::filesystem::path& filePath)
{
	Log(LogLevel::Info) << "-> Parsing terrain development values.";
	registerKeys();
	parseFile(filePath);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Terrain values for " << traitValues.size() << " traits, " << riverValues.size() << " river sizes.";
}

void mappers::DevTerrainMapper::loadMappingRules(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void mappers::DevTerrainMapper::registerKeys()
{
	registerRegex("vegetation|climate|topography", [this](const std::string& trait, std::istream& theStream) {
		for (const auto& [value, number]: commonItems::assignments(theStream).getAssignments())
		{
			try
			{
				traitValues[trait][value] = std::stod(number);
			}
			catch (const std::exception&)
			{
				Log(LogLevel::Warning) << "dev_terrain.txt: " << trait << " " << value << " = " << number << " is not a number.";
			}
		}
	});
	registerKeyword("coastal", [this](std::istream& theStream) {
		coastal = commonItems::getDouble(theStream);
	});
	registerKeyword("coastal_times_harbor", [this](std::istream& theStream) {
		coastalTimesHarbor = commonItems::getString(theStream) == "yes";
	});
	registerKeyword("lake_shore", [this](std::istream& theStream) {
		lakeShore = commonItems::getDouble(theStream);
	});
	registerRegex("river|river_widths", [this](const std::string& key, std::istream& theStream) {
		for (const auto& [left, right]: commonItems::assignments(theStream).getAssignments())
		{
			try
			{
				if (key == "river")
					riverValues[std::stoi(left)] = std::stod(right);
				else
					riverWidths[std::stoi(left)] = std::stoi(right);
			}
			catch (const std::exception&)
			{
				Log(LogLevel::Warning) << "dev_terrain.txt: " << key << " " << left << " = " << right << " is not a number.";
			}
		}
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::optional<double> mappers::DevTerrainMapper::getTraitValue(const std::string& trait, const std::string& value) const
{
	if (const auto& values = traitValues.find(trait); values != traitValues.end())
		if (const auto& number = values->second.find(value); number != values->second.end())
			return number->second;
	return std::nullopt;
}

double mappers::DevTerrainMapper::getRiverValue(const int size) const
{
	if (const auto& value = riverValues.find(size); value != riverValues.end())
		return value->second;
	return 0.0;
}

int mappers::DevTerrainMapper::getRiverSize(const int paletteIndex) const
{
	if (const auto& size = riverWidths.find(paletteIndex); size != riverWidths.end())
		return size->second;
	return 0;
}
