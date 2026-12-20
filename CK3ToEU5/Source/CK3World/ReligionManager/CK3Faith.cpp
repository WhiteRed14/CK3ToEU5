#include "CK3Faith.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

namespace
{
constexpr long long noneID = 4294967295; // -1 as unsigned. CK3's way of saying "nothing here".
}

CK3::Faith::Faith(std::istream& theStream, const long long theID, const commonItems::Color::Factory& colorFactory): ID(theID)
{
	registerKeys(colorFactory);
	parseStream(theStream);
	clearRegisteredKeywords();
}

void CK3::Faith::registerKeys(const commonItems::Color::Factory& colorFactory)
{
	registerKeyword("tag", [this](std::istream& theStream) {
		tag = commonItems::getString(theStream);
	});
	registerRegex("faith_type|template", [this](const std::string& unused, std::istream& theStream) {
		faithTemplate = commonItems::getString(theStream);
	});
	registerKeyword("name", [this](std::istream& theStream) {
		customName = commonItems::getString(theStream);
	});
	registerKeyword("adjective", [this](std::istream& theStream) {
		customAdjective = commonItems::getString(theStream);
	});
	registerKeyword("adherent", [this](std::istream& theStream) {
		adherent = commonItems::getString(theStream);
	});
	registerKeyword("adherent_plural", [this](std::istream& theStream) {
		adherentPlural = commonItems::getString(theStream);
	});
	registerKeyword("desc", [this](std::istream& theStream) {
		description = commonItems::getString(theStream);
	});
	registerKeyword("icon", [this](std::istream& theStream) {
		icon = commonItems::getString(theStream);
	});
	registerKeyword("color", [this, &colorFactory](std::istream& theStream) {
		try
		{
			color = colorFactory.getColor(theStream);
		}
		catch (const std::exception& e)
		{
			Log(LogLevel::Warning) << "Faith " << ID << " has a broken color (" << e.what() << "). Leaving it colorless.";
		}
	});
	registerKeyword("tenet", [this](std::istream& theStream) {
		doctrines.emplace_back(commonItems::getString(theStream));
	});
	registerKeyword("doctrine", [this](std::istream& theStream) {
		doctrines.emplace_back(commonItems::getString(theStream));
	});
	registerKeyword("religion", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			religionID = theID;
	});
	registerKeyword("main_rite", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			mainRiteID = theID;
	});
	registerKeyword("religious_head", [this](std::istream& theStream) {
		if (const auto theID = commonItems::getLlong(theStream); theID != noneID)
			religiousHeadID = theID;
	});
	registerKeyword("holy_sites", [this](std::istream& theStream) {
		for (const auto siteID: commonItems::getLlongs(theStream))
			holySiteIDs.insert(siteID);
	});
	registerKeyword("eminent_holy_sites", [this](std::istream& theStream) {
		for (const auto siteID: commonItems::getLlongs(theStream))
			eminentHolySiteIDs.insert(siteID);
	});
	registerKeyword("variables", [this](std::istream& theStream) {
		if (commonItems::stringOfItem(theStream).getString().find("has_been_reformed") != std::string::npos)
			reformed = true;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
