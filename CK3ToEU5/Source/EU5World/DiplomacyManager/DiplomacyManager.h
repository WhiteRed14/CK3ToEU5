#ifndef EU5_DIPLOMACY_MANAGER_H
#define EU5_DIPLOMACY_MANAGER_H
#include "Configuration.h"
#include "Date.h"
#include "EU5Agreement.h"
#include "RegionManager/RegionManager.h"
#include "ItalianFactionMapper/ItalianFactionMapper.h"
#include "RelationMapper/RelationMapper.h"
#include "VanillaSetupLoader/VanillaBlock.h"
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

/* Who answers to whom. A vassal CK3 split off its liege's realm stays that liege's vassal in EU5; a CK3 tributary pays tribute
 * in EU5 too. A realm answers to one overlord at most, and never to its own subject.
 * The Holy Roman Empire, the Catholic Church and the Middle Kingdom are organizations in EU5; we build them from
 * whoever holds them in CK3. Vanilla's own versions went with the vanilla countries CK3's lands replaced. The Empire's members are
 * its direct vassals in CK3; the hre_subjects option can add their vassals and crowns in personal union (pickHREJoiners).
 * CK3's wars, alliances and truces are between characters; they carry over between the realms those characters rule. A war
 * inside one realm (a vassal against its liege) is that realm's business and doesn't carry over. So do their rulers' rivalries,
 * friendships and grudges, as relation_map.txt has them.
 * The guelphs_ghibellines option (fork) founds EU5's Guelph and Ghibelline factions again, from the converted Italy.
 */

namespace CK3
{
class Title;
class ConfederationManager;
class MilitaryManager;
struct War;
} // namespace CK3

