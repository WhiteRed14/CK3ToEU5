#include "CountryManager.h"
#include "CharacterManager/CK3Character.h"
#include "CharacterManager/CharacterDomain.h"
#include "CultureManager/CK3Culture.h"
#include "DynastyManager/CK3Dynasty.h"
#include "DynastyManager/CK3House.h"
#include "LandedTitlesLoader/LandedTitle.h"
#include "Log.h"
#include "ProvinceManager/CK3Province.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Rite.h"
#include "TitleManager/Title.h"
#include <algorithm>
#include <cmath>
#include <ranges>

namespace
{
const std::set<std::string> genderLaws{"male_only_law", "male_preference_law", "equal_law", "female_preference_law", "female_only_law"};

bool isPagan(const std::string& religionGroup)
{
	// EU5's folk religions and the tonal (Mesoamerican) faiths are what its is_country_religion_pagan means.
	return religionGroup.starts_with("folk_") || religionGroup == "tonal_group";
}
} // namespace

void EU5::CountryManager::importCK3Realms(const std::map<std::string, std::shared_ptr<CK3::Title>>& independentTitles,
	 mappers::TitleTagMapper& titleTagMapper,
	 const mappers::ProvinceMapper& provinceMapper)
{
	Log(LogLevel::Info) << "-> Making countries of CK3's realms.";
	for (const auto& [name, title]: independentTitles)
	{
		if (!title || (title->getOwnedDFCounties().empty() && !isBaronyRealm(*title)))
			continue; // Titular, or a landless adventurer. Neither has a place on EU5's map.

		const auto& capital = getCapitalLocation(*title, provinceMapper);
		std::string englishName;
		if (const auto& nameItr = title->getLocalizedNames().find("english"); nameItr != title->getLocalizedNames().end())
			englishName = nameItr->second;
		const auto& tag = titleTagMapper.getTagForTitle(name, capital.value_or(""), englishName);
		if (!tag)
		{
			Log(LogLevel::Warning) << "No tag for " << name << ". It will not be a country.";
			continue;
		}
		if (countries.contains(*tag))
		{
			Log(LogLevel::Warning) << name << " got " << *tag << ", which " << countries.at(*tag)->getSourceTitle()->getName() << " already has. Skipping it.";
			continue;
		}
		const auto country = std::make_shared<Country>(*tag);
		country->setSourceTitle(title);
		countries.emplace(*tag, country);
		if (capital)
			wantedCapitals.emplace(*tag, *capital);
	}
	Log(LogLevel::Info) << "<> " << countries.size() << " realms made countries.";
}

bool EU5::CountryManager::isBaronyRealm(const CK3::Title& title)
{
	return title.getLevel() == CK3::LEVEL::BARONY && title.getProvince() != nullptr;
}

std::optional<std::string> EU5::CountryManager::getCapitalLocation(const CK3::Title& title, const mappers::ProvinceMapper& provinceMapper)
{
	// Fork (plan 9): a barony realm (a split-off free city or bishopric) sits in its own barony.
	if (isBaronyRealm(title))
	{
		const auto& locations = provinceMapper.getEU5Locations(title.getProvince()->getID());
		if (locations.empty())
			return std::nullopt;
		return locations.front();
	}
	// The capital county's capital barony, or any barony of it that lands somewhere.
	const auto& county = title.getCapital();
	if (!county)
		return std::nullopt;
	std::optional<std::string> fallback;
	for (const auto& barony: county->getDJVassals() | std::views::values)
	{
		if (!barony || !barony->getProvince())
			continue;
		const auto& locations = provinceMapper.getEU5Locations(barony->getProvince()->getID());
		if (locations.empty())
			continue;
		if (barony->isCountyCapitalBarony())
			return locations.front();
		if (!fallback)
			fallback = locations.front();
	}
	return fallback;
}

