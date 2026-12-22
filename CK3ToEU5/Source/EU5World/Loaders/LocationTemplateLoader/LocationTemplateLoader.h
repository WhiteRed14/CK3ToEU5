#ifndef EU5_LOCATION_TEMPLATE_LOADER_H
#define EU5_LOCATION_TEMPLATE_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <map>
#include <optional>
#include <string>

/* What the land is like where, from in_game/map_data/location_templates.txt:
 * stockholm = { topography = flatland vegetation = grasslands climate = continental religion = catholic culture = swedish raw_material = clay }
 * We keep the lay of the land - topography, vegetation, climate, raw_material - which is what buildings ask of a location.
 */

namespace EU5
{
class LocationTemplateLoader: commonItems::parser
{
  public:
	void loadLocationTemplates(const commonItems::ModFilesystem& modFS);
	void loadLocationTemplates(std::istream& theStream);

	// topography, vegetation, climate, raw_material -> what the location has. Nothing for a location we don't know.
	[[nodiscard]] std::optional<std::map<std::string, std::string>> getTraits(const std::string& location) const;
	// Fork (plan 10): natural_harbor_suitability, 0-1, which EU5's coastal development term is multiplied by. 0 if none given.
	[[nodiscard]] double getHarborSuitability(const std::string& location) const;

  private:
	void registerKeys();

	std::map<std::string, std::map<std::string, std::string>> traits;
	std::map<std::string, double> harborSuitabilities;
};
} // namespace EU5

#endif // EU5_LOCATION_TEMPLATE_LOADER_H
