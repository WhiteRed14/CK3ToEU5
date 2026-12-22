#ifndef EU5_POPULATION_BALANCE_H
#define EU5_POPULATION_BALANCE_H
#include <map>
#include <string>

/* Fork (plan 1, launcher option population 2-5): new population sizes for the converted locations.
 *
 * Each location has its present size (vanilla's 1337 pops, in thousands, summed over every pop) and a weight from
 * PopulationWeightsMapper (CK3 development x rank x terrain x water, as population_factors ticks them). The functions are pure;
 * EU5World::resizePopulation gathers the inputs and LocationManager::resizePops applies the result, scaling every pop of a
 * location alike.
 *
 *   share      population 2 (groups = EU5 areas) and 3 (groups = EU5 regions): each group keeps its total. A location's factor is
 *              its weight / the group's mean weight, clamped to minFactor-maxFactor; new size = size x factor, then all of the
 *              group's sizes are scaled to its old total. People move toward the heavier locations; vanilla's shape stays as
 *              the base.
 *   rescale    population 4 (groups = EU5 regions): new size = size x (weight / the group's mean weight), clamped to
 *              minFactor-maxFactor. Totals change.
 *   model      population 5: the converted land keeps its total; each location gets total x weight / the sum of weights.
 *              Vanilla's sizes don't matter beyond the total.
 *
 * A location without a group keeps its size (share, rescale). Mean weights are over the group's locations with a size.
 */

namespace EU5::PopulationBalance
{
using Values = std::map<std::string, double>;	  // location -> size or weight
using Groups = std::map<std::string, std::string>; // location -> its area or region

[[nodiscard]] Values share(const Values& sizes, const Values& weights, const Groups& groups, double minFactor, double maxFactor);
[[nodiscard]] Values rescale(const Values& sizes, const Values& weights, const Groups& groups, double minFactor, double maxFactor);
[[nodiscard]] Values model(const Values& sizes, const Values& weights);
} // namespace EU5::PopulationBalance

#endif // EU5_POPULATION_BALANCE_H
