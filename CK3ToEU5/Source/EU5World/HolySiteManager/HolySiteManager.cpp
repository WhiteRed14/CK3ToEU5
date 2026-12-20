#include "HolySiteManager.h"
#include "CK3LocalizationLoader/CK3LocalizationLoader.h"
#include "CountyManager/CountyDetail.h"
#include "CultureManager/EU5CultureManager.h"
#include "LocationManager/EU5Location.h"
#include "Log.h"
#include "ProvinceManager/CK3Province.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3ReligionManager.h"
#include "ReligionManager/CK3Rite.h"
#include "TitleManager/TitleManager.h"
#include <algorithm>
#include <ranges>

namespace
{
int rankOrder(const std::string& rank)
{
	if (rank == "megalopolis")
		return 3;
	if (rank == "city")
		return 2;
	if (rank == "town")
		return 1;
	return 0;
}

bool vanillaHas(const std::vector<EU5::VanillaHolySite>& vanillaSites, const std::string& location, const std::string& religion, const std::string& type = {})
{
	return std::ranges::any_of(vanillaSites, [&](const EU5::VanillaHolySite& site) {
		return site.location == location && (type.empty() || site.type == type) && std::ranges::find(site.religions, religion) != site.religions.end();
	});
}

// language -> pattern with $LOCATION$ -> language -> name.
std::map<std::string, std::string> fillNames(const std::map<std::string, std::string>& patterns, const std::string& location)
{
	std::map<std::string, std::string> names;
	for (const auto& [language, pattern]: patterns)
	{
		auto name = pattern;
		if (const auto pos = name.find("$LOCATION$"); pos != std::string::npos)
			name.replace(pos, 10, "$" + location + "$");
		names.emplace(language, name);
	}
	if (names.empty())
		names.emplace("english", "$" + location + "$");
	return names;
}
} // namespace