void EU5::CountryManager::dropLandless()
{
	// A realm with no location: other realms outvoted it for all of them, or its baronies map onto wasteland. That is expected, so
	// it goes into the log at debug level only.
	const auto dropped = std::erase_if(countries, [](const auto& country) {
		if (!country.second->getLocations().empty())
			return false;
		Log(LogLevel::Debug) << country.first << " (" << country.second->getSourceTitle()->getName() << ") got no location in the end.";
		return true;
	});
	if (dropped > 0)
		Log(LogLevel::Info) << "<> " << dropped << " realms got no location in the end and will not be countries.";
}

std::set<std::string> EU5::CountryManager::getTags() const
{
	const auto& tags = countries | std::views::keys;
	return {tags.begin(), tags.end()};
}

std::set<std::string> EU5::CountryManager::getCapitals() const
{
	std::set<std::string> capitals;
	for (const auto& country: countries | std::views::values)
		if (!country->getDetails().capital.empty())
			capitals.emplace(country->getDetails().capital);
	return capitals;
}

std::string EU5::CountryManager::pickCapital(const std::string& wantedCapital, const std::set<std::string>& ownedLocations)
{
	if (ownedLocations.contains(wantedCapital))
		return wantedCapital;
	if (ownedLocations.empty())
		return {};
	return *ownedLocations.begin();
}

std::optional<std::string> EU5::CountryManager::pickHeirSelection(const std::set<std::string>& laws, const mappers::SuccessionMapper& successionMapper)
{
	std::string genderLaw;
	for (const auto& law: laws)
		if (genderLaws.contains(law))
			genderLaw = law;
	for (const auto& law: laws)
		if (!genderLaws.contains(law))
			if (const auto& match = successionMapper.getHeirSelection(law, genderLaw))
				return match;
	return std::nullopt;
}

std::string EU5::CountryManager::getTier(const CK3::Title& title)
{
	switch (title.getLevel())
	{
		case CK3::LEVEL::BARONY:
			return "barony";
		case CK3::LEVEL::COUNTY:
			return "county";
		case CK3::LEVEL::DUCHY:
			return "duchy";
		case CK3::LEVEL::KINGDOM:
			return "kingdom";
		case CK3::LEVEL::EMPIRE:
			return "empire";
		case CK3::LEVEL::HEGEMONY:
			return "hegemony";
	}
	return "county";
}

void EU5::CountryManager::convertGovernment(const std::string& tag,
	 const CK3::Title& title,
	 CountryDetails& details,
	 const mappers::GovernmentMapper& governmentMapper,
	 const mappers::SuccessionMapper& successionMapper)
{
	const auto& government = governmentMapper.matchGovernment(title.getHolderGovernment(), title.getName());
	if (government)
	{
		details.governmentType = government->getEU5GovernmentType();
		details.reforms.insert(government->getReforms().begin(), government->getReforms().end());
		details.heirSelection = government->getHeirSelection().value_or("");
		details.laws.insert(government->getLaws().begin(), government->getLaws().end());
	}
	else
		Log(LogLevel::Warning) << tag << ": no government for " << title.getName() << "'s " << title.getHolderGovernment() << ". EU5 will pick one.";
	// The title's CK3 succession law overrides the government link's default heir selection. Not for a link written for this one
	// title (the Papacy): that link knows the title better than its law does.
	if (!government || !government->getCK3Title())
		if (const auto& heirSelection = pickHeirSelection(title.getLaws(), successionMapper))
			details.heirSelection = *heirSelection;
}

std::string EU5::CountryManager::getPeople(const std::optional<long long>& ck3Culture, const std::string& eu5Culture)
{
	return ck3Culture ? "ck3 " + std::to_string(*ck3Culture) : "eu5 " + eu5Culture;
}

