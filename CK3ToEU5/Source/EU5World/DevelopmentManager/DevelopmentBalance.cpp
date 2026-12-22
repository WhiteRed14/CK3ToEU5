#include "DevelopmentBalance.h"
#include <algorithm>
#include <ranges>
#include <vector>

namespace
{
// group -> the mean of its locations' values
std::map<std::string, double> groupMeans(const EU5::DevelopmentBalance::Values& values, const EU5::DevelopmentBalance::Groups& groups)
{
	std::map<std::string, std::pair<double, int>> sums;
	for (const auto& [location, value]: values)
		if (const auto& group = groups.find(location); group != groups.end())
		{
			sums[group->second].first += value;
			++sums[group->second].second;
		}
	std::map<std::string, double> means;
	for (const auto& [group, sumCount]: sums)
		means.emplace(group, sumCount.first / sumCount.second);
	return means;
}
} // namespace

EU5::DevelopmentBalance::Values EU5::DevelopmentBalance::smooth(const Values& values, const Groups& provinces, const double ownShare)
{
	const auto means = groupMeans(values, provinces);
	Values smoothed;
	for (const auto& [location, value]: values)
	{
		const auto& group = provinces.find(location);
		if (group == provinces.end())
			smoothed.emplace(location, value);
		else
			smoothed.emplace(location, ownShare * value + (1.0 - ownShare) * means.at(group->second));
	}
	return smoothed;
}

EU5::DevelopmentBalance::Values EU5::DevelopmentBalance::vanillaBased(const Values& values, const Values& vanilla, const Groups& areas, const double deviationFactor)
{
	const auto means = groupMeans(values, areas);
	Values based;
	for (const auto& [location, value]: values)
	{
		const auto& group = areas.find(location);
		const auto& vanillaValue = vanilla.find(location);
		if (group == areas.end() || vanillaValue == vanilla.end())
			based.emplace(location, value); // nothing to base it on
		else
			based.emplace(location, vanillaValue->second + deviationFactor * (value - means.at(group->second)));
	}
	return based;
}

EU5::DevelopmentBalance::Values EU5::DevelopmentBalance::applyFloor(const Values& values, const Values& vanilla, const double floor)
{
	Values floored;
	for (const auto& [location, value]: values)
	{
		const auto& vanillaValue = vanilla.find(location);
		floored.emplace(location, vanillaValue == vanilla.end() ? value : std::max(value, floor * vanillaValue->second));
	}
	return floored;
}

EU5::DevelopmentBalance::Values EU5::DevelopmentBalance::capAndShare(const Values& values, const Values& otherTerms, const Groups& areas, const double cap)
{
	const auto other = [&otherTerms](const std::string& location) {
		const auto& term = otherTerms.find(location);
		return term == otherTerms.end() ? 0.0 : term->second;
	};
	Values capped = values;

	// Land values by area; locations without an area are only cut.
	std::map<std::string, std::vector<std::pair<std::string, double>>> byArea; // area -> (location, land value)
	for (const auto& [location, value]: values)
	{
		const auto land = value + other(location);
		const auto& area = areas.find(location);
		if (area == areas.end())
		{
			if (land > cap)
				capped[location] = cap - other(location);
			continue;
		}
		byArea[area->second].emplace_back(location, land);
	}

	for (auto& members: byArea | std::views::values)
	{
		double excess = 0.0;
		for (auto& [location, land]: members)
			if (land > cap)
			{
				excess += land - cap;
				land = cap;
			}
		if (excess > 0.0)
		{
			// Water filling: raise the lowest to a common level h, as far as the excess goes, never above the cap.
			std::ranges::sort(members, {}, &std::pair<std::string, double>::second);
			double level = members.front().second;
			double remaining = excess;
			size_t filled = 1; // members[0..filled) sit at level
			while (remaining > 0.0)
			{
				const double next = filled < members.size() ? std::min(members[filled].second, cap) : cap;
				const double needed = (next - level) * static_cast<double>(filled);
				if (needed >= remaining)
				{
					level += remaining / static_cast<double>(filled);
					remaining = 0.0;
					break;
				}
				remaining -= needed;
				level = next;
				if (filled < members.size() && members[filled].second <= cap && level < cap)
					++filled;
				else
					break; // everyone is at the cap: the rest has nowhere to go
			}
			for (size_t i = 0; i < filled; ++i)
				members[i].second = std::max(members[i].second, level);
		}
		for (const auto& [location, land]: members)
			capped[location] = land - other(location);
	}
	return capped;
}
