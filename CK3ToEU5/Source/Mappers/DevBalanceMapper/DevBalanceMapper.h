#ifndef DEV_BALANCE_MAPPER_H
#define DEV_BALANCE_MAPPER_H
#include "Parser.h"
#include <filesystem>

/* Fork (plan 10, launcher option development_balance): configurables/dev_balance.txt, four numbers.
 *   own_share = 0.5         Smooth: a location keeps this share of its own value, the rest is its EU5 province's mean.
 *   deviation_factor = 0.5  Vanilla-based: vanilla's value plus this times the location's deviation from its area's CK3 mean.
 *   floor = 0.6             Smooth + floor + cap: at least this share of vanilla's value.
 *   cap = 43                The caps: no location's land value (development before roads, town or city rank and, unless
 *                           terrain_development = 3, rivers) above this; 43 + a city's 5 = 48, vanilla's highest.
 * See EU5::DevelopmentBalance for what each does.
 */

namespace mappers
{
class DevBalanceMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] auto getOwnShare() const { return ownShare; }
	[[nodiscard]] auto getDeviationFactor() const { return deviationFactor; }
	[[nodiscard]] auto getFloor() const { return floor; }
	[[nodiscard]] auto getCap() const { return cap; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing.
	double ownShare = 0.5;
	double deviationFactor = 0.5;
	double floor = 0.6;
	double cap = 43.0;
};
} // namespace mappers

#endif // DEV_BALANCE_MAPPER_H
