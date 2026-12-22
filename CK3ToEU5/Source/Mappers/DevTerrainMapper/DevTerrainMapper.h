#ifndef DEV_TERRAIN_MAPPER_H
#define DEV_TERRAIN_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <map>
#include <optional>
#include <string>

/* Fork (plan 10, launcher option terrain_development 2 and 3): configurables/dev_terrain.txt, the fork's values for the lay of
 * the land in EU5's development formula, in place of vanilla's.
 *
 *   vegetation = { farmland = 5.3 ... }   climate = { mediterranean = 5 ... }   topography = { mountains = -11.7 ... }
 *   coastal = 2.8                         coastal_times_harbor = no
 *   river = { 1 = 1.3 ... 5 = 6.7 }       river_widths = { 4 = 1 5 = 2 ... }   lake_shore = 1.5
 *
 * vegetation, climate and topography values go by the location's traits in location_templates.txt. coastal is for locations
 * with a port (ports.csv), times their natural harbour suitability if coastal_times_harbor = yes. river is by EU5 river size,
 * river_widths turns rivers.png's palette index (EU5 draws 13 widths, indices 3-15) into that size. lake_shore is for a land
 * location touching a lake (default.map's lakes). The file's header explains where each number comes from.
 */

namespace mappers
{
class DevTerrainMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	// vegetation, climate or topography -> its value for that trait value; nothing if the file doesn't name it.
	[[nodiscard]] std::optional<double> getTraitValue(const std::string& trait, const std::string& value) const;
	[[nodiscard]] const auto& getTraitValues() const { return traitValues; } // trait -> value -> number
	[[nodiscard]] auto getCoastal() const { return coastal; }
	[[nodiscard]] auto isCoastalTimesHarbor() const { return coastalTimesHarbor; }
	[[nodiscard]] double getRiverValue(int size) const; // 0 for size 0 or a size the file doesn't name
	[[nodiscard]] int getRiverSize(int paletteIndex) const; // 0: not a river width
	[[nodiscard]] auto getLakeShore() const { return lakeShore; }

  private:
	void registerKeys();

	std::map<std::string, std::map<std::string, double>> traitValues;
	double coastal = 0.0;
	bool coastalTimesHarbor = false;
	std::map<int, double> riverValues;	// size -> value
	std::map<int, int> riverWidths;		// rivers.png palette index -> size
	double lakeShore = 0.0;
};
} // namespace mappers

#endif // DEV_TERRAIN_MAPPER_H