namespace EU5
{
class Country;

// What a country's land says about the Holy Roman Empire, for the hre_subjects option. "The Empire's land" is every CK3 county the
// Empire's title held de jure or de facto when the save was made: TitleManager::flagHREProvinces marks them, before the shattering,
// as CountyDetail::isDeJureHRE.
struct HRELand
{
	double share = 0.0;							  // the part of the country's locations whose CK3 county was the Empire's land, 0-1
	std::map<std::string, int> areas; // EU5 area -> how many of the country's locations lie in it
	bool operator==(const HRELand& rhs) const = default;
};

// Fork, guelphs_ghibellines: a side in EU5's Guelph-Ghibelline struggle.
enum class ItalianSide
{
	Neutral,
	Guelph,	  // guelphs_io, the Pope's side
	Ghibelline // ghibellines_io, the emperor's side
};

// Fork, guelphs_ghibellines: what an Italian country EU5 lets join a faction brings to the choice. DiplomacyManager::surveyItaly
// gathers it from the converted world; pickItalianSides decides on it alone.
struct ItalianCountry
{
	std::string tag;
	bool thePope = false;			 // PAP, or the CK3 pope's realm: always a Guelph
	bool hreMember = false;			 // a member of EU5's HRE, as converted
	bool catholic = false;			 // only a Catholic may lead a faction (can_lead_trigger)
	bool subject = false;			 // nor a subject
	int locations = 0;				 // its size: the biggest who may lead does, until EU5 re-scores by tax base a month in
	int vanillaGuelphLand = 0;		 // its locations a vanilla 1337 Guelph country held
	int vanillaGhibellineLand = 0; // its locations a vanilla 1337 Ghibelline country held
	std::set<std::string> ties;	 // CK3 politics, as guelphs_ghibellines.txt names them: hre_member, popes_ally...
	bool operator==(const ItalianCountry& rhs) const = default;
};

class DiplomacyManager
{
  public:
	void importSubjects(const std::map<std::string, std::shared_ptr<Country>>& countries, const date& startDate);
	// vanillaHRE: vanilla's own Empire, for the laws and variables (imperial_authority) EU5 can't run the Empire without.
	// Members are the countries CK3's shattering flagged (the Empire's direct vassals, TitleManager::shatterHRE) and the emperor.
	// After importSubjects, hreSubjects (the launcher's hre_subjects) can bring in more: see pickHREJoiners. hreLand, from
	// surveyHRELand, is needed only by the choices that look at land; without it nobody passes that test. A joiner's locations
	// become the Empire's land in EU5 like any member's; joiners are never the emperor, and sit as electors only if CK3 made them so.
	void importHRE(const std::shared_ptr<CK3::Title>& hreTitle,
		 const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const std::optional<VanillaBlock>& vanillaHRE,
		 Configuration::HRESUBJECTS hreSubjects = Configuration::HRESUBJECTS::Members,
		 const std::map<std::string, HRELand>& hreLand = {});
	// For every country: how much of it is the Empire's land, and how many of its locations lie in each EU5 area. sourceCounties: location -> the CK3
	// county that took it (LocationManager::getSourceCounties). A location without a county, or a county without details, isn't
	// the Empire's land.
	[[nodiscard]] static std::map<std::string, HRELand> surveyHRELand(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const std::map<std::string, std::shared_ptr<CK3::Title>>& sourceCounties,
		 const RegionManager& regionManager);
	// Who joins the Empire besides its members, by hreSubjects, with the reason for the log: tag -> reason.
	// - Members: nobody.
	// - DeJure: a vassal of a member (or of a country that joined), or a country whose ruler also rules a member in personal
	//   union, if more than half of its locations are the Empire's land.
	// - AllSubjects: the same subjects and unions, whatever their land.
	// - DeJureHoles: as DeJure, and any other country with more than half of its locations on the Empire's land and a location in
	//   an EU5 area the Empire holds most of: there members (and countries that joined) own more than half of the locations that
	//   hreLand counts (CK3's countries). That is what a hole is: land inside the Empire. EU5 areas stand in for "surrounded": the
	//   converter doesn't know yet which locations touch. Sharing any area with a member isn't enough: the Empire's land is
	//   the de jure land of every title its members held, so members' scattered holdings (a duchy title in Morocco) would pull in
	//   countries far away. Where members do hold most of a far area, its holes still join (on the 1172 test save: FEZ in the
	//   Western Sahara, where member Y0W holds most of the area; Z6Y in west Anatolia, held mostly by members such as Y0V).
	// Joining repeats until nobody else qualifies, so a vassal's vassal follows its liege in. Tributaries are not vassals: CK3's
	// tributaries are realms of their own, so vassalOverlords holds vassals only (subject -> overlord).
	// unionPartners: tag -> the other countries its ruler rules. Pure, so that it can be tested on its own.
	[[nodiscard]] static std::map<std::string, std::string> pickHREJoiners(const std::set<std::string>& members,
		 const std::map<std::string, std::string>& vassalOverlords,
		 const std::map<std::string, std::set<std::string>>& unionPartners,
		 const std::map<std::string, HRELand>& hreLand,
		 Configuration::HRESUBJECTS hreSubjects);
	// "Mostly the Empire's land": more than this share of a country's locations.
	static constexpr double HRE_LAND_MAJORITY = 0.5;
	void importCatholicChurch(const std::map<std::string, std::shared_ptr<Country>>& countries);
	// Without a Celestial Emperor in CK3, whoever holds fallbackLocation gets the Mandate; with no fallbackLocation, nobody does.
	// Fork (celestial_emperor 5-7): or fallbackTag, the strongest country by pickMandateHolder, which goes before any location.
	void importMiddleKingdom(const std::shared_ptr<CK3::Title>& celestialTitle,
		 const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const std::string& fallbackLocation = "",
		 const std::string& fallbackTag = "");
	// Fork (plan 6): EU5's China, as the Middle Kingdom's choices count it: the four regions vanilla's Middle Kingdom and its
	// land ownership rule are about. Not indochina_region, which merely has "china" in its name.
	static const std::set<std::string> CHINA_REGIONS;
	// Fork (celestial_emperor 5-7): the country with the greatest strength (locations in the cycle's core, locations or development
	// in China, as EU5World::convertDiplomacy measures it). Ties go to the first tag in alphabetical order, for a stable result;
	// nobody above 0 means nobody. Pure.
	[[nodiscard]] static std::string pickMandateHolder(const std::map<std::string, double>& strengths);
	// Fork (middle_kingdom_members 2-4): what EU5's middle_kingdom can_join_trigger asks of a country, gathered by EU5World.
	struct MiddleKingdomCandidate
	{
		std::string capitalRegion;					 // EU5 region of the capital
		std::string capitalContinent;				 // EU5 continent of the capital: asia
		bool independent = true;					 // not anyone's subject
		std::string rank;								 // rank_empire can't join
		std::set<std::string> cultureGroups;	 // of its primary culture: chinese_group, confucian_group
		std::string religionGroup;					 // of its religion: folk_asian_group, buddhist
		bool operator==(const MiddleKingdomCandidate& rhs) const = default;
	};
	// Who joins the Middle Kingdom besides the emperor and its subjects (who are members anyway). Never a country at war with
	// the emperor: EU5's auto_leave_trigger would throw it out at once (atWarWithEmperor). Never an empire-rank country, never
	// someone else's subject: EU5's can_join_trigger forbids both.
	//   China / ChinaTributaries: every independent with its capital in CHINA_REGIONS.
	//   EU5Rules: every independent whose capital is in Asia, or whose culture is in the chinese or confucian group, or whose
	//     religion is folk Asian or Buddhist (can_join_trigger's OR). EU5's own "at_war = no" is about joining in game; at the start
	//     only war with the emperor matters, as above.
	// Subjects: nobody. Sorted by tag. Pure.
	[[nodiscard]] static std::vector<std::string> pickMiddleKingdomJoiners(const std::string& emperor,
		 const std::map<std::string, MiddleKingdomCandidate>& candidates,
		 const std::set<std::string>& atWarWithEmperor,
		 Configuration::MIDDLEKINGDOM choice);
	// Fork (middle_kingdom_members 2-4): adds pickMiddleKingdomJoiners' countries to the Middle Kingdom importMiddleKingdom made,
	// and with ChinaTributaries makes them the emperor's tributaries too. After importWars, to know who fights the emperor.
	void expandMiddleKingdom(const std::map<std::string, MiddleKingdomCandidate>& candidates, Configuration::MIDDLEKINGDOM choice, const date& startDate);
	[[nodiscard]] const auto& getOverlords() const { return overlords; } // subject -> overlord
	// CK3's nomadic confederations, as far as their members are tribes in EU5 (herders are; hordes can't join one). Leagues and
	// house blocs are something else.
	void importTribalConfederations(const CK3::ConfederationManager& confederationManager,
		 const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const date& startDate);
	// After importSubjects: subjects answer their overlord's call.
	void importWars(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const CK3::MilitaryManager& militaryManager,
		 const std::map<std::string, std::shared_ptr<CK3::Title>>& sourceCounties,
		 const date& conversionDate,
		 const date& startDate);
	void importAlliances(const std::map<std::string, std::shared_ptr<Country>>& countries, const CK3::MilitaryManager& militaryManager);
	// After importWars: those still fighting have no truce.
	void importTruces(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const CK3::MilitaryManager& militaryManager,
		 const date& conversionDate,
		 const date& startDate);

