#include "CK3ReligionManager.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include "TitleManager/TitleManager.h"
#include <ranges>

void CK3::ReligionManager::loadReligions(std::istream& theStream)
{
	registerReligionKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	religionsParser.clearRegisteredKeywords();
	holySitesParser.clearRegisteredKeywords();
}

void CK3::ReligionManager::loadFaiths(std::istream& theStream, const commonItems::Color::Factory& colorFactory)
{
	registerDatabaseKeys([this, &colorFactory](const std::string& faithID, std::istream& entryStream) {
		const auto newFaith = std::make_shared<Faith>(entryStream, std::stoll(faithID), colorFactory);
		if (newFaith->foundScalar())
			return;
		faiths[newFaith->getID()] = newFaith;
	});
	parseStream(theStream);
	clearRegisteredKeywords();
	databaseParser.clearRegisteredKeywords();
}

void CK3::ReligionManager::loadRites(std::istream& theStream, const commonItems::Color::Factory& colorFactory)
{
	registerDatabaseKeys([this, &colorFactory](const std::string& riteID, std::istream& entryStream) {
		const auto newRite = std::make_shared<Rite>(entryStream, std::stoll(riteID), colorFactory);
		if (newRite->foundScalar())
			return;
		rites[newRite->getID()] = newRite;
	});
	parseStream(theStream);
	clearRegisteredKeywords();
	databaseParser.clearRegisteredKeywords();
}

void CK3::ReligionManager::registerReligionKeys()
{
	registerKeyword("religions", [this](std::istream& theStream) {
		religionsParser.parseStream(theStream);
	});
	registerKeyword("holy_sites", [this](std::istream& theStream) {
		holySitesParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	religionsParser.registerRegex(commonItems::integerRegex, [this](const std::string& religionID, std::istream& theStream) {
		const auto newReligion = std::make_shared<Religion>(theStream, std::stoll(religionID));
		if (newReligion->foundScalar())
			return;
		religions[newReligion->getID()] = newReligion;
	});
	religionsParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	holySitesParser.registerRegex(commonItems::integerRegex, [this](const std::string& siteID, std::istream& theStream) {
		const auto newSite = std::make_shared<HolySite>(theStream, std::stoll(siteID));
		if (newSite->foundScalar() || newSite->getType().empty())
			return;
		holySites[newSite->getID()] = newSite;
	});
	holySitesParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void CK3::ReligionManager::registerDatabaseKeys(const std::function<void(const std::string&, std::istream&)>& entryFunction)
{
	registerKeyword("database", [this](std::istream& theStream) {
		databaseParser.parseStream(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	databaseParser.registerRegex(commonItems::integerRegex, entryFunction);
	databaseParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::shared_ptr<CK3::Religion> CK3::ReligionManager::getReligion(const long long theID) const
{
	if (const auto& religionItr = religions.find(theID); religionItr != religions.end())
		return religionItr->second;
	return nullptr;
}

std::shared_ptr<CK3::Faith> CK3::ReligionManager::getFaith(const long long theID) const
{
	if (const auto& faithItr = faiths.find(theID); faithItr != faiths.end())
		return faithItr->second;
	return nullptr;
}

std::shared_ptr<CK3::Rite> CK3::ReligionManager::getRite(const long long theID) const
{
	if (const auto& riteItr = rites.find(theID); riteItr != rites.end())
		return riteItr->second;
	return nullptr;
}

void CK3::ReligionManager::linkFaithsIntoReligions() const
{
	auto counter = 0;
	for (const auto& religion: religions | std::views::values)
	{
		std::map<long long, std::shared_ptr<Faith>> religionFaiths;
		for (const auto faithID: religion->getFaithIDs())
		{
			if (const auto& faith = getFaith(faithID); faith)
			{
				religionFaiths.emplace(faithID, faith);
				++counter;
			}
			else
				Log(LogLevel::Warning) << "Religion " << religion->getName() << " has faith " << faithID << " which has no definition! Dropping it.";
		}
		religion->setFaiths(religionFaiths);
	}
	Log(LogLevel::Info) << "<> " << counter << " faiths linked into religions.";
}

void CK3::ReligionManager::linkReligionsIntoFaiths() const
{
	auto counter = 0;
	for (const auto& faith: faiths | std::views::values)
	{
		if (!faith->getReligionID())
		{
			Log(LogLevel::Warning) << "Faith " << faith->getName() << " has no religion at all. It will have to make do.";
			continue;
		}
		if (const auto& religion = getReligion(*faith->getReligionID()); religion)
		{
			faith->setReligion(religion);
			++counter;
		}
		else
		{
			// Broken or modded save. The faith is still usable for mapping, it just has no parent religion.
			Log(LogLevel::Warning) << "Faith " << faith->getName() << " has religion " << *faith->getReligionID() << " which has no definition!";
		}
	}
	Log(LogLevel::Info) << "<> " << counter << " religions linked into faiths.";
}

void CK3::ReligionManager::linkFaithsIntoRites() const
{
	auto counter = 0;
	for (const auto& rite: rites | std::views::values)
	{
		if (!rite->getFaithID())
		{
			Log(LogLevel::Warning) << "Rite " << rite->getName() << " belongs to no faith. It will be mapped by its own name alone.";
			continue;
		}
		if (const auto& faith = getFaith(*rite->getFaithID()); faith)
		{
			rite->setFaith(faith);
			++counter;
		}
		else
		{
			// Broken or modded save. The rite is still usable for mapping, it just has no faith or religion.
			Log(LogLevel::Warning) << "Rite " << rite->getName() << " has faith " << *rite->getFaithID() << " which has no definition!";
		}
	}
	Log(LogLevel::Info) << "<> " << counter << " faiths linked into rites.";
}

void CK3::ReligionManager::linkRitesIntoFaiths() const
{
	auto counter = 0;
	for (const auto& faith: faiths | std::views::values)
	{
		if (!faith->getMainRiteID())
			continue;
		if (const auto& rite = getRite(*faith->getMainRiteID()); rite)
		{
			faith->setMainRite(rite);
			++counter;
		}
		else
			Log(LogLevel::Warning) << "Faith " << faith->getName() << " has main rite " << *faith->getMainRiteID() << " which has no definition!";
	}
	Log(LogLevel::Info) << "<> " << counter << " main rites linked into faiths.";
}

void CK3::ReligionManager::linkReligiousHeads(const TitleManager& titleManager) const
{
	auto counter = 0;
	for (const auto& faith: faiths | std::views::values)
	{
		if (!faith->getReligiousHeadID())
			continue;
		if (const auto& title = titleManager.getTitleByID(*faith->getReligiousHeadID()); title)
		{
			faith->setReligiousHead(title, title->getName());
			++counter;
		}
		else
			Log(LogLevel::Warning) << "Faith " << faith->getName() << " has religious head title " << *faith->getReligiousHeadID() << " which has no definition!";
	}
	Log(LogLevel::Info) << "<> " << counter << " religious heads linked into faiths.";
}
