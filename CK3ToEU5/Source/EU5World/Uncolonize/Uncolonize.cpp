#include "Uncolonize.h"
#include <cstdint>
#include <numeric>

std::set<std::string> EU5::Uncolonize::pickUncolonized(const std::vector<RealmLand>& realms, const Configuration::UNCOLONIZE choice, const Rules& rules)
{
	using enum Configuration::UNCOLONIZE;
	std::set<std::string> picked;
	for (const auto& realm: realms)
	{
		if (!realm.eligible || realm.locations.empty())
			continue;
		if (choice == VanillaEmpty)
		{
			for (const auto& location: realm.locations)
				if (!location.vanillaOwned)
					picked.insert(location.name);
			continue;
		}
		if (choice == WholeRealms || choice == OutskirtsAndRealms)
		{
			const auto total = std::accumulate(realm.locations.begin(), realm.locations.end(), 0.0, [](const double sum, const LandLocation& location) {
				return sum + location.development;
			});
			if (static_cast<int>(realm.locations.size()) <= rules.realmMaxLocations &&
				 total / static_cast<double>(realm.locations.size()) < rules.realmMaxDevelopment)
			{
				for (const auto& location: realm.locations)
					picked.insert(location.name);
				continue;
			}
		}
		if ((choice == Outskirts || choice == OutskirtsAndRealms) && !realm.capitalArea.empty())
			for (const auto& location: realm.locations)
				if (location.area != realm.capitalArea && location.development < rules.outskirtsMaxDevelopment)
					picked.insert(location.name);
	}
	return picked;
}

std::string EU5::Uncolonize::dominant(const std::map<std::string, double>& sizes)
{
	std::string best;
	double bestSize = 0.0;
	for (const auto& [key, size]: sizes) // map order: the first of the tied stays
		if (size > bestSize)
		{
			best = key;
			bestSize = size;
		}
	return best;
}

std::array<int, 3> EU5::Uncolonize::pickColor(const std::string& key)
{
	std::uint32_t hash = 2166136261u; // FNV-1a offset basis
	for (const auto character: key)
	{
		hash ^= static_cast<unsigned char>(character);
		hash *= 16777619u; // FNV prime
	}
	return {70 + static_cast<int>(hash % 120), 70 + static_cast<int>(hash / 120 % 120), 70 + static_cast<int>(hash / 14400 % 120)};
}
