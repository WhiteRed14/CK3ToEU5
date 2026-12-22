#ifndef EU5_COUNTRY_MANAGER_H
#define EU5_COUNTRY_MANAGER_H
#include "CountryRankMapper/CountryRankMapper.h"
#include "CountryTemplateMapper/CountryTemplateMapper.h"
#include "Configuration.h"
#include "CultureManager/EU5CultureManager.h"
#include "DefaultMapParser/DefaultMapParser.h"
#include "EU5Country.h"
#include "GovernmentMapper/GovernmentMapper.h"
#include "HeirSelectionLoader/HeirSelectionLoader.h"
#include "LocationManager/LocationManager.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "RegionManager/RegionManager.h"
#include "SetupTemplateLoader/SetupTemplateLoader.h"
#include "SuccessionMapper/SuccessionMapper.h"
#include "TitleTagMapper/TitleTagMapper.h"
#include "VanillaSetupLoader/VanillaCountry.h"
#include <map>
#include <memory>
#include <set>
#include <string>

/* Every independent CK3 realm with land becomes an EU5 country. First we hand out tags, asking the tag mappings with the realm's
 * capital, so that k_france sitting in Paris is FRA. Once the locations are shared out we know what each realm really got, and
 * fill in the rest: capital, rank, government and heir selection, culture and religion from the ruler or the people (as the
 * country_culture and country_religion options ask), colors and names.
 *
 * A realm that ends up with no location at all (its whole land mapped onto someone else's) is no country.
 */

namespace CK3
{
class House;
class Title;
} // namespace CK3

namespace EU5
{
using Localizations = std::map<std::string, std::map<std::string, std::string>>; // key -> language -> text

class CountryManager
{
  public:
	void importCK3Realms(const std::map<std::string, std::shared_ptr<CK3::Title>>& independentTitles,
		 mappers::TitleTagMapper& titleTagMapper,
		 const mappers::ProvinceMapper& provinceMapper);
	void dropLandless();
	// After convertCountries: the vanilla setup template each country includes, for the laws, privileges, parliament and societal
	// values vanilla countries get from theirs. religionGroups: EU5 religion -> its group, ours included.
	void applyTemplates(const mappers::CountryTemplateMapper& templateMapper,
		 const std::map<std::string, std::string>& religionGroups,
		 const RegionManager& regionManager,
		 const DefaultMapParser& defaultMapParser);
	// After applyTemplates: what CK3 knows better than the template. How centralized the realm is, from its crown or tribal authority,
	// around the template's value. The marriage law its faith's doctrines ask for, where EU5 allows it. And an heir religion law that fits
	// the heir selection we gave it: an elected theocrat has no heir of the ruler's religion, anyone else has nothing but.
	void applyLaws(const SetupTemplateLoader& setupTemplateLoader,
		 const HeirSelectionLoader& heirSelectionLoader,
		 const std::map<std::string, std::string>& religionGroups);
	// After convertCountries: a country of a faith with schools - Sunni, Shia, Hindu - follows one, as vanilla's do. Before CK3
	// cuts into vanilla's countries. religions: tag -> the faith vanilla's country definitions give it.
	void assignReligiousSchools(const std::map<std::string, VanillaCountry>& vanillaCountries, const std::map<std::string, std::string>& religions);
	// After convertCountries: a Muslim realm CK3 named after its dynasty goes by its title's own name. EU5 puts the ruler's dynasty before a
	// Muslim country's name (country_name_construction_sultanate), and Almoravid Sultanate of Almoravid says it twice. Elsewhere the
	// dynasty is the name. religionGroups: EU5 religion -> its group, ours included.
	void undoubleDynasticNames(const std::map<std::string, std::string>& religionGroups);
	void convertCountries(const LocationManager& locationManager,
		 const mappers::CountryRankMapper& countryRankMapper,
		 const mappers::GovernmentMapper& governmentMapper,
		 const mappers::SuccessionMapper& successionMapper,
		 CultureManager& cultureManager,
		 const RegionManager& regionManager,
		 Configuration::COUNTRYCULTURE countryCulture = Configuration::COUNTRYCULTURE::Ruler,
		 Configuration::COUNTRYRELIGION countryReligion = Configuration::COUNTRYRELIGION::Ruler);

	[[nodiscard]] const auto& getCountries() const { return countries; }
	[[nodiscard]] std::set<std::string> getTags() const;
	[[nodiscard]] std::set<std::string> getCapitals() const;
	[[nodiscard]] Localizations getLocalizations() const;

