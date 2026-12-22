#ifndef CK3_TITLE_MANAGER_H
#define CK3_TITLE_MANAGER_H
#include "Color.h"
#include "Parser.h"
#include "Title.h"
#include <functional>
#include <map>
#include <vector>

/* landed_titles={ dynamic_templates={ { key="x_d_mc_0" tier=duchy } } landed_titles={ 202={ ... } 203=none } }
 *
 * Holds all titles from the save, by name, and does both the linking and the heavy lifting of shaping the CK3 realms into
 * something EU5 can use: HRE and empire shattering, finding independents, splitting off big vassals, gathering counties.
 * World calls the steps one by one, in the order they are declared below.
 */

namespace mappers
{
class ShatterEmpiresMapper;
}

namespace CK3
{
// Fork (shatter_level and shatter_hre_level choices 3 and 4): what becomes of the counties a duke's vassals hold under his
// duchy when the empire above him is shattered. The duke always keeps his duchy and the counties he holds himself; counties of
// his own vassal counts are what this is about. Barony vassals are never countries, and stay.
enum class COUNTY_SHATTER
{
	None,		// They stay in the duke's realm, as upstream (choices 1 and 2).
	Free,		// They go free: each count's land a country of its own. In the HRE they are members (choice 3).
	Subjects // They become the duke's subjects (Title::setGeneratedLiege, as split vassals). In the HRE members too (choice 4).
};

class CharacterManager;
class CoatOfArmsManager;
class CountyManager;
class LandedTitlesLoader;
class LocalizationLoader;
class ProvinceManager;
class TitleManager: commonItems::parser
{
  public:
	TitleManager() = default;

	void loadTitles(std::istream& theStream, const commonItems::Color::Factory& colorFactory);

	[[nodiscard]] const auto& getTitles() const { return titles; }
	[[nodiscard]] std::shared_ptr<Title> getTitle(const std::string& titleName) const;
	[[nodiscard]] std::shared_ptr<Title> getTitleByID(long long theID) const;
	[[nodiscard]] const auto& getIndependentTitles() const { return independentTitles; }
	[[nodiscard]] const auto& getHRETitle() const { return hreTitle; }
	[[nodiscard]] const auto& getCelestialTitle() const { return celestialTitle; }

	// linking
	void linkTitles();
	void relinkDeFactoVassals() const;
	void linkCapitals() const;
	void linkCharacters(const CharacterManager& characterManager) const;
	void linkCoats(const CoatOfArmsManager& coatManager) const;
	void linkLandedTitles(const LandedTitlesLoader& landedTitlesLoader) const;
	void linkProvinces(const ProvinceManager& provinceManager) const;
	void linkCountyDetails(const CountyManager& countyManager) const;
	void localizeTitles(const LocalizationLoader& localizationLoader) const;

	// processing, in this order
	void flagHREProvinces(const std::optional<std::string>& hreTitleName);
	// shatterKingdoms: kingdoms under the empire are bricked and their vassals go free (choice 1), or stay whole (choice 2).
	// counties (fork): with kingdoms bricked, also break the duchies freed this way down to counties (see COUNTY_SHATTER).
	void shatterHRE(bool shatterKingdoms, COUNTY_SHATTER counties = COUNTY_SHATTER::None) const;
	void shatterEmpires(bool onlyListedEmpires,
		 bool shatterKingdoms,
		 const mappers::ShatterEmpiresMapper& shatterEmpiresMapper,
		 COUNTY_SHATTER counties = COUNTY_SHATTER::None) const;
	void flagCelestialEmpire();
	void filterIndependentTitles();
	void splitVassals(double splitoffFactor);
	void splitDukesAndUp(); // instead of splitVassals
	// Fork (split_vassals 4-6), instead of splitVassals: every vassal of count rank or above, below his liege's rank, directly under
	// an independent ruler (not the Pope, not a tribal realm) becomes that ruler's subject. Unlike splitDukesAndUp, all titles one
	// person holds under the same liege become one subject: his primary title among them (else the highest, then the one with the
	// most counties, then by name), with the others as its vassals. everyDepth (choice 5): the new subjects' own vassals are split
	// the same way, and so on down, so a count under a duke becomes the duke's subject (EU5 allows subjects of subjects: its
	// 1337 setup has 218). countMinCounties (choice 6): a count (a person whose highest title there is a county) splits off only
	// if he holds at least this many counties under that liege; dukes and up always do.
	void splitCountsAndUp(bool everyDepth, int countMinCounties = 1);
	// A ruler's independent titles become one realm, his primary title's. A crown that isn't de jure part of it - a king of Castile
	// who is king of Sicily - stays a country of its own with its land, in personal union, if the caller allows the realm unions.
	void formPersonalUnions(const std::function<bool(const Title& realm)>& allowsUnions);
	void gatherCourtierNames(const CharacterManager& characterManager) const;
	void congregateDFCounties() const;
	void congregateDJCounties() const;
	void filterLandlessTitles();
	void setElectors() const;
	[[nodiscard]] std::optional<std::string> locatePlayerTitle(long long playerID) const;

