#ifndef EU5_BUILDING_TYPE_H
#define EU5_BUILDING_TYPE_H
#include "Parser.h"
#include <map>
#include <set>

/* village_granary = { rural_settlement = yes town = no city = no location_potential = { ... } ... }
 * Where a building may stand. BuildingTypeLoader and LocationPotential say what we make of it.
 */

namespace EU5
{
class BuildingType: commonItems::parser
{
  public:
	explicit BuildingType(std::istream& theStream);

	[[nodiscard]] std::set<std::string> getForbiddenRanks() const;
	[[nodiscard]] const auto& getLocationPotential() const { return locationPotential; }

  private:
	void registerKeys();

	std::map<std::string, std::string> rankAnswers; // rural_settlement, town, city, megalopolis (fork) -> yes, no, setup_only
	std::string locationPotential;						// the block, verbatim
};
} // namespace EU5

#endif // EU5_BUILDING_TYPE_H
