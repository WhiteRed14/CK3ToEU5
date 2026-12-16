#include "EU5CultureManager.h"
#include "CharacterManager/CharacterManager.h"
#include "CultureManager/CK3Culture.h"
#include "Log.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Religion.h"
#include <algorithm>
#include <limits>
#include <ranges>

void EU5::CultureManager::loadMappers(const mappers::CultureMapper& theCultureMapper,
	 const mappers::ReligionMapper& theReligionMapper,
	 const mappers::LanguageMapper& theLanguageMapper,
	 const mappers::HeritageMapper& theHeritageMapper)
{
	cultureMapper = theCultureMapper;
	religionMapper = theReligionMapper;
	languageMapper = theLanguageMapper;
	heritageMapper = theHeritageMapper;
}

void EU5::CultureManager::loadEU5Cultures(const CultureLoader& cultureLoader)
{
	eu5Cultures = cultureLoader.getCultures();
	cultureGroupSizes.clear();
	for (const auto& definition: eu5Cultures | std::views::values)
		for (const auto& group: definition.getCultureGroups())
			++cultureGroupSizes[group];
	dialectLanguages = cultureLoader.getDialectLanguages();
	speakableAs = cultureLoader.getSpeakableAs();
}

void EU5::CultureManager::loadEU5Religions(const ReligionLoader& religionLoader, const mappers::ReligionGroupMapper& theReligionGroupMapper)
{
	eu5Religions = religionLoader.getAllReligions();
	religionGroupMapper = theReligionGroupMapper;
}

void EU5::CultureManager::loadNameLists(const CK3::NameListLoader& nameListLoader)
{
	nameLists.clear();
	for (const auto& [name, nameList]: nameListLoader.getNameLists())
		nameLists.emplace(name, nameList);
	nameLocalizations = nameListLoader.getNameLocalizations();
}

std::optional<std::string> EU5::CultureManager::matchReligion(const CK3::Faith& faith)
{
	if (const auto& matchedItr = matchedFaiths.find(faith.getID()); matchedItr != matchedFaiths.end())
		return matchedItr->second;

	auto match = religionMapper.getEU5Religion(faith.getName(), faith.getReligiousHeadName());
	if (!match)
		match = createReligion(faith);
	// No group for it: the faith it was made from, or a sibling, is the best we can do.
	if (!match && !faith.getTemplate().empty() && faith.getTemplate() != faith.getName())
		match = religionMapper.getEU5Religion(faith.getTemplate(), faith.getReligiousHeadName());
	if (!match && faith.getReligion())
		for (const auto& sibling: faith.getReligion()->getFaiths() | std::views::values) // by id: the oldest faiths first
			if (sibling && sibling->getID() != faith.getID())
				if (match = religionMapper.getEU5Religion(sibling->getName(), sibling->getReligiousHeadName()); match)
				{
					Log(LogLevel::Info) << "<> CK3 faith " << faith.getName() << " follows its sibling " << sibling->getName() << " into " << *match << ".";
					break;
				}
	if (!match)
		Log(LogLevel::Warning) << "CK3 faith " << faith.getName() << " has no EU5 religion, nor does anything related to it, and its religion "
									  << (faith.getReligion() ? faith.getReligion()->getName() : std::string("(none)"))
									  << " has no EU5 religion group to make one in. Map one in religion_map.txt or religion_group_map.txt.";
	matchedFaiths.emplace(faith.getID(), match);
	return match;
}

std::optional<std::string> EU5::CultureManager::matchCulture(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag)
{
	if (const auto& match = findCulture(culture, eu5Religion, eu5Geography, eu5OwnerTag))
		return match;
	return createCulture(culture, eu5Religion, eu5Geography, eu5OwnerTag);
}

std::optional<std::string> EU5::CultureManager::findReligion(const CK3::Faith& faith) const
{
	if (const auto& matchedItr = matchedFaiths.find(faith.getID()); matchedItr != matchedFaiths.end())
		return matchedItr->second;
	return religionMapper.getEU5Religion(faith.getName(), faith.getReligiousHeadName());
}