void EU5::HolySiteManager::importHolySites(const CK3::ReligionManager& religionManager,
	 const CK3::TitleManager& titleManager,
	 const CK3::LocalizationLoader& localizationLoader,
	 const mappers::ProvinceMapper& provinceMapper,
	 const std::map<std::string, std::shared_ptr<Location>>& locations,
	 const std::map<std::string, double>& developments,
	 const CultureManager& cultureManager,
	 const std::map<std::string, HolySiteReligion>& religions,
	 const HolySiteLoader& vanillaHolySites,
	 const mappers::HolySiteMapper& holySiteMapper,
	 const Configuration::HOLYSITES holySitesOption,
	 const Configuration::HOLYSITECITIES holySiteCitiesOption,
	 const Configuration::HOLYSITEBUILDINGS holySiteBuildingsOption)
{
	if (holySitesOption == Configuration::HOLYSITES::Off)
	{
		Log(LogLevel::Info) << "<> EU5 keeps its own holy sites, per configuration.";
		return;
	}
	Log(LogLevel::Info) << "-> Converting holy sites.";

	std::map<std::string, std::string> ranks;
	for (const auto& [name, location]: locations)
		ranks.emplace(name, location->getRank());

	// Faiths whose religion EU5 has or we made. The rest are long gone and bring nothing.
	std::map<long long, std::string> faithReligions;
	for (const auto& [faithID, faith]: religionManager.getFaiths())
		if (faith)
			if (const auto& religion = cultureManager.findReligion(*faith); religion && religions.contains(*religion))
				faithReligions.emplace(faithID, *religion);

	std::map<std::string, int> typeCounts;
	for (const auto& site: religionManager.getHolySites() | std::views::values)
		++typeCounts[site->getType()];

	std::vector<HolySiteClaim> claims;
	std::set<std::string> usedKeys;
	auto unplaced = 0;
	for (const auto& [siteID, site]: religionManager.getHolySites())
	{
		std::map<std::string, bool> siteReligions; // religion -> eminent
		for (const auto faithID: site->getFaithIDs())
		{
			const auto& religionItr = faithReligions.find(faithID);
			if (religionItr == faithReligions.end())
				continue;
			const auto& faith = religionManager.getFaith(faithID);
			siteReligions[religionItr->second] |= faith && faith->getEminentHolySiteIDs().contains(siteID);
		}
		if (siteReligions.empty())
			continue;

		const auto& barony = site->getBaronyID() ? titleManager.getTitleByID(*site->getBaronyID()) : nullptr;
		auto location = holySiteMapper.getLocation(site->getType());
		if (!location && barony)
		{
			std::vector<std::string> candidates;
			for (const auto provinceID: barony->getProvinceIDs())
				for (const auto& candidate: provinceMapper.getEU5Locations(provinceID))
					candidates.emplace_back(candidate);
			location = pickLocation(barony->getName(), candidates, ranks, developments);
		}
		if (!location)
		{
			Log(LogLevel::Warning) << "CK3 holy site " << site->getType() << " has no EU5 location. Leaving it behind.";
			++unplaced;
			continue;
		}

		auto siteKey = "ck3_" + site->getType();
		if (typeCounts[site->getType()] > 1 || usedKeys.contains(siteKey))
			siteKey += "_" + *location;
		while (usedKeys.contains(siteKey))
			siteKey += "_" + std::to_string(siteID);
		usedKeys.insert(siteKey);

		for (const auto& [religion, eminent]: siteReligions)
			claims.emplace_back(HolySiteClaim{siteKey, site->getType(), *location, religion, eminent, holySiteMapper.getImportance(eminent, site->getRelicRarity())});

		// A site founded in game is called after the holding it is in, as CK3 does; a historical one after itself.
		std::map<std::string, std::string> names;
		if (localizationLoader.getTextForKey("holy_site_" + site->getType() + "_dynamic_name", "english") && barony)
			names = barony->getLocalizedNames();
		if (names.empty())
			if (const auto& ck3Names = localizationLoader.getLocalizedNames("holy_site_" + site->getType() + "_name"); ck3Names)
				names = *ck3Names;
		if (names.empty() && barony)
			names = barony->getLocalizedNames();
		if (names.empty())
			names.emplace("english", "$" + *location + "$");
		localizations[siteKey] = names;
	}
	assignTypes(claims, holySiteMapper, religions);

	// Lesser holy sites from buildings, of the faith of the county they stand in.
	std::vector<HolySiteClaim> buildingClaims;
	auto buildingsFound = 0;
	auto unfitting = 0;
	if (holySiteBuildingsOption != Configuration::HOLYSITEBUILDINGS::None)
	{
		std::vector<HolySiteClaim> candidates;
		for (const auto& barony: titleManager.getTitles() | std::views::values)
		{
			if (!barony || barony->getLevel() != CK3::LEVEL::BARONY || !barony->getProvince())
				continue;
			std::vector<mappers::HolySiteBuilding> rules;
			const auto& province = barony->getProvince();
			const auto take = [&](const std::string& ck3Building) {
				const auto& rule = holySiteMapper.getBuilding(ck3Building);
				if (rule && (!rule->everywhere || holySiteBuildingsOption == Configuration::HOLYSITEBUILDINGS::AllTemples))
					rules.emplace_back(*rule);
			};
			for (const auto& ck3Building: province->getBuildings())
				take(ck3Building);
			for (const auto& ck3Building: province->getSpecialBuildings())
				take(ck3Building);
			if (rules.empty())
				continue;
			buildingsFound += static_cast<int>(rules.size());

			const auto& county = barony->getDJLiege();
			if (!county || !county->getCountyDetail() || !county->getCountyDetail()->getRite() || !county->getCountyDetail()->getRite()->getFaith())
				continue;
			const auto& religionItr = faithReligions.find(county->getCountyDetail()->getRite()->getFaith()->getID());
			if (religionItr == faithReligions.end())
				continue;
			const auto& religion = religionItr->second;
			const auto& group = religions.contains(religion) ? religions.at(religion).group : std::string();

			std::vector<std::string> locationCandidates;
			for (const auto provinceID: barony->getProvinceIDs())
				for (const auto& candidate: provinceMapper.getEU5Locations(provinceID))
					locationCandidates.emplace_back(candidate);
			const auto& baronyLocation = pickLocation(barony->getName(), locationCandidates, ranks, developments);

			for (const auto& rule: rules)
			{
				// As for holy sites, holy_sites.txt may know better where a building is (the Lateran is Rome's).
				const auto& location = holySiteMapper.getLocation(rule.ck3Building) ? holySiteMapper.getLocation(rule.ck3Building) : baronyLocation;
				if (!location)
					continue;
				if (!rule.groups.empty() && !rule.groups.contains(group))
				{
					Log(LogLevel::Debug) << rule.ck3Building << " in " << *location << " is no holy site of " << religion << ".";
					++unfitting;
					continue;
				}
				candidates.emplace_back(HolySiteClaim{{}, rule.ck3Building, *location, religion, false, rule.importance, rule.eu5Type});
			}
		}
		buildingClaims = pickBuildingClaims(candidates, claims);
		assignTypes(buildingClaims, holySiteMapper, religions);
		for (const auto& claim: buildingClaims)
		{
			if (localizations.contains(claim.siteKey))
				continue;
			std::map<std::string, std::string> names;
			if (const auto& rule = holySiteMapper.getBuilding(claim.ck3Site); rule && rule->named)
			{
				if (const auto& ck3Names = localizationLoader.getLocalizedNames(claim.ck3Site); ck3Names)
					names = *ck3Names;
				else if (const auto& typeNames = localizationLoader.getLocalizedNames("building_type_" + claim.ck3Site); typeNames)
					names = *typeNames;
			}
			if (names.empty())
				names = fillNames(holySiteMapper.getBuildingName(claim.type), claim.location);
			localizations[claim.siteKey] = names;
		}
	}

	// What EU5 keeps of its own, and which of CK3's it has already.
	std::vector<VanillaHolySite> keptVanilla;
	std::set<std::string> claimedReligions;
	for (const auto& claim: claims)
		claimedReligions.insert(claim.religion);
	if (holySitesOption == Configuration::HOLYSITES::Replace)
		vanillaFiles = replaceVanilla(vanillaHolySites.getHolySites(), claimedReligions, holySiteMapper.keepsGods());
	for (const auto& [fileName, sites]: vanillaHolySites.getHolySites())
	{
		const auto& changedItr = vanillaFiles.find(fileName);
		const auto& kept = changedItr != vanillaFiles.end() ? changedItr->second : sites;
		keptVanilla.insert(keptVanilla.end(), kept.begin(), kept.end());
	}
	const auto& newClaims = dropKnown(claims, keptVanilla);
	const auto& newBuildingClaims = dropKnown(buildingClaims, keptVanilla);

	holySites = buildSites(newClaims);
	const auto siteCount = holySites.size();
	const auto& buildingSites = buildSites(newBuildingClaims);
	holySites.insert(holySites.end(), buildingSites.begin(), buildingSites.end());
	auto cities = 0;
	if (holySiteCitiesOption != Configuration::HOLYSITECITIES::None)
	{
		const auto& citySites = buildCities(claims, ranks, developments, holySiteMapper, holySiteCitiesOption, keptVanilla);
		for (const auto& city: citySites)
		{
			localizations[city.key] = fillNames(holySiteMapper.getCityNames(), city.location);
			const auto& developmentItr = developments.find(city.location);
			Log(LogLevel::Debug) << city.location << " (development " << (developmentItr != developments.end() ? developmentItr->second : 0.0)
										<< ") is a holy city, importance " << city.importance << ", of " << city.religions.size() << " religions.";
		}
		cities = static_cast<int>(citySites.size());
		holySites.insert(holySites.end(), citySites.begin(), citySites.end());
	}
	// Each definition is called what its CK3 site is (a site split into several definitions names them all alike), and only what we
	// write needs a name.
	std::map<std::string, std::map<std::string, std::string>> definitionNames;
	for (const auto& site: holySites)
	{
		const auto& namesItr = localizations.find(site.siteKey.empty() ? site.key : site.siteKey);
		if (namesItr != localizations.end())
			definitionNames[site.key] = namesItr->second;
	}
	localizations = definitionNames;

	std::set<std::string> convertedSites;
	for (const auto& claim: newClaims)
		convertedSites.insert(claim.siteKey);
	Log(LogLevel::Info) << "<> " << convertedSites.size() << " CK3 holy sites became " << siteCount << " EU5 holy sites, for "
							  << claimedReligions.size() << " religions; " << claims.size() - newClaims.size()
							  << " religions' holy sites EU5 has already. " << cities << " holy cities. " << unplaced << " left behind without a location.";
	if (holySiteBuildingsOption != Configuration::HOLYSITEBUILDINGS::None)
		Log(LogLevel::Info) << "<> " << buildingsFound << " CK3 buildings could make lesser holy sites: " << buildingSites.size() << " made; " << unfitting
								  << " stand in a county of a faith they don't fit; the rest share a location with a holy site of their religion or a more "
									  "important building.";
	if (holySitesOption == Configuration::HOLYSITES::Replace)
		Log(LogLevel::Info) << "<> " << vanillaFiles.size() << " of EU5's holy site files lose the religions CK3 gave holy sites to.";
}