std::string EU5::CountryManager::pickCountryCulture(const std::string& rulerPeople,
	 const std::string& rulerCulture,
	 const std::map<std::pair<std::string, std::string>, double>& peoples,
	 const Configuration::COUNTRYCULTURE countryCulture)
{
	return pickByPeople(rulerPeople,
		 rulerCulture,
		 peoples,
		 countryCulture == Configuration::COUNTRYCULTURE::Ruler,
		 countryCulture == Configuration::COUNTRYCULTURE::RulerIfQuarter);
}

std::string EU5::CountryManager::pickCountryReligion(const std::string& rulerReligion,
	 const std::map<std::string, double>& believers,
	 const Configuration::COUNTRYRELIGION countryReligion)
{
	std::map<std::pair<std::string, std::string>, double> peoples;
	for (const auto& [religion, size]: believers)
		peoples.emplace(std::pair{religion, religion}, size);
	return pickByPeople({},
		 rulerReligion,
		 peoples,
		 countryReligion == Configuration::COUNTRYRELIGION::Ruler,
		 countryReligion == Configuration::COUNTRYRELIGION::RulerIfQuarter);
}

std::string EU5::CountryManager::pickByPeople(const std::string& rulerPeople,
	 const std::string& rulerValue,
	 const std::map<std::pair<std::string, std::string>, double>& peoples,
	 const bool rulerFirst,
	 const bool quarterIsEnough)
{
	if (rulerFirst && !rulerValue.empty())
		return rulerValue;

	std::map<std::string, double> sizes; // people -> how many
	auto everyone = 0.0;
	auto rulers = 0.0;
	for (const auto& [key, size]: peoples)
	{
		const auto& [people, culture] = key;
		sizes[people] += size;
		everyone += size;
		if (!rulerValue.empty() && ((!rulerPeople.empty() && people == rulerPeople) || culture == rulerValue))
			rulers += size;
	}
	// The map's order breaks a tie: the same people every run.
	const auto& most = std::ranges::max_element(sizes, {}, [](const auto& entry) {
		return entry.second;
	});
	if (most == sizes.end() || everyone <= 0)
		return rulerValue;
	if (!rulerValue.empty())
	{
		if (rulers >= most->second)
			return rulerValue;
		if (quarterIsEnough && rulers >= rulerShare * everyone)
			return rulerValue;
	}

	std::string biggest;
	auto biggestSize = 0.0;
	for (const auto& [key, size]: peoples)
		if (key.first == most->first && size > biggestSize)
		{
			biggest = key.second;
			biggestSize = size;
		}
	return biggest;
}