std::optional<std::string> EU5::CultureManager::findCulture(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag) const
{
	if (const auto& match = cultureMapper.cultureMatch(culture.getName(), eu5Religion, eu5Geography, eu5OwnerTag))
		return match;
	if (culture.getTemplate() && *culture.getTemplate() != culture.getName())
		if (const auto& match = cultureMapper.cultureMatch(*culture.getTemplate(), eu5Religion, eu5Geography, eu5OwnerTag))
			return match;
	if (const auto& namesake = findNamesake(culture))
		return namesake;
	if (const auto& createdItr = createdCultures.find(culture.getID()); createdItr != createdCultures.end())
		return createdItr->second;
	return std::nullopt;
}

std::optional<std::string> EU5::CultureManager::findNamesake(const CK3::Culture& culture) const
{
	if (!culture.isDynamic())
		return std::nullopt;
	// The save has the name in the player's language; the English one, if we know it, is likelier to be EU5's key.
	std::vector<std::string> names;
	if (const auto& englishItr = culture.getLocalizedNames().find("english"); englishItr != culture.getLocalizedNames().end())
		names.emplace_back(englishItr->second);
	names.emplace_back(culture.getName());
	for (const auto& name: names)
	{
		const auto& sanitized = CharacterManager::sanitizeKey(name);
		if (sanitized.empty())
			continue;
		for (const auto& key: {sanitized, sanitized + "_culture"})
			if (eu5Cultures.contains(key))
			{
				if (reportedNamesakes.insert(culture.getID()).second)
					Log(LogLevel::Info) << "<> CK3 culture " << culture.getName() << " is EU5's " << key << ", by name.";
				return key;
			}
	}
	return std::nullopt;
}

std::optional<std::string> EU5::CultureManager::findParentCulture(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag,
	 const int depth)
{
	if (depth > 10)
		return std::nullopt; // A culture its own grandparent is a broken save.
	for (const auto& parent: culture.getParents())
	{
		if (!parent)
			continue;
		if (const auto& match = cultureMapper.cultureMatch(parent->getName(), eu5Religion, eu5Geography, eu5OwnerTag); match && eu5Cultures.contains(*match))
			return match;
		if (const auto& namesake = findNamesake(*parent))
			return namesake;
		if (const auto& match = findParentCulture(*parent,eu5Religion, eu5Geography, eu5OwnerTag, depth + 1))
			return match;
	}
	return std::nullopt;
}

std::vector<std::string> EU5::CultureManager::gatherCultureGroups(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag) const
{
	std::vector<std::string> groups;
	collectCultureGroups(culture, eu5Religion, eu5Geography, eu5OwnerTag, groups, 0);
	// The most specific first: polish_group (a few cultures) before slavic_group (dozens). What looks and speaks like the first
	// group's people is what a culture without a parent of its own looks and speaks like.
	std::ranges::stable_sort(groups, {}, [this](const std::string& group) {
		const auto& sizeItr = cultureGroupSizes.find(group);
		return sizeItr != cultureGroupSizes.end() ? sizeItr->second : std::numeric_limits<int>::max();
	});
	return groups;
}

void EU5::CultureManager::collectCultureGroups(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag,
	 std::vector<std::string>& groups,
	 const int depth) const
{
	if (depth > 10)
		return; // A culture its own grandparent is a broken save.
	const auto& add = [&groups](const std::vector<std::string>& more) {
		for (const auto& group: more)
			if (std::ranges::find(groups, group) == groups.end())
				groups.emplace_back(group);
	};

	add(heritageMapper.getEU5CultureGroups(culture.getHeritage()));
	// Every parent counts, not just the first: an Anglo-Nordic is british and scandinavian. A parent EU5 has a culture for brings
	// that culture's groups; one made in game brings its own heritage's and its parents'.
	for (const auto& parent: culture.getParents())
	{
		if (!parent)
			continue;
		auto match = cultureMapper.cultureMatch(parent->getName(), eu5Religion, eu5Geography, eu5OwnerTag);
		if (!match || !eu5Cultures.contains(*match))
			match = findNamesake(*parent);
		if (match && eu5Cultures.contains(*match))
			add(eu5Cultures.at(*match).getCultureGroups());
		else
			collectCultureGroups(*parent, eu5Religion, eu5Geography, eu5OwnerTag, groups, depth + 1);
	}
}