void EU5::HolySiteManager::assignTypes(std::vector<HolySiteClaim>& claims,
	 const mappers::HolySiteMapper& holySiteMapper,
	 const std::map<std::string, HolySiteReligion>& religions)
{
	std::map<std::string, std::map<std::string, std::string>> siteTypes; // site -> religion -> type
	for (const auto& claim: claims)
	{
		HolySiteReligion religion;
		if (const auto& religionItr = religions.find(claim.religion); religionItr != religions.end())
			religion = religionItr->second;
		siteTypes[claim.siteKey][claim.religion] =
			 claim.type.empty() ? holySiteMapper.getType(claim.ck3Site, claim.religion, religion.lookalike, religion.group) : claim.type;
	}
	for (auto& types: siteTypes | std::views::values)
		holySiteMapper.applySharedTypes(types);
	for (auto& claim: claims)
		claim.type = siteTypes.at(claim.siteKey).at(claim.religion);
}

std::vector<EU5::HolySiteClaim> EU5::HolySiteManager::dropKnown(const std::vector<HolySiteClaim>& claims, const std::vector<VanillaHolySite>& vanillaSites)
{
	std::vector<HolySiteClaim> newClaims;
	for (const auto& claim: claims)
		if (!vanillaHas(vanillaSites, claim.location, claim.religion))
			newClaims.emplace_back(claim);
	return newClaims;
}

