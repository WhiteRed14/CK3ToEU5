#ifndef EU5_DEVELOPMENT_MANAGER_H
#define EU5_DEVELOPMENT_MANAGER_H
#include "DevTerrainMapper/DevTerrainMapper.h"
#include "RegionManager/RegionManager.h"
#include "VanillaSetupLoader/VanillaBlock.h"
#include <map>
#include <string>
#include <vector>

/* EU5 has one development formula for the whole world: every term that fits a location is added together - base, coastal, river,
 * terrain, climate, and region, area, province and location bonuses. We keep vanilla's formula as it is, so that everything outside
 * CK3's map comes out as in vanilla, and pin the places CK3 knew to the development we want them at, with a location term that
 * makes up the difference between that and what vanilla gives their region, area and province.
 *
 * The lay of the land (terrain, climate, rivers, roads, rank) still counts on top, as it does in vanilla. What CK3 tells us
 * replaces only vanilla's guess about how developed a part of the world was.
 */

namespace EU5
{
class DevelopmentManager
{
  public:
	void loadVanillaFormula(const VanillaBlock& formula);

	// What vanilla's region, area, province and location terms give this location.
	[[nodiscard]] double getGeographicDevelopment(const std::string& location, const RegionManager& regionManager) const;

	// Makes region + area + province + location add up to geographicDevelopment for this location.
	void setGeographicDevelopment(const std::string& location, double geographicDevelopment, const RegionManager& regionManager);

	// Fork (plan 10). A location's development from the lay of the land, by the formula's terms as they stand: base, its
	// vegetation, climate and topography, coastal x harbour suitability (if it has a port) and river x river size. That's what
	// the balancing caps on top of the geographic terms; roads and town or city rank aren't in it.
	[[nodiscard]] double getLandTerms(const std::map<std::string, std::string>& traits, bool coastal, double harborSuitability, int riverSize) const;
	// Fork (terrain_development = 2): dev_terrain.txt's values replace vanilla's vegetation, climate, topography, coastal and river
	// terms in the global formula (new keys are added). river is the value for size 1: EU5 multiplies it by the river's size.
	// EU5 multiplies coastal by natural harbour suitability whatever coastal_times_harbor says. Lake shores have no key.
	void overrideLandTerms(const mappers::DevTerrainMapper& terrainMapper);
	// Fork (terrain_development = 3): what dev_terrain.txt's values give a location minus what vanilla's terms give it, to fold
	// into its own term. Lake shores have no vanilla term; a trait value dev_terrain.txt doesn't name keeps vanilla's.
	[[nodiscard]] double getTerrainDifference(const mappers::DevTerrainMapper& terrainMapper,
		 const std::map<std::string, std::string>& traits,
		 bool coastal,
		 double harborSuitability,
		 int riverSize,
		 bool lakeShore) const;

	[[nodiscard]] bool isVanilla() const { return locationTerms.empty(); }
	[[nodiscard]] std::vector<std::pair<std::string, std::string>> getFormula() const; // vanilla's terms in order, then ours.

  private:
	[[nodiscard]] double getTerm(const std::string& key) const;
	[[nodiscard]] double getParentsDevelopment(const std::string& location, const RegionManager& regionManager) const; // region + area + province

	std::vector<std::pair<std::string, std::string>> vanillaTerms; // key -> value, as written
	std::map<std::string, double> vanillaValues;							// the same, as numbers
	std::map<std::string, double> locationTerms;							// ours, they replace vanilla's for the same location
};
} // namespace EU5

#endif // EU5_DEVELOPMENT_MANAGER_H