	// The capital we had in mind, if the realm still owns it; otherwise its best guess among what it does own.
	[[nodiscard]] static std::string pickCapital(const std::string& wantedCapital, const std::set<std::string>& ownedLocations);
	// CK3 keeps the gender law next to the succession law. We need both to tell salic from cognatic.
	[[nodiscard]] static std::optional<std::string> pickHeirSelection(const std::set<std::string>& laws, const mappers::SuccessionMapper& successionMapper);
	[[nodiscard]] static std::string getTier(const CK3::Title& title);
	// CK3's gold, scaled to EU5's: vanilla sets a treasury only for the notably rich or indebted (Venice 500, Mali 2500, Denmark -500)
	// and leaves the rest to EU5. So do we.
	[[nodiscard]] static std::optional<int> pickStartingGold(double ck3Gold);
	// A country's primary culture, as the configuration asks: the ruler's, that of the people most of the country belongs to, or the
	// ruler's where at least a quarter of the country shares it. A people is a CK3 culture, which the regional culture map may split
	// over several EU5 cultures (Han over wu and liang); people of the ruler's CK3 culture or the ruler's EU5 culture are the ruler's own.
	// Where pops kept vanilla's culture, their EU5 culture is their people. peoples: (people, EU5 culture) -> how many hold it. A
	// people won by someone else's brings its biggest EU5 culture. Where the ruler has no culture or the country no people, the other
	// decides; empty if neither does.
	[[nodiscard]] static std::string pickCountryCulture(const std::string& rulerPeople,
		 const std::string& rulerCulture,
		 const std::map<std::pair<std::string, std::string>, double>& peoples,
		 Configuration::COUNTRYCULTURE countryCulture);
	// How pickCountryCulture names a people: "ck3 <culture ID>" or "eu5 <culture>".
	[[nodiscard]] static std::string getPeople(const std::optional<long long>& ck3Culture, const std::string& eu5Culture);
	// A country's religion, as the configuration asks, the same way: the ruler's, most people's, or the ruler's where at least a quarter
	// of the country shares it. Faiths are counted as EU5 religions: CK3 faiths EU5 has as one religion are one. believers: EU5
	// religion -> how many of the country's people hold it.
	[[nodiscard]] static std::string pickCountryReligion(const std::string& rulerReligion,
		 const std::map<std::string, double>& believers,
		 Configuration::COUNTRYRELIGION countryReligion);
	static constexpr double rulerShare = 0.25; // How many people must share the ruler's culture or faith, for RulerIfQuarter.
	// language -> name, and language -> adjective, for a country of this title and religion group. See undoubleDynasticNames.
	[[nodiscard]] static std::pair<std::map<std::string, std::string>, std::map<std::string, std::string>> pickNames(const CK3::Title& title,
		 const std::string& religionGroup);
	// Crown authority (or tribal authority) moves the template's value: limited authority is what the templates already describe,
	// each step up is 20 points more centralized, each down 20 more decentralized. No authority law, no opinion.
	[[nodiscard]] static std::optional<int> pickCentralization(const std::set<std::string>& ck3Laws, const std::optional<int>& templateCentralization);
	// doctrine_monogamy wants monogamous marriage, doctrine_polygamy and doctrine_concubines want more wives, where EU5 lets the faith
	// have them (muslim_marriage for Muslims, polygyny for pagans and Hindus). nullopt where the template's law already fits.
	[[nodiscard]] static std::optional<std::string> pickMarriageLaw(const std::vector<std::string>& ck3Doctrines,
		 const std::string& governmentType,
		 const std::string& religion,
		 const std::string& religionGroup,
		 const std::optional<std::string>& templateLaw);
	// nullopt where the template's law already fits the heir selection.
	[[nodiscard]] static std::optional<std::string> pickHeirReligionLaw(const std::string& heirSelection,
		 const HeirSelectionLoader& heirSelectionLoader,
		 const std::optional<std::string>& templateLaw);
	// The school of vanilla's holder of the capital, if it shares the faith; otherwise the school most of the faith's land follows.
	// vanillaSchools: location -> the faith and school of vanilla's country holding it.
	[[nodiscard]] static std::optional<std::string> pickReligiousSchool(const std::string& religion,
		 const std::string& capital,
		 const std::map<std::string, std::pair<std::string, std::string>>& vanillaSchools);
	// What the template map looks at: government, religion and its group, everything above the capital, and whether any of its land
	// has a port.
	[[nodiscard]] static mappers::CountryProfile getTemplateProfile(const Country& country,
		 const std::map<std::string, std::string>& religionGroups,
		 const RegionManager& regionManager,
		 const DefaultMapParser& defaultMapParser);

	// The location a realm wants as its capital: its capital county's capital barony's. Public for the fork (plan 9), which also
	// looks at it to place a split republic or theocracy in its scope.
	[[nodiscard]] static std::optional<std::string> getCapitalLocation(const CK3::Title& title, const mappers::ProvinceMapper& provinceMapper);
	// Fork (plan 9, republics_theocracies 3-4): a barony that is a realm of its own, a free city or bishopric split off its county by
	// EU5World::splitRepublicsTheocracies. It holds no county: it takes its own barony's location (LocationManager::assignLocations).
	[[nodiscard]] static bool isBaronyRealm(const CK3::Title& title);

  private:
	// Government type, reforms, laws and heir selection, from the title's government and succession law.
	static void convertGovernment(const std::string& tag,
		 const CK3::Title& title,
		 CountryDetails& details,
		 const mappers::GovernmentMapper& governmentMapper,
		 const mappers::SuccessionMapper& successionMapper);
	// The core of pickCountryCulture and pickCountryReligion. rulerFirst: the ruler's, if there is one. quarterIsEnough: the ruler's
	// where at least rulerShare of the people share it. Otherwise the ruler's only if their people are the biggest.
	[[nodiscard]] static std::string pickByPeople(const std::string& rulerPeople,
		 const std::string& rulerValue,
		 const std::map<std::pair<std::string, std::string>, double>& peoples,
		 bool rulerFirst,
		 bool quarterIsEnough);
	struct TookPeoples
	{
		bool culture = false;  // The country took a culture other than its ruler's.
		bool religion = false; // And a faith.
	};
	// Culture and faith picked by pickCountryCulture and pickCountryReligion. Failing those, the faith and culture of most people in its
	// capital.
	static TookPeoples convertCultureAndReligion(const std::string& tag,
		 const CK3::Title& title,
		 const std::set<std::string>& ownedLocations,
		 CountryDetails& details,
		 const LocationManager& locationManager,
		 CultureManager& cultureManager,
		 const RegionManager& regionManager,
		 Configuration::COUNTRYCULTURE countryCulture,
		 Configuration::COUNTRYRELIGION countryReligion);

	std::map<std::string, std::shared_ptr<Country>> countries;
	std::map<std::string, std::string> wantedCapitals; // tag -> location
};
} // namespace EU5

#endif // EU5_COUNTRY_MANAGER_H
