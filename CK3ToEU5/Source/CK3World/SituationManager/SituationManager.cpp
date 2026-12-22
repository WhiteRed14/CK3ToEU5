#include "SituationManager.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "TitleManager/Title.h"
#include "TitleManager/TitleManager.h"
#include <optional>
#include <ranges>
#include <sstream>

namespace
{
// A database entry is a block, or a scalar such as "none" for a deleted one. Gives the block's text, or nothing.
std::optional<std::string> blockOf(std::istream& theStream)
{
	auto text = commonItems::stringOfItem(theStream).getString();
	const auto start = text.find_first_not_of(" \t\r\n=");
	if (start == std::string::npos || text[start] != '{')
		return std::nullopt;
	return text;
}
} // namespace

void CK3::SituationManager::loadSituations(std::istream& theStream)
{
	situationTypes.clear();
	commonItems::parser outer;
	commonItems::parser database;
	outer.registerKeyword("database", [&database](std::istream& stream) {
		database.parseStream(stream);
	});
	outer.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	database.registerRegex(commonItems::integerRegex, [this](const std::string& id, std::istream& stream) {
		const auto block = blockOf(stream);
		if (!block)
			return;
		std::string type;
		commonItems::parser situation;
		situation.registerKeyword("type", [&type](std::istream& typeStream) {
			type = commonItems::getString(typeStream);
		});
		situation.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		std::stringstream blockStream(*block);
		situation.parseStream(blockStream);
		if (!type.empty())
			situationTypes.emplace(std::stoll(id), type);
	});
	database.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	outer.parseStream(theStream);
}

void CK3::SituationManager::loadSubRegions(std::istream& theStream)
{
	subRegions.clear();
	commonItems::parser outer;
	commonItems::parser database;
	outer.registerKeyword("database", [&database](std::istream& stream) {
		database.parseStream(stream);
	});
	outer.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	database.registerRegex(commonItems::integerRegex, [this](const std::string& id, std::istream& stream) {
		const auto block = blockOf(stream);
		if (!block)
			return;
		SubRegion subRegion;
		commonItems::parser data;
		data.registerKeyword("key", [&subRegion](std::istream& keyStream) {
			subRegion.key = commonItems::getString(keyStream);
		});
		data.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		commonItems::parser entry;
		entry.registerKeyword("situation", [&subRegion](std::istream& situationStream) {
			subRegion.situation = commonItems::getLlong(situationStream);
		});
		entry.registerKeyword("data", [&data](std::istream& dataStream) {
			data.parseStream(dataStream);
		});
		entry.registerKeyword("titles", [&subRegion](std::istream& titleStream) {
			const auto& titles = commonItems::getLlongs(titleStream);
			subRegion.titles.insert(titles.begin(), titles.end());
		});
		entry.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
		std::stringstream blockStream(*block);
		entry.parseStream(blockStream);
		subRegions.emplace(std::stoll(id), subRegion);
	});
	database.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
	outer.parseStream(theStream);
}

std::set<long long> CK3::SituationManager::getDynasticCycleTitleIDs() const
{
	std::set<long long> titleIDs;
	for (const auto& subRegion: subRegions | std::views::values)
		if (const auto& type = situationTypes.find(subRegion.situation); type != situationTypes.end() && type->second == "dynastic_cycle")
			titleIDs.insert(subRegion.titles.begin(), subRegion.titles.end());
	return titleIDs;
}

void CK3::SituationManager::linkTitles(const TitleManager& titleManager)
{
	dynasticCycleCounties.clear();
	auto missing = 0;
	for (const auto titleID: getDynasticCycleTitleIDs())
	{
		const auto& title = titleManager.getTitleByID(titleID);
		if (!title)
		{
			++missing;
			continue;
		}
		if (title->getLevel() == LEVEL::COUNTY) // the core lists counties; anything else (a mod's duchy?) we leave out
			dynasticCycleCounties.emplace(title->getName());
	}
	if (missing > 0)
		Log(LogLevel::Warning) << "The dynastic cycle lists " << missing << " titles that don't exist.";
	if (!dynasticCycleCounties.empty())
		Log(LogLevel::Info) << "<> The dynastic cycle's core spans " << dynasticCycleCounties.size() << " counties.";
}
