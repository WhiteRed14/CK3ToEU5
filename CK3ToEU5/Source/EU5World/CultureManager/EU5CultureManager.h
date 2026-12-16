#ifndef EU5_CULTURE_MANAGER_H
#define EU5_CULTURE_MANAGER_H
#include "Color.h"
#include "CultureMapper/CultureMapper.h"
#include "EU5CultureLoader/CultureLoader.h"
#include "EU5ReligionLoader/ReligionLoader.h"
#include "HeritageMapper/HeritageMapper.h"
#include "LanguageMapper/LanguageMapper.h"
#include "ModLoader/ModFilesystem.h"
#include "NameListLoader/NameListLoader.h"
#include "ReligionGroupMapper/ReligionGroupMapper.h"
#include "ReligionMapper/ReligionMapper.h"
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

/* Which EU5 culture and religion a CK3 culture and faith are. Mostly the mappings say so. Where they don't, we look further:
 *
 * A culture CK3 made in game (Walloon, a hybrid, a divergence) or one the mappings don't know (khazar) becomes a culture of its
 * own in EU5: its language and culture groups from the language and heritage mappings, failing those its parent's, and the look
 * (gfx tags) of its parent, or of anyone in its group. CK3's name and color go with it.
 *
 * A new culture with a CK3 name list gets a dialect of its own, of its language: CK3's names for its children, EU5's language for
 * everything else.
 *
 * A faith the mappings don't know becomes a religion of its own: an antique pagan faith EU5 never had, a reformed or heretic one
 * (dynamic_faith_104), a mod's. It joins the EU5 religion group religion_group_map.txt gives its CK3 religion or family, takes
 * CK3's name, color and icon, and looks (gfx tags) like the EU5 religion it was made from, or like anyone of its group. Only where
 * no group fits does it follow the faith it was made from, or its religion's oldest faith that the mappings do know.
 */

namespace CK3
{
class Culture;
class Faith;
} // namespace CK3

namespace EU5
{
struct NewDialect
{
	std::string key;
	std::string language; // always a language, never a dialect
	std::vector<std::string> maleNames;
	std::vector<std::string> femaleNames;
};

struct NewReligion
{
	std::string key;
	std::string group;
	std::optional<commonItems::Color> color;
	std::set<std::string> tags;
	std::string language;									 // liturgical, if the religion it looks like has one
	std::string icon;											 // CK3's icon key (egyptian_pagan); the faith icon to bring along
	std::string lookalike;									 // the EU5 religion it looks like, whose icon stands in for CK3's
	std::map<std::string, std::string> names;			 // language -> name
	std::map<std::string, std::string> adjectives;	 // language -> adjective
	std::map<std::string, std::string> descriptions; // language -> description
};

struct NewCulture
{
	std::string key;
	std::string language; // a language or a dialect
	std::optional<commonItems::Color> color;
	std::set<std::string> tags;
	std::vector<std::string> cultureGroups;
	std::map<std::string, std::string> names; // language -> name
};

class CultureManager
{
  public:
	void loadMappers(const mappers::CultureMapper& theCultureMapper,
		 const mappers::ReligionMapper& theReligionMapper,
		 const mappers::LanguageMapper& theLanguageMapper,
		 const mappers::HeritageMapper& theHeritageMapper);
	void loadEU5Cultures(const CultureLoader& cultureLoader);
	void loadEU5Religions(const ReligionLoader& religionLoader, const mappers::ReligionGroupMapper& theReligionGroupMapper);
	void loadNameLists(const CK3::NameListLoader& nameListLoader);

	[[nodiscard]] std::optional<std::string> matchReligion(const CK3::Faith& faith);
	[[nodiscard]] std::optional<std::string> matchCulture(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag);
	// The same, but only what EU5 has or we made already: the long dead bring no religions or cultures of their own along.
	[[nodiscard]] std::optional<std::string> findReligion(const CK3::Faith& faith) const;
	[[nodiscard]] std::optional<std::string> findCulture(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag) const;

	// What a culture speaks, ours or vanilla's, as its definition names it: a language or a dialect.
	[[nodiscard]] std::optional<std::string> getCultureLanguage(const std::string& culture) const;