	// After importSubjects: subjects leave their rivalries to the overlord, as they do their alliances. Opinions they keep.
	void importRelations(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const CK3::MilitaryManager& militaryManager,
		 const mappers::RelationMapper& relationMapper);

	// Fork, guelphs_ghibellines. Last of all, after the HRE, subjects, alliances and relations, which it reads. Adds guelphs_io and
	// ghibellines_io to the organizations, each if it has members. Whether vanilla keeps its own is only known after filterSetup,
	// which runs later: see yieldToVanillaFactions. religionGroups: religion -> group, for EU5's Christian rule.
	// vanillaFactionLand: location -> the faction of the vanilla 1337 country that owned it (EU5World reads it before filterSetup).
	void importItalianFactions(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const RegionManager& regionManager,
		 const std::map<std::string, std::string>& religionGroups,
		 const std::map<std::string, ItalianSide>& vanillaFactionLand,
		 Configuration::GUELPHS guelphs,
		 const mappers::ItalianFactionMapper& weights);
	// The Italian countries EU5 lets join a faction (capital in italy_region, Christian group, not the HRE's emperor), with what
	// they bring: size, Catholic, subject, vanilla faction land, ties to the emperor and the Pope. Converted countries only: a
	// vanilla country left in Italy keeps vanilla's diplomacy.
	[[nodiscard]] std::vector<ItalianCountry> surveyItaly(const std::map<std::string, std::shared_ptr<Country>>& countries,
		 const RegionManager& regionManager,
		 const std::map<std::string, std::string>& religionGroups,
		 const std::map<std::string, ItalianSide>& vanillaFactionLand) const;
	// Who takes which side, by the launcher's choice (see Configuration::GUELPHS). The Pope is always a Guelph. Pure.
	[[nodiscard]] static std::map<std::string, ItalianSide> pickItalianSides(const std::vector<ItalianCountry>& italy,
		 Configuration::GUELPHS guelphs,
		 const mappers::ItalianFactionMapper& weights);
	// The side's biggest member that may lead (Catholic, no subject), or nobody. Ties go to the first tag.
	[[nodiscard]] static std::string pickFactionLeader(const std::vector<ItalianCountry>& italy,
		 const std::map<std::string, ItalianSide>& sides,
		 ItalianSide side);
	// Both factions are unique in EU5: where vanilla's own survived filterSetup (vanillaTypes: the types of vanilla's surviving
	// organizations; all of its Italian members stand outside CK3's map), ours of that type goes. Returns the types dropped.
	static std::set<std::string> yieldToVanillaFactions(std::vector<InternationalOrganization>& organizations, const std::set<std::string>& vanillaTypes);
	// location -> side, from vanilla's own guelphs_io and ghibellines_io and the vanilla countries' owned locations. A tag
	// vanilla lists in both (ATI) counts for neither.
	// Fork (plan 9): the tags in a vanilla organization's members = { ... } lists (none if there is no such organization).
	[[nodiscard]] static std::set<std::string> getVanillaMembers(const std::optional<VanillaBlock>& organization);
	[[nodiscard]] static std::map<std::string, ItalianSide> mapVanillaFactionLand(const std::optional<VanillaBlock>& vanillaGuelphs,
		 const std::optional<VanillaBlock>& vanillaGhibellines,
		 const std::map<std::string, std::set<std::string>>& vanillaOwnedLocations);

