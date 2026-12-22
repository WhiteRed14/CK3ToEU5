#ifndef REPUBLICS_THEOCRACIES_MAPPER_H
#define REPUBLICS_THEOCRACIES_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <set>
#include <string>

/* Fork (plan 9, launcher option republics_theocracies 2-4): configurables/republics_theocracies.txt.
 *   republic_governments = { republic_government merchant_government ... }   CK3 governments that make a holder a "republic"
 *   theocracy_governments = { theocracy_government ecclesiastical_government } CK3 governments that make a holder a "theocracy"
 *   min_barony_development = 30   choice 3: a barony's development (dev_weights.txt's barony formula + its county's prosperity)
 *   min_barony_buildings = 8      choice 3: and its building levels
 *   per_liege_max = 3             republic_baronies_limits "per_liege": at most this many baronies split off one realm
 *   italy = italy_region          republics_theocracies_scope 2: the EU5 region added to vanilla's HRE land
 *   europe = europe               republics_theocracies_scope 3: the EU5 continent
 * The kinds tick boxes (republics_theocracies_kinds) pick which of the two government lists count. See EU5World::splitRepublicsTheocracies.
 */

namespace mappers
{
class RepublicsTheocraciesMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	// "republic", "theocracy" or "" for a CK3 government.
	[[nodiscard]] std::string getKind(const std::string& government) const;
	[[nodiscard]] auto getMinBaronyDevelopment() const { return minBaronyDevelopment; }
	[[nodiscard]] auto getMinBaronyBuildings() const { return minBaronyBuildings; }
	[[nodiscard]] auto getPerLiegeMax() const { return perLiegeMax; }
	[[nodiscard]] const auto& getItaly() const { return italy; }
	[[nodiscard]] const auto& getEurope() const { return europe; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing. A list in the file replaces the default list.
	std::set<std::string> republicGovernments = {"republic_government", "merchant_government", "city_state_government", "trade_city_state_government"};
	std::set<std::string> theocracyGovernments = {"theocracy_government", "ecclesiastical_government"};
	double minBaronyDevelopment = 30.0;
	int minBaronyBuildings = 8;
	int perLiegeMax = 3;
	std::string italy = "italy_region";
	std::string europe = "europe";
};
} // namespace mappers

#endif // REPUBLICS_THEOCRACIES_MAPPER_H
