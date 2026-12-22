#ifndef POPULATION_WEIGHTS_MAPPER_H
#define POPULATION_WEIGHTS_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <map>
#include <set>
#include <string>

/* Fork (plan 1, launcher options population 2-5 and population_factors): configurables/population_weights.txt.
 *
 * A converted location's population weight is the product of four factors, each 1 unless its population_factors box is ticked:
 *   development   dev_base + its development (below 0 counts as 0)
 *   rank          rank_village / rank_town / rank_city / rank_megalopolis
 *   terrain       (1 + vegetation) x (1 + climate) x (1 + topography), by its traits in location_templates.txt
 *   water         1 + coastal (if it has a port) + river x its river size (rivers.png, river_widths)
 * and the limits the size choices use: share_min/share_max (2 and 3), rescale_min/rescale_max (4), empty_location_share.
 * The file's header explains the numbers. getWeight is pure.
 */

namespace mappers
{
// Which population_factors boxes are ticked.
struct PopulationFactors
{
	bool development = false;
	bool rank = false;
	bool terrain = false;
	bool water = false;
};

class PopulationWeightsMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	// rank: "", rural_settlement, town, city or megalopolis. traits: vegetation, climate, topography -> value. riverSize 0-5.
	[[nodiscard]] double getWeight(double development,
		 const std::string& rank,
		 const std::map<std::string, std::string>& traits,
		 bool coastal,
		 int riverSize,
		 const PopulationFactors& factors) const;
	[[nodiscard]] int getRiverSize(int paletteIndex) const; // 0: not a river width

	[[nodiscard]] auto getShareMin() const { return shareMin; }
	[[nodiscard]] auto getShareMax() const { return shareMax; }
	[[nodiscard]] auto getRescaleMin() const { return rescaleMin; }
	[[nodiscard]] auto getRescaleMax() const { return rescaleMax; }
	[[nodiscard]] auto getEmptyLocationShare() const { return emptyLocationShare; }

  private:
	void registerKeys();

	// Same as the shipped file, in case it goes missing.
	double devBase = 10.0;
	std::map<std::string, double> rankFactors = {{"village", 1.0}, {"town", 1.5}, {"city", 2.5}, {"megalopolis", 4.0}};
	std::map<std::string, std::map<std::string, double>> traitValues; // vegetation, climate, topography -> value -> fraction
	double coastal = 0.25;
	double river = 0.1;
	std::map<int, int> riverWidths; // rivers.png palette index -> river size
	double shareMin = 0.25;
	double shareMax = 4.0;
	double rescaleMin = 0.5;
	double rescaleMax = 2.0;
	double emptyLocationShare = 0.5;
};
} // namespace mappers

#endif // POPULATION_WEIGHTS_MAPPER_H