	[[nodiscard]] const auto& getNewCultures() const { return newCultures; }
	[[nodiscard]] const auto& getNewDialects() const { return newDialects; }
	[[nodiscard]] const auto& getNewReligions() const { return newReligions; }
	// Our religions' icons: mod path -> CK3's icon, or the EU5 icon of the religion it looks like.
	[[nodiscard]] std::map<std::filesystem::path, std::filesystem::path> getReligionIcons(const commonItems::ModFilesystem& ck3FS,
		 const commonItems::ModFilesystem& eu5FS) const;
	[[nodiscard]] std::map<std::string, std::map<std::string, std::string>> getLocalizations() const;

  private:
	[[nodiscard]] std::optional<std::string> createCulture(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag);
	[[nodiscard]] std::optional<std::string> createReligion(const CK3::Faith& faith);
	[[nodiscard]] bool isOfGroup(const std::optional<std::string>& eu5Religion, const std::string& group) const;
	// The EU5 religion a new one of this group looks like: the one the faith was made from, or a sibling's, if that's of the group;
	// else anyone of the group.
	[[nodiscard]] std::optional<std::string> pickLookalike(const CK3::Faith& faith, const std::string& group) const;
	// How a new culture's people look (gfx tags): like its parent, or like anyone of its first group, or like anyone of its language.
	[[nodiscard]] std::set<std::string> pickLook(const std::optional<CultureParser>& parentDefinition,
		 const std::vector<std::string>& cultureGroups,
		 const std::string& language) const;
	// The language most of an EU5 culture group speaks.
	[[nodiscard]] std::optional<std::string> getGroupLanguage(const std::string& cultureGroup) const;
	// Its own dialect of its language, if CK3 gave it names. Points the culture at the dialect.
	void makeDialect(const CK3::Culture& culture, NewCulture& newCulture);
	// The EU5 culture an in-game culture is named for (Silesian is silesian, Uzbek is uzbek_culture), when no rule maps it. Base
	// cultures are left to the rules: their keys may match EU5's by chance (CK3's Caucasian avar, EU5's Pannonian avar_culture).
	[[nodiscard]] std::optional<std::string> findNamesake(const CK3::Culture& culture) const;
	// A new culture's EU5 groups: its heritage's, and those of every parent, through parents made in game to those EU5 knows.
	// The most specific (fewest cultures) first.
	[[nodiscard]] std::vector<std::string> gatherCultureGroups(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag) const;
	void collectCultureGroups(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag,
		 std::vector<std::string>& groups,
		 int depth) const;
	[[nodiscard]] std::optional<std::string> findParentCulture(const CK3::Culture& culture,
		 const std::string& eu5Religion,
		 const std::set<std::string>& eu5Geography,
		 const std::string& eu5OwnerTag,
		 int depth);

	mappers::CultureMapper cultureMapper;
	mappers::ReligionMapper religionMapper;
	mappers::LanguageMapper languageMapper;
	mappers::HeritageMapper heritageMapper;
	std::map<std::string, CultureParser> eu5Cultures;
	std::map<std::string, int> cultureGroupSizes; // EU5 culture group -> how many EU5 cultures are in it
	mappers::ReligionGroupMapper religionGroupMapper;
	std::map<std::string, Religion> eu5Religions;

	std::map<long long, std::optional<std::string>> createdCultures; // CK3 culture id -> our new culture, or nothing if we couldn't
	mutable std::set<long long> reportedNamesakes;						  // CK3 culture ids whose namesake is logged already
	std::vector<NewCulture> newCultures;
	std::vector<NewDialect> newDialects;
	std::map<std::string, std::string> speakableAs;										  // language -> the dialect a culture names to speak it
	std::map<std::string, std::string> dialectLanguages;								  // EU5 dialect -> language
	std::map<std::string, CK3::NameList> nameLists;										  // CK3 name list -> names
	std::map<std::string, std::map<std::string, std::string>> nameLocalizations; // CK3 name -> language -> text
	std::map<long long, std::optional<std::string>> matchedFaiths;					  // CK3 faith id -> EU5 religion
	std::vector<NewReligion> newReligions;
};
} // namespace EU5

#endif // EU5_CULTURE_MANAGER_H