std::optional<std::string> EU5::CultureManager::createReligion(const CK3::Faith& faith)
{
	const auto& religion = faith.getReligion();
	if (!religion)
		return std::nullopt;
	const auto& group = religionGroupMapper.getEU5ReligionGroup(religion->getName(), religion->getFamily());
	if (!group)
	{
		Log(LogLevel::Debug) << "CK3 faith " << faith.getName() << " can't become an EU5 religion: neither its religion " << religion->getName()
									<< " nor its family " << religion->getFamily() << " has an EU5 religion group.";
		return std::nullopt;
	}

	NewReligion newReligion;
	const auto& sanitized = CharacterManager::sanitizeKey(faith.getName());
	newReligion.key = "ck3_" + (sanitized.empty() ? std::to_string(faith.getID()) : sanitized);
	if (std::ranges::any_of(newReligions, [&newReligion](const NewReligion& other) {
			 return other.key == newReligion.key;
		 }))
		newReligion.key += "_" + std::to_string(faith.getID());
	newReligion.group = *group;

	const auto& lookalike = pickLookalike(faith, *group);
	if (lookalike)
	{
		const auto& model = eu5Religions.at(*lookalike);
		newReligion.lookalike = *lookalike;
		newReligion.tags = model.tags;
		newReligion.language = model.language;
		newReligion.color = model.color;
	}
	if (faith.getColor())
		newReligion.color = faith.getColor();
	newReligion.icon = faith.getIcon();

	// The save has the faith's names as the player read them.
	const auto& name = faith.getCustomName().empty() ? faith.getName() : faith.getCustomName();
	newReligion.names.emplace("english", name);
	newReligion.adjectives.emplace("english", faith.getCustomAdjective().empty() ? name : faith.getCustomAdjective());
	if (!faith.getDescription().empty())
		newReligion.descriptions.emplace("english", faith.getDescription());

	Log(LogLevel::Info) << "<> CK3 faith " << faith.getName() << " becomes " << newReligion.key << " (" << newReligion.group
							  << (lookalike ? ", like " + *lookalike : std::string()) << ").";
	newReligions.emplace_back(newReligion);
	return newReligion.key;
}

bool EU5::CultureManager::isOfGroup(const std::optional<std::string>& eu5Religion, const std::string& group) const
{
	const auto& religionItr = eu5Religion ? eu5Religions.find(*eu5Religion) : eu5Religions.end();
	return religionItr != eu5Religions.end() && religionItr->second.group == group;
}

std::optional<std::string> EU5::CultureManager::pickLookalike(const CK3::Faith& faith, const std::string& group) const
{
	if (!faith.getTemplate().empty() && faith.getTemplate() != faith.getName())
		if (const auto& match = religionMapper.getEU5Religion(faith.getTemplate(), faith.getReligiousHeadName()); isOfGroup(match, group))
			return match;
	if (faith.getReligion())
		for (const auto& sibling: faith.getReligion()->getFaiths() | std::views::values)
			if (sibling && sibling->getID() != faith.getID())
				if (const auto& match = religionMapper.getEU5Religion(sibling->getName(), sibling->getReligiousHeadName()); isOfGroup(match, group))
					return match;
	// Anyone of its group with a look; failing that (EU5's Asian folk religions have no gfx tags), anyone, for the icon.
	for (const auto withTags: {true, false})
		for (const auto& [name, eu5Religion]: eu5Religions)
			if (eu5Religion.group == group && (!withTags || !eu5Religion.tags.empty()))
				return name;
	return std::nullopt;
}

std::map<std::filesystem::path, std::filesystem::path> EU5::CultureManager::getReligionIcons(const commonItems::ModFilesystem& ck3FS,
	 const commonItems::ModFilesystem& eu5FS) const
{
	std::map<std::filesystem::path, std::filesystem::path> icons;
	for (const auto& religion: newReligions)
	{
		const auto& target = std::filesystem::path("main_menu/gfx/interface/icons/religion") / (religion.key + ".dds");
		std::optional<std::filesystem::path> source;
		if (!religion.icon.empty())
			source = ck3FS.GetActualFileLocation("gfx/interface/icons/faith/" + religion.icon + ".dds");
		if (!source && !religion.lookalike.empty())
			source = eu5FS.GetActualFileLocation("main_menu/gfx/interface/icons/religion/" + religion.lookalike + ".dds");
		if (source)
			icons.emplace(target, *source);
		else
			Log(LogLevel::Warning) << "Neither CK3 nor EU5 has an icon for " << religion.key << " (CK3 icon " << religion.icon << "). It will show none.";
	}
	return icons;
}

