#include "PopulationBalance.h"
#include <algorithm>
#include <ranges>

namespace
{
double weightOf(const EU5::PopulationBalance::Values& weights, const std::string& location)
{
	const auto& weight = weights.find(location);
	return weight == weights.end() ? 0.0 : weight->second;
}

// group -> the mean weight of its locations
std::map<std::string, double> meanWeights(const EU5::PopulationBalance::Values& sizes,
	 const EU5::PopulationBalance::Values& weights,
	 const EU5::PopulationBalance::Groups& groups)
{
	std::map<std::string, std::pair<double, int>> sums;
	for (const auto& location: sizes | std::views::keys)
		if (const auto& group = groups.find(location); group != groups.end())
		{
			sums[group->second].first += weightOf(weights, location);
			++sums[group->second].second;
		}
	std::map<std::string, double> means;
	for (const auto& [group, sumCount]: sums)
		means.emplace(group, sumCount.first / sumCount.second);
	return means;
}

// The weight against the group's mean, clamped. A group whose weights are all 0 leaves everyone as they are.
double factorOf(const double weight, const double mean, const double minFactor, const double maxFactor)
{
	if (mean <= 0.0)
		return 1.0;
	return std::clamp(weight / mean, minFactor, maxFactor);
}
} // namespace

EU5::PopulationBalance::Values EU5::PopulationBalance::share(const Values& sizes,
	 const Values& weights,
	 const Groups& groups,
	 const double minFactor,
	 const double maxFactor)
{
	const auto means = meanWeights(sizes, weights, groups);
	Values scaled;
	std::map<std::string, std::pair<double, double>> totals; // group -> old total, scaled total
	for (const auto& [location, size]: sizes)
	{
		const auto& group = groups.find(location);
		if (group == groups.end())
		{
			scaled.emplace(location, size);
			continue;
		}
		const auto newSize = size * factorOf(weightOf(weights, location), means.at(group->second), minFactor, maxFactor);
		scaled.emplace(location, newSize);
		totals[group->second].first += size;
		totals[group->second].second += newSize;
	}
	// Back to each group's old total.
	for (auto& [location, size]: scaled)
		if (const auto& group = groups.find(location); group != groups.end())
			if (const auto& [oldTotal, newTotal] = totals.at(group->second); newTotal > 0.0)
				size *= oldTotal / newTotal;
	return scaled;
}

EU5::PopulationBalance::Values EU5::PopulationBalance::rescale(const Values& sizes,
	 const Values& weights,
	 const Groups& groups,
	 const double minFactor,
	 const double maxFactor)
{
	const auto means = meanWeights(sizes, weights, groups);
	Values scaled;
	for (const auto& [location, size]: sizes)
	{
		const auto& group = groups.find(location);
		scaled.emplace(location, group == groups.end() ? size : size * factorOf(weightOf(weights, location), means.at(group->second), minFactor, maxFactor));
	}
	return scaled;
}

EU5::PopulationBalance::Values EU5::PopulationBalance::model(const Values& sizes, const Values& weights)
{
	double total = 0.0;
	double totalWeight = 0.0;
	for (const auto& [location, size]: sizes)
	{
		total += size;
		totalWeight += weightOf(weights, location);
	}
	if (totalWeight <= 0.0)
		return sizes;
	Values modelled;
	for (const auto& location: sizes | std::views::keys)
		modelled.emplace(location, total * weightOf(weights, location) / totalWeight);
	return modelled;
}
