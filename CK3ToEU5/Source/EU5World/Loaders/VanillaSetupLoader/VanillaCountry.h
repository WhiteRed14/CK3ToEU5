#ifndef EU5_VANILLA_COUNTRY_H
#define EU5_VANILLA_COUNTRY_H
#include "DiscoveryManager/Discovery.h"
#include "Parser.h"
#include <set>
#include <vector>

/* A country as main_menu/setup/1337/10_countries.txt sets it up. We don't want to understand all of it, only where it is.
 * Everything else (government, rulers, privileges, regnal numbers...) we keep verbatim, item by item, so that a country we
 * leave standing outside CK3's map comes out exactly as Paradox made it, minus the land CK3 took over.
 */

namespace EU5
{
class VanillaCountry: commonItems::parser
{
  public:
	using commonItems::parser::foundScalar; // Was it a lone value (TAG = none) where the block should be?
	using commonItems::parser::getScalar;
	VanillaCountry() = default;
	explicit VanillaCountry(std::istream& theStream);

	[[nodiscard]] const auto& getItems() const { return items; } // key -> "= value" or "= { ... }", in file order, duplicates and all.
	[[nodiscard]] const auto& getCapital() const { return capital; }
	// Fork (plan 2): a kept building country (the Hansa, a bank) may move to a better town.
	void setCapital(const std::string& theCapital) { capital = theCapital; }
	[[nodiscard]] const auto& getRuler() const { return ruler; }
	[[nodiscard]] const auto& getDiscovery() const { return discovery; } // expl_ templates and discovered_ lists; they stay in items too.
	[[nodiscard]] std::set<std::string> getLocations() const;				// Every location in any of the ownership lists.

	// Drops these locations from all ownership lists and the capital, if it was among them.
	void removeLocations(const std::set<std::string>& theLocations);
	[[nodiscard]] bool hasLocations() const { return !getLocations().empty(); }
	// Land of its own: the own_ lists, and add_pops_from_locations for pop countries. Merely controlled or claimed land doesn't count.
	[[nodiscard]] bool hasOwnedLocations() const;
	[[nodiscard]] std::set<std::string> getOwnedLocations() const; // The own_ lists only.
	// The lists, as the country now stands. Key -> locations.
	[[nodiscard]] const auto& getLocationLists() const { return locationLists; }

	// What is left of a country that lost all its land: no land, no capital, no ruler of its own, nothing that names a character
	// or dynasty we no longer have. EU5 still wants it set up, with a government, as vanilla does its not-present countries.
	void makeAbsent();

  private:
	void registerKeys();
	// Keeps the item verbatim, and hands back what it says.
	const std::string& keepItem(const std::string& key, std::istream& theStream);

	parser governmentParser;

	std::vector<std::pair<std::string, std::string>> items;
	std::vector<std::pair<std::string, std::vector<std::string>>> locationLists; // own_control_core = { ... } and friends, in file order.
	std::string capital;
	std::string ruler;
	Discovery discovery;

	static inline const std::set<std::string> locationListKeys{"own_control_core",
		 "own_control_integrated",
		 "own_control_conquered",
		 "own_control_colony",
		 "own_core",
		 "own_conquered",
		 "own_integrated",
		 "own_colony",
		 "control_core",
		 "control",
		 "our_cores_conquered_by_others",
		 "add_pops_from_locations"};
};
} // namespace EU5

#endif // EU5_VANILLA_COUNTRY_H
