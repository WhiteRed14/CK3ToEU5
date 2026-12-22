#ifndef EU5_DISCOVERY_MANAGER_H
#define EU5_DISCOVERY_MANAGER_H
#include "Configuration.h"
#include "Discovery.h"
#include "DiplomacyManager/EU5Agreement.h"
#include "RegionManager/RegionManager.h"
#include "VanillaSetupLoader/VanillaCountry.h"
#include <map>
#include <set>
#include <string>
#include <vector>

/* Who knows the lands CK3 knew? The fronter's discoveredBy option decides.
 *
 * Vanilla: a CK3 realm knows what the vanilla country that held its capital in 1337 knew. If nobody held it (or the capital is
 * gone), it knows what all vanilla owners of its lands knew together. Countries outside CK3's map keep their own as they are.
 * Dynamic: on top of that, every CK3 realm knows every region CK3's map touches. Basically, everyone in scope.
 * Either way, a realm knows the areas of its own lands: EU5 won't have a country that doesn't know where its capital is.
 *
 * We need vanilla's owners from before CK3's lands are cut out of the vanilla setup, so load this first.
 *
 * Fork (plan 7): four more choices, each on top of Vanilla (not Dynamic), for converted countries only:
 * 3 Connected: a country also knows the lands (the EU5 areas of their locations) of everyone it deals with: its overlord, its
 *   subjects and its overlord's other subjects (dependency agreements: vassals, tributaries, any subject type), its allies
 *   (scripted_mutual alliances), everyone in a war it fights (both sides), the fellow members of its HRE, Middle Kingdom or
 *   tribal confederation, and the countries of its ruler's close family (see findFamilyTies).
 * 4 Connected, leaders only: the same ties, but in a group (an overlord's subjects, an organization, a war) only the leaders
 *   learn every member's lands; the members learn the leaders' lands only. Overlords, organization leaders and war leaders
 *   learn as much as in 3; small fry much less.
 * 5 Range by rank: a country knows every area within N steps of its own areas, N by its rank (configurables/discovery_range.txt).
 *   A step goes from an area to any area touching it on EU5's map (LocationMapLoader), sea areas and wastelands included, so a
 *   coast can see over a sea zone.
 * 6 Connected + Range: both, the range counted from the country's own areas only.
 * All of it runs in EU5World::assignDiscovery, after convertDiplomacy, so agreements, wars and organizations are final.
 */

namespace EU5
{
class DiscoveryManager
{
  public:
	void loadVanillaDiscovery(const std::map<std::string, VanillaCountry>& vanillaCountries);
	void loadCK3Map(const std::set<std::string>& convertedLocations, const RegionManager& regionManager);

	[[nodiscard]] Discovery getDiscovery(const std::set<std::string>& locations, const std::string& capital, Configuration::DISCOVEREDBY discoveredBy) const;

	[[nodiscard]] const auto& getCK3Regions() const { return ck3Regions; }

	// Fork (plan 7), the Connected choices. Who learns whose lands: tag -> the tags whose areas it learns. Pure, for testing.
	// Agreements: every dependency (overlord <-> subject, and with !leadersOnly the subjects of one overlord among themselves)
	// and every scripted_mutual alliance. Wars: everyone in one (both sides); with leadersOnly each participant and the two
	// leaders. Organizations of the types in partnerOrganizations: all members; with leadersOnly members and the leader.
	// Families: pairs of tags whose rulers are family, each way.
	[[nodiscard]] static std::map<std::string, std::set<std::string>> mapPartners(const std::vector<Agreement>& agreements,
		 const std::vector<War>& wars,
		 const std::vector<InternationalOrganization>& organizations,
		 const std::vector<std::pair<std::string, std::string>>& families,
		 bool leadersOnly);
	// Which countries' rulers are family: the same person (personal unions), spouses (CK3's primary_spouse), parent and
	// child, and siblings (two rulers in one character's child list). rulerTags: CK3 character ID -> tags of the countries
	// they rule. spouses: character -> primary spouse. children: every character CK3 loaded (living and dead_unprunable) ->
	// their children. Each pair once, smaller tag first. Pure, for testing.
	[[nodiscard]] static std::vector<std::pair<std::string, std::string>> findFamilyTies(const std::map<long long, std::set<std::string>>& rulerTags,
		 const std::map<long long, long long>& spouses,
		 const std::map<long long, std::vector<long long>>& children);

	// Fork (plan 7), the Range choices.
	void loadRanges(const std::string& fileName); // configurables/discovery_range.txt
	void loadRanges(std::istream& theStream);
	// Turns location neighbours (LocationMapLoader) into area neighbours: two areas touch if any of their locations do.
	void loadAreaNeighbours(const std::map<std::string, std::set<std::string>>& locationNeighbours, const RegionManager& regionManager);
	[[nodiscard]] int getRange(const std::string& rank) const; // steps for rank_kingdom and so on; unknown ranks get "default"
	[[nodiscard]] std::set<std::string> getAreasWithin(const std::set<std::string>& start, const int steps) const
	{
		return areasWithin(start, steps, areaNeighbours);
	}
	// Every area at most steps steps from one in start, start included (a breadth-first search). Pure, for testing.
	[[nodiscard]] static std::set<std::string> areasWithin(const std::set<std::string>& start,
		 int steps,
		 const std::map<std::string, std::set<std::string>>& areaNeighbours);
	[[nodiscard]] const auto& getAreaNeighbours() const { return areaNeighbours; }

	// The areas of these locations, as loadCK3Map knows them (converted locations only).
	[[nodiscard]] std::set<std::string> getAreas(const std::set<std::string>& locations) const;

  private:
	[[nodiscard]] Discovery getVanillaOwnersDiscovery(const std::string& location) const;

	std::map<std::string, std::string> vanillaOwners;	  // location -> tag, as of vanilla 1337
	std::map<std::string, Discovery> vanillaDiscoveries; // tag -> what it knew
	std::set<std::string> ck3Regions;						  // every region CK3's map touches
	std::map<std::string, std::string> locationAreas;	  // CK3's locations -> their areas

	std::map<std::string, int> ranges;									  // fork: rank_kingdom -> 3 steps
	int defaultRange = 1;													  // fork: for ranks the file doesn't name
	std::map<std::string, std::set<std::string>> areaNeighbours; // fork: area -> areas touching it
};
} // namespace EU5

#endif // EU5_DISCOVERY_MANAGER_H
