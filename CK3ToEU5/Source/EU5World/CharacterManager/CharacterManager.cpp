#include "CharacterManager.h"
#include "CharacterManager/CK3Character.h"
#include "CharacterManager/CK3CharacterManager.h"
#include "CountryManager/EU5Country.h"
#include "CultureManager/CK3Culture.h"
#include "DynastyManager/CK3Dynasty.h"
#include "DynastyManager/CK3House.h"
#include "LocationManager/LocationManager.h"
#include "Log.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Rite.h"
#include "TitleManager/Title.h"
#include <algorithm>
#include <cmath>
#include <ranges>
#include <set>

void EU5::CharacterManager::importRulers(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const date& conversionDate,
	 const date& startDate)
{
	Log(LogLevel::Info) << "-> Bringing the rulers along.";
	const auto yearShift = CharacterManager::yearShift(conversionDate, startDate);
	if (yearShift > 0)
		Log(LogLevel::Info) << "<> The game starts " << yearShift << " years after the save. Birthdays move with it.";
	else if (yearShift < 0)
		Log(LogLevel::Info) << "<> The game starts " << -yearShift << " years before the save. Birthdays move with it.";

	// Whoever comes along first is made where they first come from: born in that country's capital, of the culture found there, and
	// their dynasty at home there. So rulers come before consorts and heirs (the Emperor may be heir to Brittany too), and a ruler of
	// several realms (a personal union) comes first with the realm of their primary title, to which they belong.
	const auto& rulerOf = [](const Country& country) -> std::shared_ptr<CK3::Character> {
		const auto& title = country.getSourceTitle();
		if (!title || !title->getHolder() || title->getHolder()->isDead())
			return nullptr;
		return title->getHolder();
	};
	const auto& ruledAsPrimary = [&rulerOf](const Country& country) {
		const auto& ruler = rulerOf(country);
		const auto& primary = ruler ? ruler->getPrimaryTitle() : nullptr;
		return primary && primary->getName() == country.getSourceTitle()->getName();
	};
	for (const auto primaryFirst: {true, false})
		for (const auto& [tag, country]: countries)
			if (rulerOf(*country) && ruledAsPrimary(*country) == primaryFirst)
				importRuler(tag, *country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
	for (const auto& country: countries | std::views::values)
		if (const auto& ruler = rulerOf(*country))
			importConsortAndHeir(*ruler, *country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
	Log(LogLevel::Info) << "<> " << characters.size() << " characters of " << dynasties.size() << " dynasties come along.";
}

void EU5::CharacterManager::importRuler(const std::string& tag,
	 Country& country,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const int yearShift,
	 const date& startDate)
{
	const auto& title = country.getSourceTitle();
	const auto& ruler = title->getHolder();
	auto& details = country.getDetails();
	details.ruler = importCharacter(*ruler, country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
	const auto& eu5Ruler = getCharacter(details.ruler);
	// A ruler of several realms (a personal union) belongs to the one of their primary title.
	if (const auto& primary = ruler->getPrimaryTitle(); primary && primary->getName() == title->getName())
		eu5Ruler->getDetails().tag = tag;
	// CK3's title date is the day its holder got it: the start of the reign. EU5 allows a ruler more traits the longer they have
	// reigned (see rulerTraitSlots), so the mapper may hand out only as many.
	auto slots = 0;
	if (title->getCreationDate() != date())
	{
		details.reignStart = pickReignStart(title->getCreationDate(), ruler->getBirthDate(), yearShift, startDate);
		slots = rulerTraitSlots(*details.reignStart, startDate);
	}
	if (slots > 0) // The mapper takes 0 for "no limit".
		eu5Ruler->getDetails().rulerTraits = traitMapper.getEU5Traits("ruler", ruler->getTraits(), slots);
}

void EU5::CharacterManager::importConsortAndHeir(const CK3::Character& ruler,
	 Country& country,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const int yearShift,
	 const date& startDate)
{
	auto& details = country.getDetails();
	if (const auto& spouse = ruler.getSpouse(); spouse && !spouse->isDead())
	{
		details.consort = importCharacter(*spouse, country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
		// Each is the other's spouse: EU5 wants the marriage on both characters.
		getCharacter(details.ruler)->getDetails().spouse = details.consort;
		getCharacter(details.consort)->getDetails().spouse = details.ruler;
	}

	for (const auto& heir: country.getSourceTitle()->getHeirs())
		if (heir && !heir->isDead() && heir->getID() != ruler.getID())
		{
			details.heir = importCharacter(*heir, country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
			break;
		}
}

void EU5::CharacterManager::importFamilies(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const CK3::CharacterManager& ck3Characters,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const date& conversionDate,
	 const date& startDate)
{
	const auto yearShift = CharacterManager::yearShift(conversionDate, startDate);
	const auto before = characters.size();

	// CK3's characters list their children, not their parents. We turn that around: child -> parents.
	std::map<long long, std::vector<std::shared_ptr<CK3::Character>>> parents;
	for (const auto& character: ck3Characters.getCharacters() | std::views::values)
		if (character)
			for (const auto childID: character->getChildrenIDs())
				parents[childID].emplace_back(character);

	for (const auto& country: countries | std::views::values)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->getHolder() || title->getHolder()->isDead())
			continue;
		const auto& ruler = title->getHolder();
		if (const auto& parentsItr = parents.find(ruler->getID()); parentsItr != parents.end())
			for (const auto& parent: parentsItr->second)
				importCharacter(*parent, *country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
		for (const auto childID: ruler->getChildrenIDs())
			if (const auto& child = ck3Characters.getCharacter(childID); child && !child->isDead())
				importCharacter(*child, *country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate);
	}

	// Fathers and mothers are set for everyone who came along, not only for the families above: a king's son who rules a realm of his
	// own is still his son.
	for (const auto& character: characters)
	{
		if (!character->getSourceID())
			continue;
		const auto& parentsItr = parents.find(*character->getSourceID());
		if (parentsItr == parents.end())
			continue;
		for (const auto& parent: parentsItr->second)
			if (const auto& keyItr = importedCharacters.find(parent->getID()); keyItr != importedCharacters.end())
				(parent->isFemale() ? character->getDetails().mother : character->getDetails().father) = keyItr->second;
	}
	characters = orderParentsFirst(characters);
	Log(LogLevel::Info) << "<> " << characters.size() - before << " parents and children of rulers come along.";
}

void EU5::CharacterManager::importRulerHistory(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const mappers::RegnalNameMapper& regnalNameMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const date& conversionDate,
	 const date& startDate)
{
	const auto yearShift = CharacterManager::yearShift(conversionDate, startDate);
	const auto before = characters.size();
	auto numberedCounter = 0;
	auto termCounter = 0;
	for (const auto& country: countries | std::views::values)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->getHolder() || title->getHolder()->isDead())
			continue;
		auto& details = country->getDetails();
		const auto& reigns = getReigns(*title);

		// A monarch or a theocrat is numbered among the title's holders of the same first name (Erik XI). One who took a name on the
		// throne, as popes do, is numbered among those who took that name.
		const auto numbered = usesRegnalNumbers(details.governmentType);
		std::vector<std::pair<long long, std::string>> names;
		std::vector<std::string> regnalNames;
		for (const auto& holder: reigns | std::views::values)
			if (holder)
			{
				const auto& regnalName = getRegnalNameKey(*holder, regnalNameMapper, eu5Localizations);
				regnalNames.emplace_back(regnalName);
				names.emplace_back(holder->getID(), regnalName.empty() ? getFirstNameKey(*holder, eu5Localizations) : regnalName);
			}
		const auto& numbers = pickRegnalNumbers(names);
		details.regnalName = regnalNames.back(); // The current holder reigns last.
		if (numbered)
		{
			for (auto name = 0; name < static_cast<int>(names.size()); ++name)
				details.regnalNumbers[names[name].second] = std::max(details.regnalNumbers[names[name].second], numbers[name]);
			details.regnalNumber = numbers.back(); // The current holder reigns last.
			++numberedCounter;
		}

		// Everyone before them comes along as a ruler_term of their own, which ends when the next one starts or the title is destroyed.
		auto named = 0; // index into numbers and regnalNames, which skip the reigns without a holder
		for (auto reign = 0; reign + 1 < static_cast<int>(reigns.size()); ++reign)
		{
			const auto& holder = reigns[reign].second;
			if (!holder)
				continue;
			const auto number = numbers[named];
			const auto& regnalName = regnalNames[named++];
			const auto termStart = pickReignStart(reigns[reign].first, holder->getBirthDate(), yearShift, startDate);
			const auto termEnd = std::max(shiftBeforeStart(reigns[reign + 1].first, yearShift, startDate), termStart);
			// EU5 has no dates before year 1, and a term must last at least a day: of two who held the title on one day, the first has none.
			if (termStart.getYear() < 1 || termEnd == termStart)
				continue;

			RulerTerm term;
			term.character = importCharacter(*holder, *country, cultureManager, traitMapper, regionManager, eu5Localizations, yearShift, startDate, false);
			term.startDate = termStart;
			term.endDate = termEnd;
			if (numbered)
				term.regnalNumber = number;
			term.regnalName = regnalName;
			details.pastRulerTerms.emplace_back(term);
			++termCounter;
		}
	}
	Log(LogLevel::Info) << "<> " << numberedCounter << " rulers are numbered among those of their name.";
	Log(LogLevel::Info) << "<> " << termCounter << " past reigns of " << characters.size() - before << " former rulers come along.";
}

std::vector<std::pair<date, std::shared_ptr<CK3::Character>>> EU5::CharacterManager::getReigns(const CK3::Title& title)
{
	std::vector<std::pair<date, std::shared_ptr<CK3::Character>>> reigns;
	for (const auto& [theDate, holder]: title.getHolderHistory())
	{
		// The same holder twice in a row is one reign.
		if (holder && !reigns.empty() && reigns.back().second && reigns.back().second->getID() == holder->getID())
			continue;
		reigns.emplace_back(theDate, holder);
	}
	// The history usually ends with the current holder, but not when it was destroyed and created anew since.
	if (const auto& holder = title.getHolder(); holder && (reigns.empty() || !reigns.back().second || reigns.back().second->getID() != holder->getID()))
		reigns.emplace_back(title.getCreationDate(), holder);
	return reigns;
}

std::vector<int> EU5::CharacterManager::pickRegnalNumbers(const std::vector<std::pair<long long, std::string>>& reigns)
{
	std::vector<int> numbers;
	std::map<std::string, int> holdersOfName;
	std::map<long long, int> numbered;
	for (const auto& [holderID, name]: reigns)
	{
		if (const auto& numberedItr = numbered.find(holderID); numberedItr != numbered.end())
		{
			numbers.emplace_back(numberedItr->second);
			continue;
		}
		const auto number = ++holdersOfName[name];
		numbered.emplace(holderID, number);
		numbers.emplace_back(number);
	}
	return numbers;
}

bool EU5::CharacterManager::usesRegnalNumbers(const std::string& governmentType)
{
	return governmentType == "monarchy" || governmentType == "theocracy";
}

std::vector<std::shared_ptr<EU5::Character>> EU5::CharacterManager::orderParentsFirst(const std::vector<std::shared_ptr<Character>>& characters)
{
	std::map<std::string, std::shared_ptr<Character>> byKey;
	for (const auto& character: characters)
		byKey.emplace(character->getKey(), character);

	std::vector<std::shared_ptr<Character>> ordered;
	std::set<std::string> visited;
	for (const auto& character: characters)
		placeAfterParents(character, byKey, visited, ordered);
	return ordered;
}

void EU5::CharacterManager::placeAfterParents(const std::shared_ptr<Character>& character,
	 const std::map<std::string, std::shared_ptr<Character>>& byKey,
	 std::set<std::string>& visited,
	 std::vector<std::shared_ptr<Character>>& ordered)
{
	// Everyone is visited once. That also stops us on a broken save, where someone may be their own ancestor.
	if (!visited.emplace(character->getKey()).second)
		return;
	for (const auto& parentKey: {character->getDetails().father, character->getDetails().mother})
		if (const auto& parentItr = byKey.find(parentKey); parentItr != byKey.end())
			placeAfterParents(parentItr->second, byKey, visited, ordered);
	ordered.emplace_back(character);
}

std::shared_ptr<EU5::Character> EU5::CharacterManager::getCharacter(const std::string& key) const
{
	if (const auto& characterItr = std::ranges::find(characters, key, &Character::getKey); characterItr != characters.end())
		return *characterItr;
	return nullptr;
}

std::string EU5::CharacterManager::importCharacter(const CK3::Character& ck3Character,
	 const Country& country,
	 CultureManager& cultureManager,
	 const mappers::TraitMapper& traitMapper,
	 const RegionManager& regionManager,
	 const EU5LocalizationLoader& eu5Localizations,
	 const int yearShift,
	 const date& startDate,
	 const bool mayCreateCultures)
{
	if (const auto& importedItr = importedCharacters.find(ck3Character.getID()); importedItr != importedCharacters.end())
		return importedItr->second; // Already here: a ruler of two realms, an heir who is also a child, a father who ruled before.

	const auto character = std::make_shared<Character>("ck3_" + std::to_string(ck3Character.getID()));
	character->setSourceID(ck3Character.getID());
	auto& details = character->getDetails();
	const auto& countryDetails = country.getDetails();

	details.firstNameKey = getFirstNameKey(ck3Character, eu5Localizations);
	details.nicknameKey = getNicknameKey(ck3Character, eu5Localizations);
	details.female = ck3Character.isFemale();
	details.birthDate = shiftBeforeStart(ck3Character.getBirthDate(), yearShift, startDate);
	if (ck3Character.isDead() && ck3Character.getDeathDate())
		details.deathDate = shiftBeforeStart(*ck3Character.getDeathDate(), yearShift, startDate);
	details.tag = country.getTag();
	details.birthLocation = countryDetails.capital; // CK3 keeps no birthplace; EU5 wants one.

	// For the living we make the EU5 religion or culture if EU5 has none that fits. Not for former rulers: a faith only the dead
	// followed is no use in EU5, so they take the country's instead.
	if (const auto& rite = ck3Character.getRite(); rite && rite->getFaith())
		details.religion = (mayCreateCultures ? cultureManager.matchReligion(*rite->getFaith()) : cultureManager.findReligion(*rite->getFaith())).value_or("");
	if (details.religion.empty())
		details.religion = countryDetails.religion;
	if (const auto& culture = ck3Character.getCulture(); culture && !countryDetails.capital.empty())
	{
		const auto& geography = LocationManager::getGeography(countryDetails.capital, regionManager);
		details.culture = (mayCreateCultures ? cultureManager.matchCulture(*culture, details.religion, geography, country.getTag())
														 : cultureManager.findCulture(*culture, details.religion, geography, country.getTag()))
									 .value_or("");
	}
	if (details.culture.empty())
		details.culture = countryDetails.culture;

	const auto& skills = ck3Character.getSkills();
	details.adm = toAbility(skills.stewardship, skills.learning);
	details.dip = toAbility(skills.diplomacy, skills.intrigue);
	details.mil = toAbility(skills.martial, skills.prowess);

	if (const auto& house = ck3Character.getHouse())
		details.dynasty = importDynasty(*house, countryDetails.capital, ck3Character.getID());

	characters.emplace_back(character);
	importedCharacters.emplace(ck3Character.getID(), character->getKey());
	return character->getKey();
}

std::string EU5::CharacterManager::importDynasty(const CK3::House& ownHouse, const std::string& home, const long long memberID)
{
	// EU5 has no cadet branches. A Piast-Opava is a Piast, unless we can't tell what the Piasts are called.
	const auto& mainHouse = ownHouse.getDynasty() ? ownHouse.getDynasty()->getMainHouse() : nullptr;
	const auto& house = mainHouse && !mainHouse->getLocalizedNames().empty() ? *mainHouse : ownHouse;
	// A dynasty is at home where its first member we meet lives, unless we meet the head of its house: then it's where they live.
	const auto isHead = house.getHeadID() == memberID;

	if (const auto& importedItr = importedHouses.find(house.getID()); importedItr != importedHouses.end())
	{
		if (isHead && !home.empty())
			if (const auto& dynastyItr = std::ranges::find(dynasties, importedItr->second, &Dynasty::key); dynastyItr != dynasties.end())
				dynastyItr->home = home;
		return importedItr->second;
	}
	if (house.getLocalizedNames().empty())
	{
		Log(LogLevel::Warning) << "House " << house.getID() << " has no name we could read. Its members go without a dynasty.";
		importedHouses.emplace(house.getID(), "");
		return {};
	}

	Dynasty dynasty;
	dynasty.key = "ck3_house_" + std::to_string(house.getID());
	dynasty.nameKey = dynasty.key;
	dynasty.home = home;
	dynasty.sourceID = house.getID();
	localizations.emplace(dynasty.nameKey, house.getLocalizedNames());
	dynasties.emplace_back(dynasty);
	importedHouses.emplace(house.getID(), dynasty.key);
	return dynasty.key;
}

std::string EU5::CharacterManager::getFirstNameKey(const CK3::Character& ck3Character, const EU5LocalizationLoader& eu5Localizations)
{
	auto sanitized = sanitizeKey(ck3Character.getNameKey());
	if (sanitized.starts_with("name_"))
		sanitized = sanitized.substr(5);
	if (sanitized.empty())
		return "name_unknown";

	// EU5 has many of CK3's names under a key of its own (Birger is name_birger). Those need no localization from us.
	if (const auto& eu5Key = "name_" + sanitized; eu5Localizations.getTextForKey(eu5Key, "english"))
		return eu5Key;

	auto key = "ck3_name_" + sanitized;
	const auto& name = ck3Character.getName();
	// Two names that sanitize alike (Ælfgifu, Ëlfgifu) must not share a key.
	if (const auto& existing = localizations.find(key); existing != localizations.end() && existing->second.at("english") != name)
		key += "_" + std::to_string(ck3Character.getID());
	localizations[key]["english"] = name;
	return key;
}

std::string EU5::CharacterManager::getRegnalNameKey(const CK3::Character& ck3Character,
	 const mappers::RegnalNameMapper& regnalNameMapper,
	 const EU5LocalizationLoader& eu5Localizations)
{
	const auto& ck3Key = ck3Character.getRegnalNameKey();
	if (ck3Key.empty())
		return {};

	// Hadrianus_regnal is EU5's name_adrian; Sixtus is name_sixtus as it is.
	if (const auto& eu5Key = regnalNameMapper.getEU5RegnalName(ck3Key); eu5Key)
		return *eu5Key;
	auto sanitized = sanitizeKey(ck3Key);
	if (sanitized.ends_with("_regnal"))
		sanitized = sanitized.substr(0, sanitized.size() - 7);
	if (sanitized.empty())
		return {};
	if (const auto& eu5Key = "name_" + sanitized; eu5Localizations.getTextForKey(eu5Key, "english"))
		return eu5Key;

	// A name EU5 doesn't have (Taizu, al-Mansur) keeps CK3's text, in every language CK3 has it in. With no text at all there is no
	// regnal name, and the ruler goes by their first name.
	if (ck3Character.getRegnalNames().empty())
		return {};
	const auto& key = "ck3_regnal_" + sanitized;
	localizations[key] = ck3Character.getRegnalNames();
	return key;
}

std::string EU5::CharacterManager::getNicknameKey(const CK3::Character& ck3Character, const EU5LocalizationLoader& eu5Localizations)
{
	const auto& ck3Key = ck3Character.getNicknameKey();
	if (ck3Key.empty())
		return {};

	// EU5 knows some by CK3's own key (nick_the_great), and some by another (nick_the_old is the_old).
	if (eu5Localizations.getTextForKey(ck3Key, "english"))
		return ck3Key;
	if (const auto& eu5Key = nicknameMapper.getEU5Nickname(ck3Key); eu5Key)
		return *eu5Key;

	// The rest keep CK3's words: in all of CK3's languages if it has fixed ones, or as the save wrote them for this one person.
	if (!ck3Character.getNicknames().empty())
	{
		auto key = "ck3_" + sanitizeKey(ck3Key);
		localizations[key] = ck3Character.getNicknames();
		return key;
	}
	if (!ck3Character.getNicknameText().empty())
	{
		auto key = "ck3_nickname_" + std::to_string(ck3Character.getID());
		localizations[key]["english"] = ck3Character.getNicknameText();
		return key;
	}
	return {};
}

int EU5::CharacterManager::toAbility(const int mainSkill, const int helpingSkill)
{
	const auto ability = std::lround((mainSkill + helpingSkill / 2.0) * 4.0);
	return static_cast<int>(std::clamp(ability, 0L, 100L));
}

date EU5::CharacterManager::pickReignStart(const date& titleDate, const date& birthDate, const int yearShift, const date& startDate)
{
	// The reign moves by as many years as the birthday does, so the ruler is as long on the throne as in the save. It can't begin
	// before the ruler was born, nor on the start date or after it: EU5 would take that for a reign yet to come.
	return std::max(shiftBeforeStart(titleDate, yearShift, startDate), shiftBeforeStart(birthDate, yearShift, startDate));
}

int EU5::CharacterManager::rulerTraitSlots(const date& reignStart, const date& now)
{
	// The years are EU5's defines: NCharacter's YEARS_OF_RULING_FIRST_TRAIT, _SECOND_TRAIT and _THIRD_TRAIT.
	const auto years = now.diffInYears(reignStart);
	if (years < 1)
		return 0;
	if (years < 10)
		return 1;
	if (years < 25)
		return 2;
	return 3;
}

int EU5::CharacterManager::yearShift(const date& conversionDate, const date& startDate)
{
	return startDate.getYear() - conversionDate.getYear();
}

date EU5::CharacterManager::shiftBeforeStart(const date& theDate, const int years, const date& startDate)
{
	auto latest = startDate;
	latest.ChangeByDays(-1);
	return std::min(shiftDate(theDate, years), latest);
}

date EU5::CharacterManager::shiftDate(const date& theDate, const int years)
{
	if (years == 0)
		return theDate;
	auto day = theDate.getDay();
	if (theDate.getMonth() == 2 && day == 29)
		day = 28; // The year it moves to may have no February 29th.
	return date(theDate.getYear() + years, theDate.getMonth(), day);
}

std::string EU5::CharacterManager::sanitizeKey(const std::string& text)
{
	std::string key;
	for (const auto character: text)
	{
		if (character >= 'A' && character <= 'Z')
			key += static_cast<char>(character - 'A' + 'a');
		else if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9'))
			key += character;
		else if (!key.empty() && key.back() != '_')
			key += '_';
	}
	while (!key.empty() && key.back() == '_')
		key.pop_back();
	return key;
}
