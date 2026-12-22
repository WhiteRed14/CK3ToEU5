#include "BuildingType.h"
#include "CommonRegexes.h"
#include "ParserHelpers.h"

EU5::BuildingType::BuildingType(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void EU5::BuildingType::registerKeys()
{
	registerRegex("rural_settlement|town|city|megalopolis", [this](const std::string& rank, std::istream& theStream) {
		rankAnswers[rank] = commonItems::getString(theStream);
	});
	registerKeyword("location_potential", [this](std::istream& theStream) {
		locationPotential = commonItems::stringOfItem(theStream).getString();
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::set<std::string> EU5::BuildingType::getForbiddenRanks() const
{
	std::set<std::string> forbiddenRanks;
	for (const auto& [rank, answer]: rankAnswers)
		if (answer == "no")
			forbiddenRanks.emplace(rank);
	// A building that only says rural_settlement = yes is a countryside building. (megalopolis isn't counted: a farm saying
	// rural_settlement = yes and megalopolis = no is still one.)
	const auto answers = rankAnswers.size() - rankAnswers.count("megalopolis");
	if (answers == 1 && rankAnswers.contains("rural_settlement") && rankAnswers.at("rural_settlement") == "yes")
		forbiddenRanks.insert({"town", "city", "megalopolis"});
	// Fork (megalopolises option): a building that doesn't mention megalopolis goes by what it says about cities, so nothing
	// EU5 keeps out of a city lands in a megalopolis. Only ever asked when a megalopolis is made, which upstream never does.
	if (!rankAnswers.contains("megalopolis") && forbiddenRanks.contains("city"))
		forbiddenRanks.emplace("megalopolis");
	return forbiddenRanks;
}
