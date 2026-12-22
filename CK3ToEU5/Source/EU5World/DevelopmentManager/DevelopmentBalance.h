#ifndef EU5_DEVELOPMENT_BALANCE_H
#define EU5_DEVELOPMENT_BALANCE_H
#include <map>
#include <string>

/* Fork (plan 10, launcher option development_balance): evening out CK3's patchwork development.
 *
 * CK3 puts nearly all of a county's development in its holding barony; the empty baronies around it become EU5 locations with
 * next to nothing (Herat 54, Karokh beside it 0; Spoleto 52, Camerino 2). Vanilla's map is a heat map instead: on the 1172 test
 * save the spread inside an EU5 province was 6.2 converted against 1.7 in vanilla. These functions work on the converter's
 * "geographic" development (what EU5World writes as region + area + province + location terms), location by location, grouped
 * by EU5 province or area. They're pure: EU5World::balanceDevelopment gathers the inputs and calls them in this order:
 *
 *   smooth            value = own_share x value + (1 - own_share) x the mean of its EU5 province. Province totals are kept.
 *   vanillaBased      value = vanilla's value + deviation_factor x (value - the mean of its EU5 area). Keeps vanilla's level
 *                     and heat-map shape (vanilla's regional base comes back), with CK3 moving each location up or down.
 *   applyFloor        value = at least floor x vanilla's value.
 *   capAndShare       no location's land value (value + its other terms: base, vegetation, climate, topography, coast...)
 *                     above the cap; what's cut off goes to the lowest locations of the same EU5 area, lowest first
 *                     ("water filling"), never lifting them above the cap. Area totals are kept unless the whole area is full.
 *
 * Group keys are EU5 province or area names; a location without a group keeps its value.
 */

namespace EU5::DevelopmentBalance
{
using Values = std::map<std::string, double>;	  // location -> value
using Groups = std::map<std::string, std::string>; // location -> its province or area

[[nodiscard]] Values smooth(const Values& values, const Groups& provinces, double ownShare);
[[nodiscard]] Values vanillaBased(const Values& values, const Values& vanilla, const Groups& areas, double deviationFactor);
[[nodiscard]] Values applyFloor(const Values& values, const Values& vanilla, double floor);
// otherTerms: location -> the rest of its development in game (missing: 0). The cap is on value + otherTerms.
[[nodiscard]] Values capAndShare(const Values& values, const Values& otherTerms, const Groups& areas, double cap);
} // namespace EU5::DevelopmentBalance

#endif // EU5_DEVELOPMENT_BALANCE_H