std::vector<EU5::HolySiteClaim> EU5::HolySiteManager::pickBuildingClaims(const std::vector<HolySiteClaim>& buildingClaims,
	 const std::vector<HolySiteClaim>& siteClaims)
{
	std::set<std::pair<std::string, std::string>> covered; // location, religion
	for (const auto& claim: siteClaims)
		covered.emplace(claim.location, claim.religion);

	std::vector<HolySiteClaim> picked;
	std::map<std::pair<std::string, std::string>, size_t> pickedAt;
	for (const auto& claim: buildingClaims)
	{
		const auto place = std::make_pair(claim.location, claim.religion);
		if (covered.contains(place))
			continue;
		auto building = claim;
		building.siteKey = "ck3_" + claim.ck3Site + "_" + claim.location;
		if (const auto& pickedItr = pickedAt.find(place); pickedItr == pickedAt.end())
		{
			pickedAt.emplace(place, picked.size());
			picked.emplace_back(building);
		}
		else if (building.importance > picked[pickedItr->second].importance)
			picked[pickedItr->second] = building;
	}
	return picked;
}

std::vector<EU5::HolySite> EU5::HolySiteManager::buildSites(const std::vector<HolySiteClaim>& claims)
{
	// site -> (type, importance) -> religions, in the order the sites come
	std::vector<std::string> siteOrder;
	std::map<std::string, std::map<std::pair<std::string, int>, std::set<std::string>>> groups;
	std::map<std::string, std::string> siteLocations;
	for (const auto& claim: claims)
	{
		if (!groups.contains(claim.siteKey))
			siteOrder.emplace_back(claim.siteKey);
		groups[claim.siteKey][{claim.type, claim.importance}].insert(claim.religion);
		siteLocations[claim.siteKey] = claim.location;
	}

	std::vector<HolySite> sites;
	for (const auto& siteKey: siteOrder)
	{
		const auto& siteGroups = groups.at(siteKey);
		std::map<std::string, int> typeCounts;
		for (const auto& type: siteGroups | std::views::keys | std::views::keys)
			++typeCounts[type];
		for (const auto& [typeAndImportance, religions]: siteGroups)
		{
			const auto& [type, importance] = typeAndImportance;
			auto key = siteKey;
			if (siteGroups.size() > 1)
				key += "_" + type;
			if (typeCounts.at(type) > 1)
				key += "_" + std::to_string(importance);
			sites.emplace_back(HolySite{key, siteLocations.at(siteKey), type, importance, {religions.begin(), religions.end()}, siteKey});
		}
	}
	return sites;
}