EU5::CountryManager::TookPeoples EU5::CountryManager::convertCultureAndReligion(const std::string& tag,
	 const CK3::Title& title,
	 const std::set<std::string>& ownedLocations,
	 CountryDetails& details,
	 const LocationManager& locationManager,
	 CultureManager& cultureManager,
	 const RegionManager& regionManager,
	 const Configuration::COUNTRYCULTURE countryCulture,
	 const Configuration::COUNTRYRELIGION countryReligion)
{
	std::string rulerPeople;
	std::string rulerCulture;
	std::string rulerReligion;
	if (const auto& holder = title.getHolder())
	{
		details.gold = pickStartingGold(holder->getGold());
		if (const auto& rite = holder->getRite(); rite && rite->getFaith())
			rulerReligion = cultureManager.matchReligion(*rite->getFaith()).value_or("");
		// The ruler's culture is matched with the ruler's own faith, whatever the country's.
		if (const auto& culture = holder->getCulture(); culture && !details.capital.empty())
		{
			rulerPeople = getPeople(culture->getID(), {});
			rulerCulture =
				 cultureManager.matchCulture(*culture, rulerReligion, LocationManager::getGeography(details.capital, regionManager), tag).value_or("");
		}
	}
	std::map<std::pair<std::string, std::string>, double> peoples;
	std::map<std::string, double> believers;
	for (const auto& location: ownedLocations)
		if (const auto& locationItr = locationManager.getLocations().find(location); locationItr != locationManager.getLocations().end())
			for (const auto& pop: locationItr->second->getPops())
			{
				if (countryCulture != Configuration::COUNTRYCULTURE::Ruler && !pop.culture.empty())
					peoples[{getPeople(locationItr->second->getSourceCulture(), pop.culture), pop.culture}] += pop.size;
				if (countryReligion != Configuration::COUNTRYRELIGION::Ruler && !pop.religion.empty())
					believers[pop.religion] += pop.size;
			}

	TookPeoples took;
	details.culture = pickCountryCulture(rulerPeople, rulerCulture, peoples, countryCulture);
	took.culture = !rulerCulture.empty() && details.culture != rulerCulture;
	if (took.culture)
		Log(LogLevel::Debug) << tag << " (" << title.getName() << ") is " << details.culture << " like most of its people, not " << rulerCulture
									<< " like its ruler.";
	details.religion = pickCountryReligion(rulerReligion, believers, countryReligion);
	took.religion = !rulerReligion.empty() && details.religion != rulerReligion;
	if (took.religion)
		Log(LogLevel::Debug) << tag << " (" << title.getName() << ") is " << details.religion << " like most of its people, not " << rulerReligion
									<< " like its ruler.";
	if ((details.culture.empty() || details.religion.empty()) && locationManager.getLocations().contains(details.capital))
	{
		const auto& pops = locationManager.getLocations().at(details.capital)->getPops();
		const auto& biggest = std::ranges::max_element(pops, {}, &Pop::size);
		if (biggest != pops.end())
		{
			if (details.culture.empty())
				details.culture = biggest->culture;
			if (details.religion.empty())
				details.religion = biggest->religion;
		}
	}
	if (details.culture.empty() || details.religion.empty())
		Log(LogLevel::Warning) << tag << " (" << title.getName() << ") has no culture or no religion. EU5 will be upset.";
	return took;
}

void EU5::CountryManager::convertCountries(const LocationManager& locationManager,
	 const mappers::CountryRankMapper& countryRankMapper,
	 const mappers::GovernmentMapper& governmentMapper,
	 const mappers::SuccessionMapper& successionMapper,
	 CultureManager& cultureManager,
	 const RegionManager& regionManager,
	 const Configuration::COUNTRYCULTURE countryCulture,
	 const Configuration::COUNTRYRELIGION countryReligion)
{
	Log(LogLevel::Info) << "-> Dressing up the countries.";
	auto tookPeoplesCulture = 0;
	auto tookPeoplesReligion = 0;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		auto& details = country->getDetails();
		details.capital = pickCapital(wantedCapitals.contains(tag) ? wantedCapitals.at(tag) : std::string(), country->getLocations());
		details.rank = countryRankMapper.getEU5CountryRank(getTier(*title)).value_or("rank_county");
		details.color = title->getColor();

		convertGovernment(tag, *title, details, governmentMapper, successionMapper);
		const auto took =
			 convertCultureAndReligion(tag, *title, country->getLocations(), details, locationManager, cultureManager, regionManager, countryCulture, countryReligion);
		tookPeoplesCulture += took.culture;
		tookPeoplesReligion += took.religion;
		// The court language is always written out, as the culture's own. Left unsaid, a setup template may bring another
		// (lithuanian_monarchy sets Belarusian).
		if (const auto& language = cultureManager.getCultureLanguage(details.culture))
			details.courtLanguage = *language;

		for (const auto& [language, name]: title->getLocalizedNames())
			details.names.emplace(language, name);
		for (const auto& [language, adjective]: title->getLocalizedAdjectives())
			details.adjectives.emplace(language, adjective);
	}
	Log(LogLevel::Info) << "<> " << countries.size() << " countries dressed.";
	if (countryCulture != Configuration::COUNTRYCULTURE::Ruler)
		Log(LogLevel::Info) << "<> " << tookPeoplesCulture << " countries took their people's culture over their ruler's.";
	if (countryReligion != Configuration::COUNTRYRELIGION::Ruler)
		Log(LogLevel::Info) << "<> " << tookPeoplesReligion << " countries took their people's faith over their ruler's.";
}

