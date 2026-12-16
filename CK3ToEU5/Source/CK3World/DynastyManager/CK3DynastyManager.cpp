#include "CK3DynastyManager.h"
#include "CK3LocalizationLoader/CK3LocalizationLoader.h"
#include "CharacterManager/CK3CharacterManager.h"
#include "CoatOfArmsManager/CK3CoatOfArmsManager.h"
#include "CommonRegexes.h"
#include "HouseNameLoader/HouseNameLoader.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <ranges>

std::string CK3::DynastyManager::makeReadable(const std::string& key)
{
	// Last resort for a name key nobody localized: dynn_de_la_Vega -> "de la Vega".
	auto readable = key;
	if (readable.starts_with("dynn_"))
		readable = readable.substr(5);
	std::ranges::replace(readable, '_', ' ');
	return readable;
}

void CK3::DynastyManager::loadDynasties(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	housesParser.clearRegisteredKeywords();
	dynastiesParser.clearRegisteredKeywords();
}

void CK3::DynastyManager::registerKeys()
{
	registerKeyword("dynasty_house", [this](std::istream& theStream) {
		housesParser.parseStream(theStream);
	});
	registerKeyword("dynasties", [this](std::istream& theStream) {
		dynastiesParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	housesParser.registerRegex(commonItems::integerRegex, [this](const std::string& houseID, std::istream& theStream) {
		const auto newHouse = std::make_shared<House>(theStream, std::stoll(houseID));
		if (newHouse->foundScalar())
			return;
		houses[newHouse->getID()] = newHouse;
	});
	housesParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	dynastiesParser.registerRegex(commonItems::integerRegex, [this](const std::string& dynastyID, std::istream& theStream) {
		const auto newDynasty = std::make_shared<Dynasty>(theStream, std::stoll(dynastyID));
		if (newDynasty->foundScalar())
			return;
		dynasties[newDynasty->getID()] = newDynasty;
	});
	dynastiesParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::shared_ptr<CK3::Dynasty> CK3::DynastyManager::getDynasty(const long long theID) const
{
	if (const auto& dynastyItr = dynasties.find(theID); dynastyItr != dynasties.end())
		return dynastyItr->second;
	return nullptr;
}

std::shared_ptr<CK3::House> CK3::DynastyManager::getHouse(const long long theID) const
{
	if (const auto& houseItr = houses.find(theID); houseItr != houses.end())
		return houseItr->second;
	return nullptr;
}

void CK3::DynastyManager::linkDynasties() const
{
	auto counter = 0;
	for (const auto& house: houses | std::views::values)
	{
		if (!house->getDynastyID())
			continue;
		if (const auto& dynasty = getDynasty(*house->getDynastyID()); dynasty)
		{
			house->setDynasty(dynasty);
			++counter;
		}
		else
			Log(LogLevel::Warning) << "House " << house->getID() << " has dynasty " << *house->getDynastyID() << " which has no definition!";
	}
	Log(LogLevel::Info) << "<> " << counter << " houses linked to dynasties.";
	linkMainHouses();
}

void CK3::DynastyManager::linkMainHouses() const
{
	// Branches founded in game name the house they split from; the main line names none. Cadets of history (house_piast_silesia)
	// name none either, but the main line of a dynasty of history shares its id (Piast is dynasty 1590 and house 1590).
	std::map<long long, std::vector<std::shared_ptr<House>>> rootsByDynasty;
	for (const auto& house: houses | std::views::values)
		if (house->getDynasty() && !house->getParentHouseID())
			rootsByDynasty[house->getDynasty()->getID()].emplace_back(house);

	auto counter = 0;
	for (const auto& [dynastyID, roots]: rootsByDynasty)
	{
		std::shared_ptr<House> mainHouse;
		if (roots.size() == 1)
			mainHouse = roots.front();
		else if (const auto& sameIDItr = std::ranges::find(roots, dynastyID, &House::getID); sameIDItr != roots.end())
			mainHouse = *sameIDItr;
		if (!mainHouse)
		{
			Log(LogLevel::Debug) << "Dynasty " << dynastyID << " has " << roots.size() << " houses that could be its main line. Its houses stay apart.";
			continue;
		}
		getDynasty(dynastyID)->setMainHouse(mainHouse);
		++counter;
	}
	Log(LogLevel::Info) << "<> " << counter << " dynasties know their main house.";
}

void CK3::DynastyManager::linkHeads(const CharacterManager& characterManager) const
{
	auto counter = 0;
	for (const auto& house: houses | std::views::values)
	{
		if (!house->getHeadID())
			continue;
		if (const auto& head = characterManager.getCharacter(*house->getHeadID()); head)
		{
			house->setHead(head);
			++counter;
		}
		else
			house->resetHeadID(); // The save pruned the head; the house stays, without one.
	}
	Log(LogLevel::Info) << "<> " << counter << " house heads linked.";
}

void CK3::DynastyManager::linkCoats(const CoatOfArmsManager& coatManager) const
{
	auto counter = 0;
	for (const auto& dynasty: dynasties | std::views::values)
	{
		if (!dynasty->getCoatID())
			continue;
		if (const auto& coat = coatManager.getCoat(*dynasty->getCoatID()); coat)
		{
			dynasty->setCoat(coat);
			++counter;
		}
		else
			Log(LogLevel::Warning) << "Dynasty " << dynasty->getID() << " has coat of arms " << *dynasty->getCoatID() << " which has no definition!";
	}
	for (const auto& house: houses | std::views::values)
	{
		if (!house->getCoatID())
			continue;
		if (const auto& coat = coatManager.getCoat(*house->getCoatID()); coat)
		{
			house->setCoat(coat);
			++counter;
		}
		else
			Log(LogLevel::Warning) << "House " << house->getID() << " has coat of arms " << *house->getCoatID() << " which has no definition!";
	}
	Log(LogLevel::Info) << "<> " << counter << " dynasty and house coats linked.";
}

void CK3::DynastyManager::localizeHouses(const LocalizationLoader& localizationLoader, const HouseNameLoader& houseNameLoader) const
{
	auto counter = 0;
	auto unresolved = 0;
	for (const auto& house: houses | std::views::values)
	{
		// Typed names are what they are, in whatever language the player played.
		if (!house->getTypedName().empty())
		{
			house->setLocalizedNames({{"english", house->getTypedName()}});
			++counter;
			continue;
		}

		// Houses with only a key get their name and prefix keys from common/dynasty_houses.
		if (house->getNameKey().empty() && !house->getKey().empty())
		{
			if (const auto& nameKey = houseNameLoader.getNameForKey(house->getKey()); nameKey)
				house->setNameKey(*nameKey);
			if (const auto& prefixKey = houseNameLoader.getPrefixForKey(house->getKey()); prefixKey && house->getPrefixKey().empty())
				house->setPrefixKey(*prefixKey);
		}
		if (house->getNameKey().empty())
		{
			Log(LogLevel::Warning) << "House " << house->getID() << " (" << house->getKey() << ") has no name we can find.";
			++unresolved;
			continue;
		}

		std::map<std::string, std::string> names;
		if (const auto& localizedNames = localizationLoader.getLocalizedNames(house->getNameKey()); localizedNames)
			names = *localizedNames;
		else
		{
			names.emplace("english", makeReadable(house->getNameKey()));
			++unresolved;
		}

		if (!house->getPrefixKey().empty())
		{
			// "de " already carries its trailing space; a missing translation borrows the english one.
			std::map<std::string, std::string> prefixes;
			if (const auto& localizedPrefixes = localizationLoader.getLocalizedNames(house->getPrefixKey()); localizedPrefixes)
				prefixes = *localizedPrefixes;
			for (auto& [language, name]: names)
			{
				if (const auto& prefixItr = prefixes.find(language); prefixItr != prefixes.end())
					name = prefixItr->second + name;
				else if (const auto& englishItr = prefixes.find("english"); englishItr != prefixes.end())
					name = englishItr->second + name;
			}
		}
		house->setLocalizedNames(names);
		++counter;
	}
	if (unresolved > 0)
		Log(LogLevel::Warning) << unresolved << " house names could not be localized properly.";
	Log(LogLevel::Info) << "<> " << counter << " houses named.";
}