std::optional<std::string> EU5::CultureManager::getCultureLanguage(const std::string& culture) const
{
	if (const auto& newItr = std::ranges::find(newCultures, culture, &NewCulture::key); newItr != newCultures.end())
		return newItr->language.empty() ? std::nullopt : std::optional(newItr->language);
	if (const auto& vanillaItr = eu5Cultures.find(culture); vanillaItr != eu5Cultures.end() && !vanillaItr->second.getLanguage().empty())
		return vanillaItr->second.getLanguage();
	return std::nullopt;
}

std::optional<std::string> EU5::CultureManager::getGroupLanguage(const std::string& cultureGroup) const
{
	std::map<std::string, int> speakers;
	for (const auto& definition: eu5Cultures | std::views::values)
		if (!definition.getLanguage().empty() && std::ranges::find(definition.getCultureGroups(), cultureGroup) != definition.getCultureGroups().end())
			++speakers[definition.getLanguage()];
	if (speakers.empty())
		return std::nullopt;
	// The most spoken; on a tie, the first by name, so every run picks the same.
	return std::ranges::max_element(speakers, [](const auto& lhs, const auto& rhs) {
		return lhs.second < rhs.second;
	})->first;
}

std::optional<std::string> EU5::CultureManager::createCulture(const CK3::Culture& culture,
	 const std::string& eu5Religion,
	 const std::set<std::string>& eu5Geography,
	 const std::string& eu5OwnerTag)
{
	if (const auto& createdItr = createdCultures.find(culture.getID()); createdItr != createdCultures.end())
		return createdItr->second;

	NewCulture newCulture;
	const auto& sanitized = CharacterManager::sanitizeKey(culture.getName());
	newCulture.key = "ck3_" + (sanitized.empty() ? std::to_string(culture.getID()) : sanitized);
	if (std::ranges::any_of(newCultures, [&newCulture](const NewCulture& other) {
			 return other.key == newCulture.key;
		 }))
		newCulture.key += "_" + std::to_string(culture.getID());

	const auto& parent = findParentCulture(culture, eu5Religion, eu5Geography, eu5OwnerTag, 0);
	std::optional<CultureParser> parentDefinition;
	if (parent)
		parentDefinition = eu5Cultures.at(*parent);

	newCulture.language = languageMapper.getEU5Language(culture.getLanguage()).value_or("");
	if (newCulture.language.empty() && parentDefinition)
		newCulture.language = parentDefinition->getLanguage();
	newCulture.cultureGroups = gatherCultureGroups(culture, eu5Religion, eu5Geography, eu5OwnerTag);
	// A language EU5 doesn't know (Etruscan, Gothic) borrows the one its family speaks most. A heritage EU5 has no group for
	// (Albanians) leaves the culture groupless, as EU5 leaves its own.
	if (newCulture.language.empty() && !newCulture.cultureGroups.empty())
	{
		newCulture.language = getGroupLanguage(newCulture.cultureGroups.front()).value_or("");
		if (!newCulture.language.empty())
			Log(LogLevel::Debug) << "CK3 language " << culture.getLanguage() << " has no EU5 language; " << culture.getName() << " speaks " << newCulture.language
										<< " like most of " << newCulture.cultureGroups.front() << ".";
	}
	if (newCulture.language.empty())
	{
		Log(LogLevel::Warning) << "CK3 culture " << culture.getName() << " has no EU5 culture, and we can't make one: neither its language "
									  << culture.getLanguage() << " nor its heritage " << culture.getHeritage()
									  << " leads to an EU5 language. Map one in language_map.txt or cultureGroups_map.txt.";
		createdCultures.emplace(culture.getID(), std::nullopt);
		return std::nullopt;
	}

	newCulture.tags = pickLook(parentDefinition, newCulture.cultureGroups, newCulture.language);
	newCulture.color = culture.getColor();
	if (!newCulture.color && parentDefinition)
		newCulture.color = parentDefinition->getColor();
	newCulture.names = culture.getLocalizedNames();
	if (newCulture.names.empty())
		newCulture.names.emplace("english", culture.getName());

	makeDialect(culture, newCulture);
	if (const auto& spokenItr = speakableAs.find(newCulture.language); spokenItr != speakableAs.end())
		newCulture.language = spokenItr->second;

	Log(LogLevel::Info) << "<> CK3 culture " << culture.getName() << " becomes " << newCulture.key << " (" << newCulture.language
							  << (parent ? ", like " + *parent : std::string()) << ").";
	createdCultures.emplace(culture.getID(), newCulture.key);
	newCultures.emplace_back(newCulture);
	return newCulture.key;
}