void EU5::CountryManager::assignReligiousSchools(const std::map<std::string, VanillaCountry>& vanillaCountries,
	 const std::map<std::string, std::string>& religions)
{
	std::map<std::string, std::pair<std::string, std::string>> vanillaSchools;
	for (const auto& [tag, vanillaCountry]: vanillaCountries)
	{
		const auto& religionItr = religions.find(tag);
		if (religionItr == religions.end())
			continue;
		for (const auto& [key, raw]: vanillaCountry.getItems())
		{
			if (key != "religious_school" || !raw.starts_with("= "))
				continue;
			for (const auto& location: vanillaCountry.getLocations())
				vanillaSchools.emplace(location, std::pair{religionItr->second, raw.substr(2)});
		}
	}

	auto count = 0;
	for (const auto& country: countries | std::views::values)
	{
		auto& details = country->getDetails();
		if (country->isVanilla() || details.religion.empty())
			continue;
		if (const auto& school = pickReligiousSchool(details.religion, details.capital, vanillaSchools))
		{
			details.religiousSchool = *school;
			++count;
		}
	}
	Log(LogLevel::Info) << "<> " << count << " countries follow a religious school.";
}

std::optional<std::string> EU5::CountryManager::pickReligiousSchool(const std::string& religion,
	 const std::string& capital,
	 const std::map<std::string, std::pair<std::string, std::string>>& vanillaSchools)
{
	if (const auto& capitalItr = vanillaSchools.find(capital); capitalItr != vanillaSchools.end() && capitalItr->second.first == religion)
		return capitalItr->second.second;

	std::map<std::string, int> followers;
	for (const auto& [faith, school]: vanillaSchools | std::views::values)
		if (faith == religion)
			++followers[school];
	if (followers.empty())
		return std::nullopt;
	return std::ranges::max_element(followers, {}, [](const auto& entry) {
		return entry.second;
	})->first;
}

std::pair<std::map<std::string, std::string>, std::map<std::string, std::string>> EU5::CountryManager::pickNames(const CK3::Title& title,
	 const std::string& religionGroup)
{
	if (religionGroup == "muslim" && !title.getLocalizedOwnNames().empty())
		return {title.getLocalizedOwnNames(), title.getLocalizedOwnAdjectives()};
	return {title.getLocalizedNames(), title.getLocalizedAdjectives()};
}

void EU5::CountryManager::undoubleDynasticNames(const std::map<std::string, std::string>& religionGroups)
{
	auto counter = 0;
	for (const auto& country: countries | std::views::values)
	{
		const auto& title = country->getSourceTitle();
		if (!title || title->getLocalizedOwnNames().empty())
			continue;
		auto& details = country->getDetails();
		const auto& groupItr = religionGroups.find(details.religion);
		const auto& [names, adjectives] = pickNames(*title, groupItr != religionGroups.end() ? groupItr->second : "");
		if (names == title->getLocalizedNames())
			continue;
		details.names = names;
		details.adjectives = adjectives;
		Log(LogLevel::Debug) << country->getTag() << " (" << title->getName() << ") goes by its own name, EU5 names its dynasty already.";
		++counter;
	}
	Log(LogLevel::Info) << "<> " << counter << " Muslim realms named after their dynasties go by their titles' own names.";
}

EU5::Localizations EU5::CountryManager::getLocalizations() const
{
	Localizations localizations;
	for (const auto& [tag, country]: countries)
	{
		if (!country->getDetails().names.empty())
			localizations.emplace(tag, country->getDetails().names);
		if (!country->getDetails().adjectives.empty())
			localizations.emplace(tag + "_ADJ", country->getDetails().adjectives);
	}
	return localizations;
}