	[[nodiscard]] const auto& getAgreements() const { return agreements; }
	[[nodiscard]] const auto& getOpinions() const { return opinions; }
	[[nodiscard]] const auto& getRivalries() const { return rivalries; }
	[[nodiscard]] const auto& getInternationalOrganizations() const { return internationalOrganizations; }
	[[nodiscard]] const auto& getWars() const { return wars; }
	[[nodiscard]] const auto& getTruces() const { return truces; }

	// Title name -> tag, for the realms that made it to EU5.
	[[nodiscard]] static std::map<std::string, std::string> getTitleTags(const std::map<std::string, std::shared_ptr<Country>>& countries);
	// Not its own overlord, not anyone's subject yet, and not the overlord of its overlord, however far up.
	[[nodiscard]] static bool canBecomeSubject(const std::string& subject, const std::string& overlord, const std::map<std::string, std::string>& overlords);
	// Ruler -> tag. A ruler of several realms speaks for the one of their primary title, or else the first.
	[[nodiscard]] static std::map<long long, std::string> getCharacterTags(const std::map<std::string, std::shared_ptr<Country>>& countries);
	// The sides as EU5 sees them, without the target. Nothing if a side has nobody left or the war is a realm's own.
	[[nodiscard]] static std::optional<War> buildWar(const CK3::War& sourceWar,
		 const std::map<long long, std::string>& characterTags,
		 const std::map<std::string, std::string>& overlords);
	// Whole months left from now until the end, at least one if it ends later at all.
	[[nodiscard]] static int monthsLeft(const date& now, const date& end);
	// Splits CK3's electors into EU5's secular and archbishop seats. Returns {electors, archbishop electors}.
	[[nodiscard]] static std::pair<std::vector<std::string>, std::vector<std::string>> seatElectors(const std::vector<std::shared_ptr<Country>>& electorates,
		 const std::vector<long long>& electorIDs);

	// Empty archbishop seats go to the Empire's biggest theocracies that have none, never to the emperor.
	static void fillArchbishopSeats(std::vector<std::string>& archbishopElectors,
		 const std::vector<std::shared_ptr<Country>>& members,
		 const std::string& emperor);

	static constexpr std::size_t MAX_ELECTORS = 4;
	static constexpr std::size_t MAX_ARCHBISHOP_ELECTORS = 3;

  private:
	static void copyVanillaLawsAndVariables(InternationalOrganization& organization, const VanillaBlock& vanillaOrganization);
	// Nothing if the title is nullptr, or its realm didn't make it to EU5.
	[[nodiscard]] static std::string getTagForTitle(const std::shared_ptr<CK3::Title>& title, const std::map<std::string, std::string>& titleTags);
	// The realms of a side's characters, each once, the leader's first.
	[[nodiscard]] static std::vector<std::string> getSideTags(long long leader,
		 const std::vector<long long>& characters,
		 const std::map<long long, std::string>& characterTags);
	// The side's leader (tags.front()) and everyone it brings along. enemyTop: the realm at the top of the other side.
	[[nodiscard]] static std::vector<WarParticipant> buildWarSide(const std::vector<std::string>& tags,
		 const std::string& leaderReason,
		 const std::string& enemyTop,
		 const std::map<std::string, std::string>& overlords);

	std::vector<Agreement> agreements;
	std::vector<InternationalOrganization> internationalOrganizations;
	std::vector<War> wars;
	std::vector<Truce> truces;
	std::vector<Opinion> opinions;
	std::vector<Rivalry> rivalries;
	std::map<std::string, std::string> overlords; // subject -> overlord
};
} // namespace EU5

#endif // EU5_DIPLOMACY_MANAGER_H
