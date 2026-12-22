#ifndef EU5_UNCOLONIZE_H
#define EU5_UNCOLONIZE_H
#include "Configuration.h"
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

/* Fork (plan 8, launcher option uncolonize): the pure choices behind EU5World::uncolonize.
 *
 * pickUncolonized() takes every converted realm's land (each location's area, CK3 development and whether vanilla's 1337 setup gives
 * it an owner) and says which locations lose their owner:
 *   Outskirts (2): in an eligible realm, locations below outskirtsMaxDevelopment outside the area of the realm's capital.
 *   WholeRealms (3): an eligible realm whose locations average below realmMaxDevelopment, with at most realmMaxLocations of them,
 *     loses all of them.
 *   OutskirtsAndRealms (4): both.
 *   VanillaEmpty (5): in an eligible realm, the locations vanilla leaves unowned.
 * Eligibility (government, uncolonize_governments) is the caller's.
 *
 * dominant() picks what most people of a group share (by pop size, ties by name), for a pop country's culture and religion.
 * pickColor() gives a pop country its colour.
 */

namespace EU5::Uncolonize
{
struct LandLocation
{
	std::string name;
	std::string area;
	double development = 0.0;
	bool vanillaOwned = true;
};

struct RealmLand
{
	std::string tag;
	bool eligible = false;
	std::string capitalArea; // empty if the realm has no capital: then no outskirts
	std::vector<LandLocation> locations;
};

struct Rules
{
	double outskirtsMaxDevelopment = 3.0;
	double realmMaxDevelopment = 3.0;
	int realmMaxLocations = 10;
};

[[nodiscard]] std::set<std::string> pickUncolonized(const std::vector<RealmLand>& realms, Configuration::UNCOLONIZE choice, const Rules& rules);

// The key with the biggest summed size; empty if none.
[[nodiscard]] std::string dominant(const std::map<std::string, double>& sizes);

// A muted map colour that is always the same for one key (FNV-1a of the key, each channel 70-189). Pop countries own no land, so
// the colour shows only in their country window.
[[nodiscard]] std::array<int, 3> pickColor(const std::string& key);
} // namespace EU5::Uncolonize

#endif // EU5_UNCOLONIZE_H