void EU5::CountryManager::applyTemplates(const mappers::CountryTemplateMapper& templateMapper,
	 const std::map<std::string, std::string>& religionGroups,
	 const RegionManager& regionManager,
	 const DefaultMapParser& defaultMapParser)
{
	auto templated = 0;
	std::vector<std::string> untemplated;
	for (const auto& [tag, country]: countries)
	{
		if (country->isVanilla() || country->getLocations().empty()) // Vanilla's keep their own; the landless aren't set up.
			continue;
		auto& details = country->getDetails();
		const auto& profile = getTemplateProfile(*country, religionGroups, regionManager, defaultMapParser);
		if (const auto& countryTemplate = templateMapper.getTemplate(profile))
		{
			details.includes = {*countryTemplate};
			++templated;
			continue;
		}
		untemplated.emplace_back(tag);
		Log(LogLevel::Debug) << tag << " (" << profile.government << ", " << profile.religion << ", " << details.capital << ") fits no country template.";
	}
	Log(LogLevel::Info) << "<> " << templated << " countries take a vanilla setup template.";
	if (!untemplated.empty())
		Log(LogLevel::Warning)
			 << untemplated.size()
			 << " countries fit no link of country_template_map.txt and go without laws, parliament and societal values. The debug log names them.";
}

mappers::CountryProfile EU5::CountryManager::getTemplateProfile(const Country& country,
	 const std::map<std::string, std::string>& religionGroups,
	 const RegionManager& regionManager,
	 const DefaultMapParser& defaultMapParser)
{
	const auto& details = country.getDetails();
	mappers::CountryProfile profile;
	profile.government = details.governmentType;
	profile.religion = details.religion;
	if (const auto& groupItr = religionGroups.find(details.religion); groupItr != religionGroups.end())
		profile.religionGroup = groupItr->second;
	if (!details.capital.empty())
		profile.geography = LocationManager::getGeography(details.capital, regionManager);
	profile.coastal = std::ranges::any_of(country.getLocations(), [&defaultMapParser](const std::string& location) {
		return defaultMapParser.isCoastal(location);
	});
	return profile;
}

std::optional<int> EU5::CountryManager::pickStartingGold(const double ck3Gold)
{
	// A CK3 king sits on hundreds to thousands of gold, an emperor on tens of thousands; EU5's rich start with hundreds. We take a
	// fifth of it, rounded to tens and kept within vanilla's own range. Under a hundred either way we say nothing, and EU5 gives the
	// country its default.
	constexpr double scale = 0.2;
	constexpr int lowest = -500;
	constexpr int highest = 2500;
	constexpr int notable = 100;
	const auto gold = std::clamp(static_cast<int>(std::lround(ck3Gold * scale / 10.0)) * 10, lowest, highest);
	if (std::abs(gold) < notable)
		return std::nullopt;
	return gold;
}

std::optional<int> EU5::CountryManager::pickCentralization(const std::set<std::string>& ck3Laws, const std::optional<int>& templateCentralization)
{
	std::optional<int> authority;
	for (auto level = 0; level <= 3; ++level)
		if (ck3Laws.contains("crown_authority_" + std::to_string(level)) || ck3Laws.contains("tribal_authority_" + std::to_string(level)))
			authority = level;
	if (!authority)
		return std::nullopt;
	constexpr int step = 20;
	return std::clamp(templateCentralization.value_or(0) + (1 - *authority) * step, -100, 100);
}

