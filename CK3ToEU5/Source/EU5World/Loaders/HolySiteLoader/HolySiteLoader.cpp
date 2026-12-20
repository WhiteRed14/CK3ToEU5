#include "HolySiteLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <ranges>
#include <sstream>

void EU5::HolySiteLoader::loadHolySites(const commonItems::ModFilesystem& modFS)
{
	auto counter = 0;
	for (const auto& file: modFS.GetAllFilesInFolder("in_game/common/holy_sites"))
	{
		if (file.extension() != ".txt")
			continue;
		const auto fileName = file.filename().string();
		registerKeys(fileName);
		parseFile(file);
		clearRegisteredKeywords();
	}
	for (const auto& sites: holySites | std::views::values)
		counter += static_cast<int>(sites.size());
	Log(LogLevel::Info) << "<> " << counter << " EU5 holy sites loaded from " << holySites.size() << " files.";
}

void EU5::HolySiteLoader::loadHolySites(std::istream& theStream, const std::string& fileName)
{
	registerKeys(fileName);
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU5::HolySiteLoader::registerKeys(const std::string& fileName)
{
	registerRegex(commonItems::catchallRegex, [this, fileName](const std::string& key, std::istream& theStream) {
		VanillaHolySite site;
		site.key = key;
		site.block = VanillaBlock(theStream);
		if (site.block.foundScalar())
			return;
		site.location = site.block.getValue("location").value_or("");
		site.type = site.block.getValue("type").value_or("");
		try
		{
			site.importance = std::stoi(site.block.getValue("importance").value_or("1"));
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "EU5 holy site " << key << " has a broken importance.";
		}
		for (const auto& [itemKey, raw]: site.block.getItems())
			if (itemKey == "religions")
				site.religions = parseReligions(raw);
		site.hasGod = site.block.hasItem("god") || site.block.hasItem("avatar");
		if (site.location.empty())
			return;
		holySites[fileName].emplace_back(site);
	});
}

std::vector<std::string> EU5::HolySiteLoader::parseReligions(const std::string& raw)
{
	std::vector<std::string> religions;
	auto text = raw;
	for (auto& character: text)
		if (character == '=' || character == '{' || character == '}')
			character = ' ';
	std::stringstream stream(text);
	std::string religion;
	while (stream >> religion)
		religions.emplace_back(religion);
	return religions;
}