	// for tests and odd jobs
	void addTitle(const std::shared_ptr<Title>& theTitle);

	// Fork, for splitCountsAndUp and EU5World::splitRepublicsTheocracies (plan 9): which of the titles one person holds under a liege
	// becomes the subject: the holder's primary title if it is among them, else the highest, the one with most counties, by name.
	[[nodiscard]] static std::shared_ptr<Title> pickSubjectTitle(const std::vector<std::shared_ptr<Title>>& titles);

  private:
	void registerKeys(const commonItems::Color::Factory& colorFactory);
	void transcribeDynamicRanks() const;
	int shatterEmpire(const std::shared_ptr<Title>& empire, bool shatterKingdoms, COUNTY_SHATTER counties) const;
	// Fork: for each duchy among the shattered empire's members, the counties held under it by someone other than the duke leave
	// it, free or as the duke's subjects (COUNTY_SHATTER). Returns them, so that the caller can count them (and flag them HRE).
	[[nodiscard]] static std::vector<std::shared_ptr<Title>> breakDuchies(const std::map<long long, std::shared_ptr<Title>>& members,
		 COUNTY_SHATTER counties);
	static void restoreDeJureTies(const std::map<long long, std::shared_ptr<Character>>& afflictedPeople);
	void liberateVassals(const std::map<std::string, std::shared_ptr<Title>>& newIndeps);
	void mergeIntoRealm(const std::shared_ptr<Title>& title, const std::shared_ptr<Title>& realm);
	[[nodiscard]] static bool isDeJureUnder(const std::shared_ptr<Title>& title, const std::shared_ptr<Title>& liege);
	// A kingdom or more that isn't de jure part of the realm, nor the realm of it, and doesn't hold the realm's capital de jure.
	[[nodiscard]] static bool isForeignCrown(const std::shared_ptr<Title>& crown, const std::shared_ptr<Title>& realm);
	// The realm's vassals whose land is mostly the crown's de jure land go to the crown. The realm's capital stays.
	static void moveCrownLands(const std::shared_ptr<Title>& realm, const std::shared_ptr<Title>& crown);
	[[nodiscard]] static std::map<std::string, std::string> localizeAdjectives(const LocalizationLoader& localizationLoader,
		 const std::string& nameKey,
		 const std::string& savedAdjective,
		 const std::map<std::string, std::string>& names);

	parser titlesParser;

	std::map<std::string, std::shared_ptr<Title>> titles;
	std::map<long long, std::shared_ptr<Title>> titlesByID;
	std::map<std::string, std::string> dynamicRanks; // x_d_mc_0 -> duchy

	std::map<std::string, std::shared_ptr<Title>> independentTitles;
	std::shared_ptr<Title> hreTitle;
	std::shared_ptr<Title> celestialTitle;
};
} // namespace CK3

#endif // CK3_TITLE_MANAGER_H
