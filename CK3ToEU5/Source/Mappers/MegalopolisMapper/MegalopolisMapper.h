#ifndef MEGALOPOLIS_MAPPER_H
#define MEGALOPOLIS_MAPPER_H
#include "Parser.h"
#include <filesystem>

/* Fork (plan 5, launcher option megalopolises = 5, "by thresholds"): configurables/megalopolis.txt, three numbers.
 *   min_development = 75   the capital's development (what town ranks look at: CK3's weighed value, or the written one with
 *                          development_thresholds = 2)
 *   min_locations = 20     its country's converted locations
 *   max_count = 8          at most this many, the most developed first
 * Only city-rank capitals of independent countries qualify. See LocationManager::pickMegalopolises.
 */

namespace mappers
{
class MegalopolisMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] auto getMinDevelopment() const { return minDevelopment; }
	[[nodiscard]] auto getMinLocations() const { return minLocations; }
	[[nodiscard]] auto getMaxCount() const { return maxCount; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing.
	double minDevelopment = 75.0;
	int minLocations = 20;
	int maxCount = 8;
};
} // namespace mappers

#endif // MEGALOPOLIS_MAPPER_H