std::vector<EU5::HolySite> EU5::HolySiteManager::buildCities(const std::vector<HolySiteClaim>& claims,
	 const std::map<std::string, std::string>& ranks,
	 const std::map<std::string, double>& developments,
	 const mappers::HolySiteMapper& holySiteMapper,
	 const Configuration::HOLYSITECITIES holySiteCitiesOption,
	 const std::vector<VanillaHolySite>& vanillaSites)
{
	if (holySiteCitiesOption == Configuration::HOLYSITECITIES::None)
		return {};

	std::vector<std::string> locationOrder;
	std::map<std::string, std::map<std::string, int>> cityReligions; // location -> religion -> importance
	std::set<std::pair<std::string, std::string>> alreadyCities;		  // location, religion: its holy site there is a city
	for (const auto& claim: claims)
		if (claim.type == "city")
			alreadyCities.emplace(claim.location, claim.religion);

	for (const auto& claim: claims)
	{
		const auto& rankItr = ranks.find(claim.location);
		if (rankItr == ranks.end() || !holySiteMapper.getCityRanks().contains(rankItr->second))
			continue;
		const auto& developmentItr = developments.find(claim.location);
		const auto development = developmentItr != developments.end() ? developmentItr->second : 0.0;
		const auto qualifies = claim.eminent ? development >= holySiteMapper.getEminentCityDevelopment()
														 : holySiteCitiesOption == Configuration::HOLYSITECITIES::EminentAndDeveloped &&
																 development >= holySiteMapper.getHolySiteCityDevelopment();
		if (!qualifies || alreadyCities.contains({claim.location, claim.religion}) || vanillaHas(vanillaSites, claim.location, claim.religion, "city"))
			continue;
		if (!cityReligions.contains(claim.location))
			locationOrder.emplace_back(claim.location);
		auto& importance = cityReligions[claim.location][claim.religion];
		importance = std::max(importance, claim.importance);
	}

	std::vector<HolySite> cities;
	for (const auto& location: locationOrder)
	{
		std::map<int, std::set<std::string>> byImportance;
		for (const auto& [religion, importance]: cityReligions.at(location))
			byImportance[importance].insert(religion);
		for (const auto& [importance, religions]: byImportance | std::views::reverse)
		{
			auto key = "ck3_holy_city_" + location;
			if (byImportance.size() > 1)
				key += "_" + std::to_string(importance);
			cities.emplace_back(HolySite{key, location, "city", importance, {religions.begin(), religions.end()}, {}});
		}
	}
	return cities;
}

std::map<std::string, std::vector<EU5::VanillaHolySite>> EU5::HolySiteManager::replaceVanilla(
	 const std::map<std::string, std::vector<VanillaHolySite>>& vanillaFiles,
	 const std::set<std::string>& replacedReligions,
	 const bool keepGods)
{
	std::map<std::string, std::vector<VanillaHolySite>> changedFiles;
	for (const auto& [fileName, sites]: vanillaFiles)
	{
		std::vector<VanillaHolySite> kept;
		auto changed = false;
		for (auto site: sites)
		{
			if (keepGods && site.hasGod)
			{
				kept.emplace_back(site);
				continue;
			}
			const auto before = site.religions.size();
			std::erase_if(site.religions, [&replacedReligions](const std::string& religion) {
				return replacedReligions.contains(religion);
			});
			if (site.religions.size() == before)
			{
				kept.emplace_back(site);
				continue;
			}
			changed = true;
			if (site.religions.empty())
				continue;
			std::string religionList = "{";
			for (const auto& religion: site.religions)
				religionList += " " + religion;
			religionList += " }";
			site.block.setValue("religions", religionList);
			kept.emplace_back(site);
		}
		if (changed)
			changedFiles.emplace(fileName, kept);
	}
	return changedFiles;
}

std::optional<std::string> EU5::HolySiteManager::pickLocation(const std::string& barony,
	 const std::vector<std::string>& candidates,
	 const std::map<std::string, std::string>& ranks,
	 const std::map<std::string, double>& developments)
{
	if (candidates.empty())
		return std::nullopt;
	const auto ownName = barony.starts_with("b_") ? barony.substr(2) : barony;
	if (std::ranges::find(candidates, ownName) != candidates.end())
		return ownName;

	const auto weigh = [&ranks, &developments](const std::string& location) {
		const auto& rankItr = ranks.find(location);
		const auto& developmentItr = developments.find(location);
		return std::make_pair(rankItr != ranks.end() ? rankOrder(rankItr->second) : -1, developmentItr != developments.end() ? developmentItr->second : 0.0);
	};
	auto best = candidates.front();
	for (const auto& candidate: candidates)
		if (weigh(candidate) > weigh(best))
			best = candidate;
	return best;
}