std::set<std::string> EU5::CultureManager::pickLook(const std::optional<CultureParser>& parentDefinition,
	 const std::vector<std::string>& cultureGroups,
	 const std::string& language) const
{
	// EU5 wants every culture to look like something, so whoever has no look to give is passed over.
	if (parentDefinition && !parentDefinition->getTags().empty())
		return parentDefinition->getTags();
	if (!parentDefinition && !cultureGroups.empty())
		for (const auto& definition: eu5Cultures | std::views::values)
			if (std::ranges::find(definition.getCultureGroups(), cultureGroups.front()) != definition.getCultureGroups().end() && !definition.getTags().empty())
				return definition.getTags();
	for (const auto& definition: eu5Cultures | std::views::values)
		if (definition.getLanguage() == language && !definition.getTags().empty())
			return definition.getTags();
	return {};
}

std::map<std::string, std::map<std::string, std::string>> EU5::CultureManager::getLocalizations() const
{
	std::map<std::string, std::map<std::string, std::string>> localizations;
	for (const auto& culture: newCultures)
	{
		localizations.emplace(culture.key, culture.names);
		if (culture.language == culture.key + "_dialect")
			localizations.emplace(culture.language, culture.names); // A dialect is named for its people.
	}
	for (const auto& religion: newReligions)
	{
		localizations.emplace(religion.key, religion.names);
		localizations.emplace(religion.key + "_ADJ", religion.adjectives);
		if (!religion.descriptions.empty())
			localizations.emplace(religion.key + "_desc", religion.descriptions);
	}

	// EU5 shows a name as it is unless it is a localization key. Those CK3 names that read as written need nothing;
	// GO_dke must become Gödke.
	for (const auto& dialect: newDialects)
		for (const auto& names: {dialect.maleNames, dialect.femaleNames})
			for (const auto& name: names)
				if (const auto& locItr = nameLocalizations.find(name); locItr != nameLocalizations.end())
					if (std::ranges::any_of(locItr->second | std::views::values, [&name](const std::string& text) {
							 return text != name;
						 }))
						localizations.emplace(name, locItr->second);
	return localizations;
}

void EU5::CultureManager::makeDialect(const CK3::Culture& culture, NewCulture& newCulture)
{
	NewDialect dialect;
	for (const auto& listName: culture.getNameLists())
	{
		const auto& listItr = nameLists.find(listName);
		if (listItr == nameLists.end())
			continue;
		for (const auto& name: listItr->second.getMaleNames())
			if (std::ranges::find(dialect.maleNames, name) == dialect.maleNames.end())
				dialect.maleNames.emplace_back(name);
		for (const auto& name: listItr->second.getFemaleNames())
			if (std::ranges::find(dialect.femaleNames, name) == dialect.femaleNames.end())
				dialect.femaleNames.emplace_back(name);
	}
	if (dialect.maleNames.empty() || dialect.femaleNames.empty())
		return; // Without both male and female names a dialect can't name everyone. The culture keeps its language's names.

	// EU5 has no dialects of dialects. If the culture speaks a dialect, ours becomes a dialect of the same language.
	dialect.language = newCulture.language;
	if (const auto& languageItr = dialectLanguages.find(newCulture.language); languageItr != dialectLanguages.end())
		dialect.language = languageItr->second;
	dialect.key = newCulture.key + "_dialect";
	newCulture.language = dialect.key;
	newDialects.emplace_back(dialect);
}