std::optional<std::string> EU5::CountryManager::pickMarriageLaw(const std::vector<std::string>& ck3Doctrines,
	 const std::string& governmentType,
	 const std::string& religion,
	 const std::string& religionGroup,
	 const std::optional<std::string>& templateLaw)
{
	if (governmentType == "theocracy") // A theocracy's marriage law comes with its template, whatever the faith's doctrines say.
		return std::nullopt;
	if (std::ranges::find(ck3Doctrines, "doctrine_monogamy") != ck3Doctrines.end())
	{
		if (templateLaw && *templateLaw == "monogamous_marriage")
			return std::nullopt;
		return "monogamous_marriage";
	}
	const auto manyWives = std::ranges::any_of(ck3Doctrines, [](const std::string& doctrine) {
		return doctrine == "doctrine_polygamy" || doctrine == "doctrine_concubines";
	});
	// A template that already allows several wives (muslim_marriage, polygyny, the dishu system) has the law that fits its region.
	if (!manyWives || (templateLaw && *templateLaw != "monogamous_marriage"))
		return std::nullopt;
	if (religionGroup == "muslim")
		return "muslim_marriage";
	if (isPagan(religionGroup) || religion == "hindu")
		return "polygyny";
	return std::nullopt; // EU5 has no law for several wives in any other faith. The template's monogamy stays.
}

std::optional<std::string> EU5::CountryManager::pickHeirReligionLaw(const std::string& heirSelection,
	 const HeirSelectionLoader& heirSelectionLoader,
	 const std::optional<std::string>& templateLaw)
{
	if (heirSelection.empty()) // We set no heir selection: the template's stays, and its heir religion law with it.
		return std::nullopt;
	if (heirSelectionLoader.hasSpecialSuccession(heirSelection))
	{
		if (templateLaw && *templateLaw == "heir_special_succession")
			return std::nullopt;
		return "heir_special_succession";
	}
	if (templateLaw && *templateLaw == "heir_special_succession")
		return "heir_same_religion";
	return std::nullopt;
}

void EU5::CountryManager::applyLaws(const SetupTemplateLoader& setupTemplateLoader,
	 const HeirSelectionLoader& heirSelectionLoader,
	 const std::map<std::string, std::string>& religionGroups)
{
	auto centralized = 0;
	auto married = 0;
	auto inherited = 0;
	for (const auto& country: countries | std::views::values)
	{
		const auto& title = country->getSourceTitle();
		if (country->isVanilla() || !title)
			continue;
		auto& details = country->getDetails();
		// A country without a template, or with one we don't know, moves from nothing: no laws, no centralization.
		SetupTemplate setupTemplate;
		if (!details.includes.empty())
			if (const auto& knownTemplate = setupTemplateLoader.getSetupTemplate(details.includes.front()))
				setupTemplate = *knownTemplate;

		// Crown and tribal authority are the ruler's realm laws, kept in their landed_data, not on the title.
		auto realmLaws = title->getLaws();
		if (const auto& holder = title->getHolder(); holder && holder->getDomain())
			realmLaws.insert(holder->getDomain()->getLaws().begin(), holder->getDomain()->getLaws().end());
		details.centralization = pickCentralization(realmLaws, setupTemplate.centralization);
		if (details.centralization)
			++centralized;

		std::vector<std::string> doctrines;
		if (const auto& holder = title->getHolder(); holder && holder->getRite() && holder->getRite()->getFaith())
			doctrines = holder->getRite()->getFaith()->getDoctrines();
		std::string religionGroup;
		if (const auto& groupItr = religionGroups.find(details.religion); groupItr != religionGroups.end())
			religionGroup = groupItr->second;
		if (const auto& marriageLaw = pickMarriageLaw(doctrines, details.governmentType, details.religion, religionGroup, setupTemplate.getLaw("marriage_law")))
		{
			details.laws["marriage_law"] = *marriageLaw;
			++married;
		}

		if (const auto& heirReligionLaw = pickHeirReligionLaw(details.heirSelection, heirSelectionLoader, setupTemplate.getLaw("heir_religion_law")))
		{
			details.laws["heir_religion_law"] = *heirReligionLaw;
			++inherited;
		}
	}
	Log(LogLevel::Info) << "<> " << centralized << " countries centralized per CK3, " << married << " marry as their faith does, " << inherited
							  << " had their heir religion law fit to their heir selection.";
}
