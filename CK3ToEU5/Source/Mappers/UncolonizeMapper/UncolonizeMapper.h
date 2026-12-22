#ifndef UNCOLONIZE_MAPPER_H
#define UNCOLONIZE_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <set>
#include <string>

/* Fork (plan 8, launcher option uncolonize 2-5): configurables/uncolonize.txt.
 *   governments = { tribe steppe_horde }   EU5 government types (as government_map.txt makes them) whose land may become unowned
 *   outskirts_max_development = 3           choices 2 and 4: a location below this, outside its realm's capital area, goes
 *   realm_max_development = 3               choices 3 and 4: a realm whose locations average below this...
 *   realm_max_locations = 10                ...and that has at most this many locations goes entirely
 * Development is CK3's weighed value (dev_weights.txt), as the town ranks see it. See EU5World::uncolonize and EU5::Uncolonize.
 */

namespace mappers
{
class UncolonizeMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] const auto& getGovernments() const { return governments; }
	[[nodiscard]] auto getOutskirtsMaxDevelopment() const { return outskirtsMaxDevelopment; }
	[[nodiscard]] auto getRealmMaxDevelopment() const { return realmMaxDevelopment; }
	[[nodiscard]] auto getRealmMaxLocations() const { return realmMaxLocations; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing.
	std::set<std::string> governments = {"tribe", "steppe_horde"};
	double outskirtsMaxDevelopment = 3.0;
	double realmMaxDevelopment = 3.0;
	int realmMaxLocations = 10;
};
} // namespace mappers

#endif // UNCOLONIZE_MAPPER_H
