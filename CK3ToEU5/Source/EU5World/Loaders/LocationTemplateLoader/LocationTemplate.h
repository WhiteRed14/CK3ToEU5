#ifndef EU5_LOCATION_TEMPLATE_H
#define EU5_LOCATION_TEMPLATE_H
#include "Parser.h"
#include <map>

/* stockholm = { topography = flatland vegetation = grasslands climate = continental religion = catholic culture = swedish
 *   raw_material = clay }
 */

namespace EU5
{
class LocationTemplate: commonItems::parser
{
  public:
	explicit LocationTemplate(std::istream& theStream);

	[[nodiscard]] const auto& getTraits() const { return traits; }
	[[nodiscard]] const auto& getCulture() const { return culture; }
	[[nodiscard]] auto getHarborSuitability() const { return harborSuitability; } // fork (plan 10): 0 if none given

  private:
	void registerKeys();

	std::map<std::string, std::string> traits; // topography, vegetation, climate, raw_material -> what the location has
	double harborSuitability = 0.0; // natural_harbor_suitability = 0.75: how good a port the coast makes, 0-1
	std::string culture;								 // who lived there when the world was made. Lakes, seas and wastelands have nobody.
};
} // namespace EU5

#endif // EU5_LOCATION_TEMPLATE_H
