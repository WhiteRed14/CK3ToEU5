#include "LocationTemplateLoader.h"
#include "CommonRegexes.h"
#include "LocationTemplate.h"
#include "Log.h"
#include <fstream>

void EU5::LocationTemplateLoader::loadLocationTemplates(const commonItems::ModFilesystem& modFS)
{
	const auto& file = modFS.GetActualFileLocation("in_game/map_data/location_templates.txt");
	if (!file)
	{
		Log(LogLevel::Warning) << "There is no in_game/map_data/location_templates.txt. Buildings may land where EU5 won't have them.";
		return;
	}
	std::ifstream templatesStream(*file);
	if (!templatesStream.is_open())
	{
		Log(LogLevel::Warning) << "Could not open " << file->string() << ". Buildings may land where EU5 won't have them.";
		return;
	}
	loadLocationTemplates(templatesStream);
	Log(LogLevel::Info) << "<> " << traits.size() << " locations know their lay of the land.";
}

void EU5::LocationTemplateLoader::loadLocationTemplates(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU5::LocationTemplateLoader::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& location, std::istream& theStream) {
		const LocationTemplate locationTemplate(theStream);
		traits[location] = locationTemplate.getTraits();
		if (locationTemplate.getHarborSuitability() > 0.0)
			harborSuitabilities[location] = locationTemplate.getHarborSuitability();
	});
}

std::optional<std::map<std::string, std::string>> EU5::LocationTemplateLoader::getTraits(const std::string& location) const
{
	if (const auto& traitsItr = traits.find(location); traitsItr != traits.end())
		return traitsItr->second;
	return std::nullopt;
}

double EU5::LocationTemplateLoader::getHarborSuitability(const std::string& location) const
{
	if (const auto& suitability = harborSuitabilities.find(location); suitability != harborSuitabilities.end())
		return suitability->second;
	return 0.0;
}
