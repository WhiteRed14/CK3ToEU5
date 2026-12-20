#ifndef EU5_HOLY_SITE_MANAGER_H
#define EU5_HOLY_SITE_MANAGER_H
#include "Configuration.h"
#include "HolySiteLoader/HolySiteLoader.h"
#include "HolySiteMapper/HolySiteMapper.h"
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

/* CK3's holy sites become EU5's. A CK3 holy site is a barony revered by some faiths; an EU5 one is a location revered by some
 * religions, of one type (christian_holy_site, temple, city...) and one importance (1-5) for all of them. So one CK3 site may make
 * several EU5 ones: Jerusalem is a Christian holy site for the Christians, an Islamic one for the Muslims, a temple for the Jews.
 *
 * - Where: the location the barony's province maps to (the one named like the barony, or else the biggest), unless holy_sites.txt
 *   names another.
 * - Whose: the EU5 religions of the faiths that revere it. Faiths long dead whose religion we never made bring nothing.
 * - How important: holy_sites.txt, from whether the religion's faith holds it eminent and the relics enshrined there.
 * - What type: holy_sites.txt.
 *
 * With Add, a religion gets nothing where EU5 already has a holy site of it in that location. With Replace, EU5's own holy sites
 * lose every religion CK3 gives holy sites to (unless they are tied to a god or avatar and keep_gods is on), and only then do we
 * look for those that remain.
 *
 * A converted holy site in a converted city may also become a "city" holy site of its religions, as Varanasi is in EU5: if it is
 * eminent and its location has the development holy_sites.txt asks; with EminentAndDeveloped also if it is an ordinary holy site
 * with even more. Not for religions whose holy site there is a city already, nor where EU5 has a city holy site of theirs there.
 *
 * Lesser holy sites, as EU5's own cathedrals of importance 1 and 2: a CK3 building holy_sites.txt lists (a grand cathedral, the
 * Friday Mosque, Angkor Wat) makes one of the faith of the county it stands in, if that faith's religion fits the building. Not
 * where that religion has a holy site already, CK3's or EU5's; of several buildings in one location, the most important counts.
 * They never become holy cities, and Replace takes nothing from EU5 for them.
 */

namespace CK3
{
class LocalizationLoader;
class ReligionManager;
class TitleManager;
} // namespace CK3
namespace mappers
{
class ProvinceMapper;
}

namespace EU5
{
class CultureManager;
class Location;

struct HolySite
{
	std::string key;
	std::string location;
	std::string type;
	int importance = 1;
	std::vector<std::string> religions; // sorted
	std::string siteKey;						// the CK3 site it was made of, whose name it takes; empty for holy cities
	bool operator==(const HolySite& rhs) const = default;
};

// One EU5 religion at one CK3 holy site.
struct HolySiteClaim
{
	std::string siteKey; // our key for the CK3 site: ck3_<type>, or ck3_<type>_<location> if the type is there more than once
	std::string ck3Site; // CK3's holy site type: jerusalem, site_of_ancestors
	std::string location;
	std::string religion;
	bool eminent = false;
	int importance = 1;
	std::string type;
	bool operator==(const HolySiteClaim& rhs) const = default;
};

// What we need to know of a religion to type its holy sites.
struct HolySiteReligion
{
	std::string group;
	std::string lookalike; // for a religion CK3 made, the EU5 religion it looks like
};

class HolySiteManager
{
  public:
	// developments: location -> how developed CK3 left it. Converted locations only, like locations.
	void importHolySites(const CK3::ReligionManager& religionManager,
		 const CK3::TitleManager& titleManager,
		 const CK3::LocalizationLoader& localizationLoader,
		 const mappers::ProvinceMapper& provinceMapper,
		 const std::map<std::string, std::shared_ptr<Location>>& locations,
		 const std::map<std::string, double>& developments,
		 const CultureManager& cultureManager,
		 const std::map<std::string, HolySiteReligion>& religions,
		 const HolySiteLoader& vanillaHolySites,
		 const mappers::HolySiteMapper& holySiteMapper,
		 Configuration::HOLYSITES holySitesOption,
		 Configuration::HOLYSITECITIES holySiteCitiesOption,
		 Configuration::HOLYSITEBUILDINGS holySiteBuildingsOption);

	[[nodiscard]] const auto& getHolySites() const { return holySites; }
	[[nodiscard]] const auto& getVanillaFiles() const { return vanillaFiles; } // EU5's files we change: file name -> what's left in it
	[[nodiscard]] const auto& getLocalizations() const { return localizations; }

	// Each claim's type, from the rules unless it has one, with the shared rules applied over each CK3 site's religions.
	static void assignTypes(std::vector<HolySiteClaim>& claims,
		 const mappers::HolySiteMapper& holySiteMapper,
		 const std::map<std::string, HolySiteReligion>& religions);
	// The claims EU5 doesn't have already: no holy site of that religion in that location.
	[[nodiscard]] static std::vector<HolySiteClaim> dropKnown(const std::vector<HolySiteClaim>& claims, const std::vector<VanillaHolySite>& vanillaSites);
	// Of buildingClaims (siteKey unset), those whose religion has no CK3 holy site (siteClaims) in their location, and of those the
	// most important per location and religion, the first on ties. Their siteKey: ck3_<building>_<location>.
	[[nodiscard]] static std::vector<HolySiteClaim> pickBuildingClaims(const std::vector<HolySiteClaim>& buildingClaims,
		 const std::vector<HolySiteClaim>& siteClaims);
	// One EU5 holy site per CK3 site, type and importance.
	[[nodiscard]] static std::vector<HolySite> buildSites(const std::vector<HolySiteClaim>& claims);
	// ranks and developments: location -> its rank, its development.
	[[nodiscard]] static std::vector<HolySite> buildCities(const std::vector<HolySiteClaim>& claims,
		 const std::map<std::string, std::string>& ranks,
		 const std::map<std::string, double>& developments,
		 const mappers::HolySiteMapper& holySiteMapper,
		 Configuration::HOLYSITECITIES holySiteCitiesOption,
		 const std::vector<VanillaHolySite>& vanillaSites);
	// EU5's files, without the religions in replacedReligions (but for sites with a god or avatar, if keepGods). Only the files
	// that change; a site left with no religion goes.
	[[nodiscard]] static std::map<std::string, std::vector<VanillaHolySite>> replaceVanilla(
		 const std::map<std::string, std::vector<VanillaHolySite>>& vanillaFiles,
		 const std::set<std::string>& replacedReligions,
		 bool keepGods);
	// Of the locations a barony's province maps to: the one named like the barony, or the highest ranked, then most developed,
	// then the first.
	[[nodiscard]] static std::optional<std::string> pickLocation(const std::string& barony,
		 const std::vector<std::string>& candidates,
		 const std::map<std::string, std::string>& ranks,
		 const std::map<std::string, double>& developments);

  private:
	std::vector<HolySite> holySites;
	std::map<std::string, std::vector<VanillaHolySite>> vanillaFiles;
	std::map<std::string, std::map<std::string, std::string>> localizations; // key -> language -> text
};
} // namespace EU5

#endif // EU5_HOLY_SITE_MANAGER_H
