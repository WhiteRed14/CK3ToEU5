#ifndef EU5_REPUBLIC_SPLIT_H
#define EU5_REPUBLIC_SPLIT_H
#include <map>
#include <optional>
#include <string>
#include <vector>

/* Fork (plan 9, launcher option republics_theocracies): the pure choices behind EU5World::splitRepublicsTheocracies.
 *
 * pickBaronies() picks which baronies held by CK3 mayors or bishops become realms of their own (choices 3 and 4). Each candidate is
 * one barony per holder: its development (dev_weights.txt's barony formula + its county's prosperity), its building levels, the realm
 * it would leave (its "liege") and whether its EU5 location maps from it alone. The best developed go first (then by name).
 *   choice 3 (thresholds): min development and min building levels from configurables/republics_theocracies.txt;
 *   choice 4 (vanilla's count): no thresholds, but a quota per kind ("republic", "theocracy"): as many as vanilla's 1337 setup has in
 *     the same scope, less those the conversion already has there.
 *   republic_baronies_limits: "per_liege" caps the baronies split off one realm (per_liege_max); "own_location" skips a barony that
 *     shares its EU5 location with other baronies (it could lose the location's vote and come to nothing).
 *
 * vanillaGovernmentType() reads a vanilla 1337 country's government type: its own government = { type = ... }, else that of the
 * first included setup template that names one (Lübeck has none of its own; catholic_free_city says republic).
 */

namespace EU5
{
class SetupTemplateLoader;
class VanillaCountry;

namespace RepublicSplit
{
struct BaronyCandidate
{
	std::string barony;	 // CK3 barony title
	std::string kind;		 // "republic" or "theocracy"
	std::string liege;	 // the realm (independent title) it would leave
	double development = 0.0;
	int buildings = 0;
	bool ownLocation = true; // its EU5 location(s) map from this barony alone
};

struct BaronyRules
{
	std::optional<double> minDevelopment;					 // choice 3
	std::optional<int> minBuildings;							 // choice 3
	std::optional<std::map<std::string, int>> quota; // choice 4: kind -> how many are wanted; a kind not named gets none
	std::optional<int> perLiegeMax;							 // "per_liege" ticked
	bool ownLocationOnly = false;								 // "own_location" ticked
};

// The chosen baronies, best first.
[[nodiscard]] std::vector<std::string> pickBaronies(std::vector<BaronyCandidate> candidates, const BaronyRules& rules);

// The vanilla country's government type, if it or one of its templates names one.
[[nodiscard]] std::optional<std::string> vanillaGovernmentType(const VanillaCountry& country, const SetupTemplateLoader& templates);
} // namespace RepublicSplit
} // namespace EU5

#endif // EU5_REPUBLIC_SPLIT_H
