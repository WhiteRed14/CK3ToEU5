#include "BuildingCountries.h"
#include <algorithm>
#include <ranges>

namespace
{
// Most developed first, ties by name, so that every run agrees.
void sortByDevelopment(std::vector<EU5::BuildingCountries::Site>& sites)
{
	std::ranges::sort(sites, [](const auto& a, const auto& b) {
		if (a.development != b.development)
			return a.development > b.development;
		return a.name < b.name;
	});
}
} // namespace

std::vector<EU5::BuildingCountries::PlacedBuilding> EU5::BuildingCountries::placeVanillaBuildings(const std::vector<PlacedBuilding>& buildings,
	 const Configuration::BANKSHANSASITES choice,
	 const std::map<std::string, Site>& sites)
{
	using enum Configuration::BANKSHANSASITES;
	const auto isTown = [&sites](const std::string& location) {
		const auto& site = sites.find(location);
		return site == sites.end() || site->second.town;
	};
	std::vector<PlacedBuilding> placed;
	std::vector<PlacedBuilding> homeless; // NearestTown: those still looking for a town
	for (const auto& building: buildings)
	{
		if (choice == AllVanilla || isTown(building.location))
			placed.emplace_back(building);
		else if (choice == NearestTown)
			homeless.emplace_back(building);
	}
	if (homeless.empty())
		return placed;

	std::map<std::string, std::vector<Site>> townsByArea;
	for (const auto& site: sites | std::views::values)
		if (site.town)
			townsByArea[site.area].emplace_back(site);
	for (auto& towns: townsByArea | std::views::values)
		sortByDevelopment(towns);
	std::set<std::pair<std::string, std::string>> taken; // type, location
	for (const auto& building: placed)
		taken.emplace(building.type, building.location);
	for (auto building: homeless)
	{
		const auto& towns = townsByArea[sites.at(building.location).area];
		const auto& town = std::ranges::find_if(towns, [&taken, &building](const Site& site) {
			return !taken.contains({building.type, site.name});
		});
		if (town == towns.end())
			continue; // no town left in the area: the building goes
		building.location = town->name;
		taken.emplace(building.type, building.location);
		placed.emplace_back(building);
	}
	return placed;
}

std::vector<std::string> EU5::BuildingCountries::pickSites(const std::vector<Site>& sites, const size_t count, const std::set<std::string>& excluded)
{
	auto candidates = sites;
	std::erase_if(candidates, [&excluded](const Site& site) {
		return !site.town || !site.fits || excluded.contains(site.name);
	});
	sortByDevelopment(candidates);
	std::vector<std::string> picked;
	for (const auto& site: candidates)
	{
		if (picked.size() >= count)
			break;
		picked.emplace_back(site.name);
	}
	return picked;
}

std::vector<EU5::BuildingCountries::PlacedBuilding> EU5::BuildingCountries::spreadBuildings(const std::string& tag,
	 const std::vector<PlacedBuilding>& vanillaBuildings,
	 const std::vector<std::string>& orderedSites)
{
	std::map<std::string, std::vector<int>> levelsByType; // ordered by type, so every run agrees
	for (const auto& building: vanillaBuildings)
		levelsByType[building.type].emplace_back(building.level);
	std::vector<PlacedBuilding> placed;
	for (auto& [type, levels]: levelsByType)
	{
		std::ranges::sort(levels, std::greater<>());
		for (size_t index = 0; index < levels.size() && index < orderedSites.size(); ++index)
			placed.emplace_back(PlacedBuilding{type, levels[index], tag, orderedSites[index]});
	}
	return placed;
}

std::string EU5::BuildingCountries::pickCapital(const std::string& capital, const std::vector<std::string>& locations, const std::map<std::string, Site>& sites)
{
	if (const auto& site = sites.find(capital); site == sites.end() || site->second.town)
		return capital;
	std::vector<Site> towns;
	for (const auto& location: locations)
		if (const auto& site = sites.find(location); site != sites.end() && site->second.town)
			towns.emplace_back(site->second);
	if (towns.empty())
		return capital;
	sortByDevelopment(towns);
	return towns.front().name;
}

std::vector<EU5::BuildingCountries::PlacedBuilding> EU5::BuildingCountries::planClanBuildings(const std::string& tag,
	 const std::string& seat,
	 std::vector<Site> locations,
	 const int shoen,
	 const int yamashiro)
{
	std::vector<PlacedBuilding> placed{{"yakata", 1, tag, seat}};
	std::erase_if(locations, [&seat](const Site& site) {
		return site.name == seat;
	});
	sortByDevelopment(locations);
	auto index = 0;
	for (const auto& site: locations)
	{
		if (index >= shoen + yamashiro)
			break;
		placed.emplace_back(PlacedBuilding{index < shoen ? "shoen" : "yamashiro", 1, tag, site.name});
		++index;
	}
	return placed;
}
