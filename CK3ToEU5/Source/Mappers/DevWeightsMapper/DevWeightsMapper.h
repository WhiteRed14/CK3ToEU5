#ifndef DEV_WEIGHTS_MAPPER_H
#define DEV_WEIGHTS_MAPPER_H
#include "Parser.h"
#include <filesystem>

/* DevWeightsMapper reads dev_weights.txt: the numbers that turn a CK3 barony and its county into EU5 development.
 * getBaronyDevelopment() is the file's formula: holding + (size level - 1) * size + building levels * building.
 * Spreading it over the EU5 locations a barony maps to is the caller's business.
 */

namespace mappers
{
// Fork (plan 10, launcher option development_inputs): which inputs use the fork's curves instead of the straight lines above.
struct DevInputs
{
	bool sizeRoot = false;		  // "size": province size counts by the square root of its levels above 1, times dev_from_size_root
	bool buildingRoot = false;	  // "buildings": building levels count by their square root, times dev_from_building_root
	bool emptyBaronies = false;  // "empty_baronies": a barony without a holding gets empty_barony_share of its county's holdings' mean
	[[nodiscard]] bool any() const { return sizeRoot || buildingRoot || emptyBaronies; }
};

class DevWeightsMapper: commonItems::parser
{
  public:
	DevWeightsMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] auto getDevFromHolding() const { return devFromHolding; }
	[[nodiscard]] auto getDevFromSize() const { return devFromSize; }
	[[nodiscard]] auto getDevFromBuilding() const { return devFromBuilding; }
	// Per point of CK3 county prosperity (0-100), once per location: a prosperous county is a developed one.
	[[nodiscard]] auto getDevFromProsperity() const { return devFromProsperity; }

	[[nodiscard]] double getBaronyDevelopment(int provinceSizeLevel, int buildingLevels) const;
	// Fork: the same with development_inputs' curves where they're ticked. With no input ticked, the same as above.
	[[nodiscard]] double getBaronyDevelopment(int provinceSizeLevel, int buildingLevels, const DevInputs& inputs) const;
	[[nodiscard]] auto getDevFromSizeRoot() const { return devFromSizeRoot; }
	[[nodiscard]] auto getDevFromBuildingRoot() const { return devFromBuildingRoot; }
	[[nodiscard]] auto getEmptyBaronyShare() const { return emptyBaronyShare; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing.
	double devFromHolding = 8;
	double devFromSize = 4;
	double devFromBuilding = 0.5;
	double devFromProsperity = 0.1;
	// Fork (development_inputs), same as the shipped file.
	double devFromSizeRoot = 4.25;	  // size 9 (8 levels above 1): 4.25 x sqrt(8) = 12, not 32
	double devFromBuildingRoot = 2.25; // 20 levels (a median castle): 2.25 x sqrt(20) = 10, as the straight line; 75 levels: 19.5, not 37.5
	double emptyBaronyShare = 0.5;	  // an empty barony: half its county's holding baronies' mean
};
} // namespace mappers

#endif // DEV_WEIGHTS_MAPPER_H
