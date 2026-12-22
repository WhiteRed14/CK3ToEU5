#include "LocationManager.h"
#include "CommonFunctions.h"
#include "CountryManager/CountryManager.h"
#include "CountryManager/EU5Country.h"
#include "CountyManager/CountyDetail.h"
#include "CultureManager/CK3Culture.h"
#include "Log.h"
#include "ProvinceManager/CK3Province.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Rite.h"
#include "TitleManager/Title.h"
#include <algorithm>
#include <numeric>
#include <ranges>
#include <tuple>
#include <utility>

void EU5::LocationManager::assignLocations(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const mappers::ProvinceMapper& provinceMapper,
	 const RegionManager& regionManager,
	 const DefaultMapParser& defaultMap)
{
	Log(LogLevel::Info) << "-> Laying CK3's baronies over EU5's locations.";

	std::map<std::string, std::map<std::string, int>> realmVotes;																// location -> tag -> baronies
	std::map<std::string, std::map<std::string, std::map<std::string, int>>> countyVotes;								// location -> tag -> county -> baronies
	std::map<std::string, std::map<std::string, std::vector<std::shared_ptr<CK3::Province>>>> provincesByRealm; // location -> tag -> baronies
	std::map<std::string, std::shared_ptr<CK3::Title>> counties;
	auto unmappedProvinces = 0;

	// Fork (plan 9, republics_theocracies 3-4): a barony that is a realm of its own (a free city or bishopric) votes for itself, and
	// its county's holder no longer counts it. Its county is still the location's source county (culture, prosperity, HRE land).
	std::map<std::string, std::string> baronyRealms; // barony title -> tag
	for (const auto& [tag, country]: countries)
		if (const auto& title = country->getSourceTitle(); title && CountryManager::isBaronyRealm(*title))
			baronyRealms.emplace(title->getName(), tag);

	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title)
			continue;
		// A barony realm's only "county" is the one its barony lies in, and of that only its own barony votes.
		auto ownedCounties = title->getOwnedDFCounties();
		const auto baronyRealm = CountryManager::isBaronyRealm(*title);
		if (baronyRealm && title->getDJLiege())
			ownedCounties = {{title->getDJLiege()->getName(), title->getDJLiege()}};
		for (const auto& [countyName, county]: ownedCounties)
		{
			if (!county)
				continue;
			counties.emplace(countyName, county);
			for (const auto& barony: county->getDJVassals() | std::views::values)
			{
				if (!barony || !barony->getProvince())
					continue;
				if (baronyRealm ? barony->getName() != title->getName() : baronyRealms.contains(barony->getName()))
					continue;
				const auto& province = barony->getProvince();
				const auto& eu5Locations = provinceMapper.getEU5Locations(province->getID());
				if (eu5Locations.empty())
					++unmappedProvinces;
				for (const auto& location: eu5Locations)
				{
					if (!regionManager.locationIsValid(location) || defaultMap.isSea(location) || defaultMap.isLake(location) || defaultMap.isImpassable(location) ||
						 defaultMap.isNonOwnable(location))
						continue;
					++realmVotes[location][tag];
					++countyVotes[location][tag][countyName];
					provincesByRealm[location][tag].emplace_back(province);
				}
			}
		}
	}

	for (const auto& [locationName, votes]: realmVotes)
	{
		const auto& winner = pickWinner(votes);
		if (!winner)
			continue;
		const auto location = std::make_shared<Location>(locationName);
		location->setOwner(*winner);
		std::vector<long long> provinceIDs;
		for (const auto& province: provincesByRealm.at(locationName).at(*winner))
			provinceIDs.emplace_back(province->getID());
		location->setSourceProvinces(provinceIDs);
		locations.emplace(locationName, location);
		sourceProvinces.emplace(locationName, provincesByRealm.at(locationName).at(*winner));
		if (const auto& county = pickWinner(countyVotes.at(locationName).at(*winner)))
			sourceCounties.emplace(locationName, counties.at(*county));
		countries.at(*winner)->addLocation(locationName);
	}

	if (unmappedProvinces > 0)
		Log(LogLevel::Warning) << unmappedProvinces << " held CK3 baronies have no EU5 location in province_mappings.txt.";
	Log(LogLevel::Info) << "<> " << locations.size() << " EU5 locations now belong to CK3's realms.";
}

void EU5::LocationManager::assignDeJureCores(const std::map<std::string, std::shared_ptr<Country>>& countries) const
{
	std::map<std::string, HeldLocation> heldLocations;
	for (const auto& [locationName, county]: sourceCounties)
		if (county && !uncolonized.contains(locationName)) // fork (plan 8): nobody holds uncolonized land, so nobody claims it back
			heldLocations.emplace(locationName, HeldLocation{county->getName(), locations.at(locationName)->getOwner()});

	auto cores = 0;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || country->isVanilla())
			continue;
		const auto& deJureCores = pickDeJureCores(tag, title->getOwnedDJCounties(), heldLocations);
		cores += static_cast<int>(deJureCores.size());
		country->setDeJureCores(deJureCores);
	}
	Log(LogLevel::Info) << "<> " << cores << " cores on de jure land held by others.";
}

std::set<std::string> EU5::LocationManager::pickDeJureCores(const std::string& tag,
	 const std::map<std::string, std::shared_ptr<CK3::Title>>& deJureCounties,
	 const std::map<std::string, HeldLocation>& heldLocations)
{
	std::set<std::string> cores;
	for (const auto& [locationName, held]: heldLocations)
		if (held.owner != tag && deJureCounties.contains(held.county))
			cores.emplace(locationName);
	return cores;
}

std::optional<std::string> EU5::LocationManager::pickWinner(const std::map<std::string, int>& votes)
{
	std::optional<std::string> winner;
	auto best = 0;
	for (const auto& [candidate, count]: votes) // map order: alphabetical, so the first of the tied stays.
		if (count > best)
		{
			winner = candidate;
			best = count;
		}
	return winner;
}

std::set<std::string> EU5::LocationManager::getLocationNames() const
{
	const auto& names = locations | std::views::keys;
	return {names.begin(), names.end()};
}

std::shared_ptr<CK3::Title> EU5::LocationManager::getSourceCounty(const std::string& location) const
{
	if (const auto& countyItr = sourceCounties.find(location); countyItr != sourceCounties.end())
		return countyItr->second;
	return nullptr;
}

int EU5::LocationManager::getProsperity(const std::string& location) const
{
	if (const auto& county = getSourceCounty(location); county && county->getCountyDetail())
		return std::clamp(county->getCountyDetail()->getProsperity(), 0, 100);
	return 0;
}

std::set<std::string> EU5::LocationManager::getGeography(const std::string& location, const RegionManager& regionManager)
{
	std::set<std::string> geography{location};
	for (const auto& parent: {regionManager.getParentProvinceName(location),
				regionManager.getParentAreaName(location),
				regionManager.getParentRegionName(location),
				regionManager.getParentSuperRegionName(location),
				regionManager.getParentContinentName(location)})
		if (parent)
			geography.emplace(*parent);
	return geography;
}

std::vector<EU5::Pop> EU5::LocationManager::convertPops(const VanillaBlock& vanillaPops, const std::string& culture, const std::string& religion)
{
	std::vector<Pop> pops;
	for (const auto& [key, raw]: vanillaPops.getItems())
	{
		if (key != "define_pop")
			continue;
		std::stringstream popStream(raw);
		const VanillaBlock popBlock(popStream);
		Pop pop;
		pop.type = popBlock.getValue("type").value_or("");
		pop.culture = culture.empty() ? popBlock.getValue("culture").value_or("") : culture;
		pop.religion = religion.empty() ? popBlock.getValue("religion").value_or("") : religion;
		try
		{
			pop.size = std::stod(popBlock.getValue("size").value_or("0"));
		}
		catch (...)
		{
			Log(LogLevel::Warning) << "A vanilla pop has a size of " << popBlock.getValue("size").value_or("") << ". Skipping it.";
			continue;
		}
		if (pop.type.empty() || pop.culture.empty() || pop.religion.empty() || pop.size <= 0.0)
			continue;

		// Vanilla splits a town by culture: 0.9 swedish burghers, 0.7 holsatian ones. In one culture that is one pop.
		const auto& sameItr = std::ranges::find_if(pops, [&pop](const Pop& existing) {
			return existing.type == pop.type && existing.culture == pop.culture && existing.religion == pop.religion;
		});
		if (sameItr != pops.end())
			sameItr->size += pop.size;
		else
			pops.emplace_back(pop);
	}
	return pops;
}

void EU5::LocationManager::importPops(const std::map<std::string, VanillaBlock>& vanillaPops,
	 CultureManager& cultureManager,
	 const RegionManager& regionManager,
	 const bool keepVanillaPeoples)
{
	Log(LogLevel::Info) << "-> Moving CK3's peoples in.";
	auto empty = 0;

	for (const auto& [name, location]: locations)
	{
		const auto& vanillaItr = vanillaPops.find(name);
		if (vanillaItr == vanillaPops.end())
		{
			++empty; // Vanilla left it empty; so do we.
			continue;
		}

		// Whatever we can't tell, vanilla's people keep.
		std::string religion;
		std::string culture;
		if (const auto& county = getSourceCounty(name); !keepVanillaPeoples && county && county->getCountyDetail())
		{
			const auto& detail = county->getCountyDetail();
			if (const auto& rite = detail->getRite(); rite && rite->getFaith())
				religion = cultureManager.matchReligion(*rite->getFaith()).value_or("");
			if (const auto& ck3Culture = detail->getCulture())
			{
				culture = cultureManager.matchCulture(*ck3Culture, religion, getGeography(name, regionManager), location->getOwner()).value_or("");
				if (!culture.empty())
					location->setSourceCulture(ck3Culture->getID());
			}
		}
		location->setPops(convertPops(vanillaItr->second, culture, religion));
	}
	Log(LogLevel::Info) << "<> " << locations.size() - empty << " locations peopled, " << empty << " left as empty as vanilla had them.";
}

int EU5::LocationManager::getRankOrder(const std::optional<std::string>& rank)
{
	if (rank == "town")
		return 1;
	if (rank == "city" || rank == "megalopolis")
		return 2;
	return 0;
}

std::map<std::string, std::string> EU5::LocationManager::allotRanks(std::vector<TownCandidate> candidates, int cities, int towns)
{
	// Capitals first: a realm is ruled from somewhere, and that somewhere counts against the quota like any other town. Then the
	// biggest, the most prosperous, the most built up.
	std::ranges::sort(candidates, [](const TownCandidate& lhs, const TownCandidate& rhs) {
		return std::tie(rhs.capital, rhs.wantedRank, rhs.prosperity, rhs.buildings, lhs.location) <
				 std::tie(lhs.capital, lhs.wantedRank, lhs.prosperity, lhs.buildings, rhs.location);
	});

	std::map<std::string, std::string> ranks;
	for (const auto& candidate: candidates)
	{
		if (candidate.wantedRank >= 2 && cities > 0)
		{
			ranks.emplace(candidate.location, "city");
			--cities;
		}
		else if ((candidate.wantedRank >= 1 && towns > 0) || candidate.capital)
		{
			ranks.emplace(candidate.location, "town");
			--towns; // More capitals than towns would leave the quota below zero: then only capitals are towns.
		}
	}
	return ranks;
}

std::map<std::string, std::string> EU5::LocationManager::allotRanksByDevelopment(std::vector<TownCandidate> candidates, int cities, int towns)
{
	// The cities go to the most developed who may be one. Then the towns: capitals first, as a realm is ruled from somewhere, then the
	// most developed of the rest, would-be cities past the quota among them on an equal footing.
	std::ranges::sort(candidates, [](const TownCandidate& lhs, const TownCandidate& rhs) {
		return std::tie(rhs.development, lhs.location) < std::tie(lhs.development, rhs.location);
	});
	std::map<std::string, std::string> ranks;
	for (const auto& candidate: candidates)
		if (candidate.wantedRank >= 2 && cities > 0)
		{
			ranks.emplace(candidate.location, "city");
			--cities;
		}

	std::ranges::stable_sort(candidates, [](const TownCandidate& lhs, const TownCandidate& rhs) {
		return lhs.capital && !rhs.capital;
	});
	for (const auto& candidate: candidates)
	{
		if (ranks.contains(candidate.location))
			continue;
		if ((candidate.wantedRank >= 1 && towns > 0) || candidate.capital)
		{
			ranks.emplace(candidate.location, "town");
			--towns; // More capitals than towns would leave the quota below zero: then only capitals are towns.
		}
	}
	return ranks;
}

void EU5::LocationManager::importTowns(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
	 const mappers::LocationRankMapper& locationRankMapper,
	 const mappers::DevWeightsMapper& devWeightsMapper,
	 const std::set<std::string>& capitals,
	 const Configuration::TOWNRANKS townRanks)
{
	Log(LogLevel::Info) << "-> Raising towns where CK3 built them.";

	// CK3 says where the towns are, vanilla says how many there may be. CK3 builds everywhere; EU5 keeps towns rare, and its
	// economy counts on that.
	auto vanillaCities = 0;
	auto vanillaTowns = 0;
	std::vector<TownCandidate> candidates;
	for (const auto& name: locations | std::views::keys)
	{
		if (const auto& setupItr = vanillaLocationSetups.find(name); setupItr != vanillaLocationSetups.end())
		{
			const auto vanillaRank = getRankOrder(setupItr->second.getValue("rank"));
			vanillaCities += vanillaRank == 2;
			vanillaTowns += vanillaRank == 1;
		}
		// Fork (plan 8, uncolonize): land nobody owns stays countryside. It still counted toward vanilla's quota above, so the
		// owned land shares out the same number of towns and cities.
		if (uncolonized.contains(name))
			continue;

		TownCandidate candidate{name, 0, 0, capitals.contains(name), getProsperity(name)};
		for (const auto& province: sourceProvinces.at(name))
		{
			const auto buildings = province->countBuildings();
			candidate.wantedRank = std::max(candidate.wantedRank,
				 getRankOrder(locationRankMapper.getEU5LocationRank(province->getHoldingType(), buildings, candidate.capital, candidate.prosperity)));
			candidate.buildings = std::max(candidate.buildings, buildings);
		}
		candidate.development = weighDevelopment(name, devWeightsMapper);
		if (const auto& threshold = thresholdDevelopments.find(name); threshold != thresholdDevelopments.end()) // fork: development_thresholds = 2
			candidate.development = threshold->second;
		if (townRanks == Configuration::TOWNRANKS::Development)
			candidate.wantedRank = 2; // Anyone may be a city; development alone decides.
		candidates.emplace_back(candidate);
	}

	const auto& ranks = townRanks == Configuration::TOWNRANKS::Rules ? allotRanks(candidates, vanillaCities, vanillaTowns)
																							: allotRanksByDevelopment(candidates, vanillaCities, vanillaTowns);
	for (const auto& [name, rank]: ranks)
	{
		const auto& location = locations.at(name);
		location->setRank(rank);
		// Vanilla's look for the place, if vanilla thought it as big as we do. A paris_city town setup on a CK3 village would be odd.
		if (const auto& setupItr = vanillaLocationSetups.find(name); setupItr != vanillaLocationSetups.end() && setupItr->second.getValue("rank") == rank)
			if (const auto& townSetup = setupItr->second.getValue("town_setup"))
				location->setTownSetup(*townSetup);
	}
	Log(LogLevel::Info) << "<> " << ranks.size() << " towns and cities, where vanilla had " << vanillaTowns << " towns and " << vanillaCities << " cities.";
}

std::vector<std::string> EU5::LocationManager::pickMegalopolises(std::vector<MegalopolisCandidate> candidates,
	 const Configuration::MEGALOPOLIS megalopolises,
	 const mappers::MegalopolisMapper& megalopolisMapper)
{
	using enum Configuration::MEGALOPOLIS;
	// The most developed first; ties alphabetically, so that two runs agree.
	std::ranges::sort(candidates, [](const MegalopolisCandidate& lhs, const MegalopolisCandidate& rhs) {
		return std::tie(rhs.development, lhs.location) < std::tie(lhs.development, rhs.location);
	});
	const auto vanillaCount = std::ranges::count_if(candidates, &MegalopolisCandidate::vanillaMegalopolis);
	const auto cityCapital = [](const MegalopolisCandidate& candidate) {
		return candidate.rank == "city" && candidate.independentCapital;
	};

	std::vector<std::string> picked;
	for (const auto& candidate: candidates)
	{
		switch (megalopolises)
		{
			case None:
				break;
			case VanillaCapitals:
				if (candidate.vanillaMegalopolis && cityCapital(candidate))
					picked.emplace_back(candidate.location);
				break;
			case VanillaAlways:
				if (candidate.vanillaMegalopolis)
					picked.emplace_back(candidate.location);
				break;
			case MostDeveloped:
				if (cityCapital(candidate) && std::cmp_less(picked.size(), vanillaCount))
					picked.emplace_back(candidate.location);
				break;
			case Thresholds:
				if (cityCapital(candidate) && candidate.development >= megalopolisMapper.getMinDevelopment() &&
					 candidate.countryLocations >= megalopolisMapper.getMinLocations() && std::cmp_less(picked.size(), megalopolisMapper.getMaxCount()))
					picked.emplace_back(candidate.location);
				break;
			case ImperialSeats:
				if (cityCapital(candidate) && candidate.empireCapital)
					picked.emplace_back(candidate.location);
				break;
		}
	}
	std::ranges::sort(picked);
	return picked;
}

void EU5::LocationManager::raiseMegalopolises(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
	 const std::map<std::string, CapitalSeat>& capitals,
	 const mappers::DevWeightsMapper& devWeightsMapper,
	 const Configuration::MEGALOPOLIS megalopolises,
	 const mappers::MegalopolisMapper& megalopolisMapper)
{
	if (megalopolises == Configuration::MEGALOPOLIS::None)
		return;
	Log(LogLevel::Info) << "-> Raising megalopolises.";
	std::vector<MegalopolisCandidate> candidates;
	for (const auto& [name, location]: locations)
	{
		MegalopolisCandidate candidate;
		candidate.location = name;
		candidate.rank = location->getRank();
		const auto& setup = vanillaLocationSetups.find(name);
		candidate.vanillaMegalopolis = setup != vanillaLocationSetups.end() && setup->second.getValue("rank") == "megalopolis";
		if (const auto& seat = capitals.find(name); seat != capitals.end())
		{
			candidate.independentCapital = seat->second.independent;
			candidate.empireCapital = seat->second.rank == "rank_empire";
			candidate.countryLocations = seat->second.locations;
		}
		// The same value importTowns ranked by: CK3's weighed development, or development_thresholds' written one.
		const auto& threshold = thresholdDevelopments.find(name);
		candidate.development = threshold != thresholdDevelopments.end() ? threshold->second : weighDevelopment(name, devWeightsMapper);
		candidates.emplace_back(candidate);
	}

	std::string raised;
	for (const auto& name: pickMegalopolises(candidates, megalopolises, megalopolisMapper))
	{
		const auto& location = locations.at(name);
		const auto wasRank = location->getRank().empty() ? std::string("village") : location->getRank();
		location->setRank("megalopolis");
		// Vanilla's megalopolis keeps vanilla's look; another keeps what importTowns gave it (vanilla's city setup, if any), and an
		// empty one is filled by fillEmptyTowns from the nearest vanilla town.
		if (const auto& setup = vanillaLocationSetups.find(name); setup != vanillaLocationSetups.end() && setup->second.getValue("rank") == "megalopolis")
			if (const auto& townSetup = setup->second.getValue("town_setup"))
				location->setTownSetup(*townSetup);
		Log(LogLevel::Debug) << name << " (" << wasRank << ") becomes a megalopolis.";
		raised += " " + name;
	}
	Log(LogLevel::Info) << "<> Megalopolises:" << (raised.empty() ? " none" : raised) << ".";
}

std::string EU5::LocationManager::rankName(const std::string& rank)
{
	return rank.empty() || rank == "rural_settlement" ? "village" : rank;
}

int EU5::LocationManager::fillEmptyLocations(const RegionManager& regionManager, const double share)
{
	// Each peopled location's pops (converted or not: a neighbour across a border is as good a model), by its province and area.
	std::map<std::string, std::vector<const std::vector<Pop>*>> peopled; // province or area -> pops of its peopled locations
	for (const auto& [name, location]: locations)
		if (!location->getPops().empty())
			for (const auto& parent: {regionManager.getParentProvinceName(name), regionManager.getParentAreaName(name)})
				if (parent)
					peopled[*parent].emplace_back(&location->getPops());

	auto filled = 0;
	for (const auto& [name, location]: locations)
	{
		if (!location->getPops().empty() || sourceProvinces.at(name).empty())
			continue;
		// The nearest group with people: its province, else its area.
		const std::vector<const std::vector<Pop>*>* models = nullptr;
		for (const auto& parent: {regionManager.getParentProvinceName(name), regionManager.getParentAreaName(name)})
			if (parent && peopled.contains(*parent))
			{
				models = &peopled.at(*parent);
				break;
			}
		if (!models)
			continue;
		// Their mean, pop by pop (same type, culture and religion add up), times share.
		std::vector<Pop> pops;
		for (const auto* modelPops: *models)
			for (const auto& pop: *modelPops)
			{
				const auto& same = std::ranges::find_if(pops, [&pop](const Pop& existing) {
					return existing.type == pop.type && existing.culture == pop.culture && existing.religion == pop.religion;
				});
				if (same != pops.end())
					same->size += pop.size;
				else
					pops.emplace_back(pop);
			}
		for (auto& pop: pops)
			pop.size *= share / static_cast<double>(models->size());
		std::erase_if(pops, [](const Pop& pop) {
			return pop.size < 0.001;
		});
		if (pops.empty())
			continue;
		location->setPops(pops);
		++filled;
	}
	return filled;
}

std::map<std::string, double> EU5::LocationManager::getPopSizes() const
{
	std::map<std::string, double> sizes;
	for (const auto& [name, location]: locations)
	{
		double size = 0.0;
		for (const auto& pop: location->getPops())
			size += pop.size;
		if (size > 0.0)
			sizes.emplace(name, size);
	}
	return sizes;
}

void EU5::LocationManager::resizePops(const std::map<std::string, double>& sizes)
{
	for (const auto& [name, size]: sizes)
	{
		const auto& location = locations.find(name);
		if (location == locations.end())
			continue;
		auto pops = location->second->getPops();
		double oldSize = 0.0;
		for (const auto& pop: pops)
			oldSize += pop.size;
		if (oldSize <= 0.0)
			continue;
		for (auto& pop: pops)
			pop.size *= size / oldSize;
		location->second->setPops(pops);
	}
}

std::vector<EU5::Pop> EU5::LocationManager::applyTypeMix(const std::vector<Pop>& pops, const std::map<std::string, double>& shares)
{
	// Each culture and religion's people, in the order they first appear.
	std::vector<std::pair<std::pair<std::string, std::string>, double>> groups;
	for (const auto& pop: pops)
	{
		const auto key = std::pair{pop.culture, pop.religion};
		if (const auto& group = std::ranges::find(groups, key, &std::pair<std::pair<std::string, std::string>, double>::first); group != groups.end())
			group->second += pop.size;
		else
			groups.emplace_back(key, pop.size);
	}
	std::vector<Pop> mixed;
	for (const auto& [cultureReligion, size]: groups)
		for (const auto& [type, share]: shares)
			if (size * share >= 0.001)
				mixed.emplace_back(Pop{type, size * share, cultureReligion.first, cultureReligion.second});
	return mixed;
}

int EU5::LocationManager::mixPopTypes(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
	 const std::map<std::string, VanillaBlock>& vanillaPops,
	 const RegionManager& regionManager)
{
	const auto vanillaRank = [&vanillaLocationSetups](const std::string& name) {
		const auto& setup = vanillaLocationSetups.find(name);
		return rankName(setup == vanillaLocationSetups.end() ? "" : setup->second.getValue("rank").value_or(""));
	};

	// Vanilla's people by rank and place: (rank, region / super-region / "world") -> type -> size.
	std::map<std::pair<std::string, std::string>, std::map<std::string, double>> typeSizes;
	for (const auto& [name, block]: vanillaPops)
	{
		const auto rank = vanillaRank(name);
		for (const auto& pop: convertPops(block, "", ""))
			for (const auto& place: {regionManager.getParentRegionName(name), regionManager.getParentSuperRegionName(name), std::optional<std::string>("world")})
				if (place)
					typeSizes[{rank, *place}][pop.type] += pop.size;
	}

	auto mixed = 0;
	for (const auto& [name, location]: locations)
	{
		const auto rank = rankName(location->getRank());
		if (location->getPops().empty() || rank == vanillaRank(name))
			continue; // vanilla's mix already fits its rank
		// The nearest place where vanilla has people of this rank.
		const std::map<std::string, double>* sizes = nullptr;
		for (const auto& place: {regionManager.getParentRegionName(name), regionManager.getParentSuperRegionName(name), std::optional<std::string>("world")})
			if (place && typeSizes.contains({rank, *place}))
			{
				sizes = &typeSizes.at({rank, *place});
				break;
			}
		if (!sizes)
			continue;
		double total = 0.0;
		for (const auto& size: *sizes | std::views::values)
			total += size;
		if (total <= 0.0)
			continue;
		std::map<std::string, double> shares;
		for (const auto& [type, size]: *sizes)
			shares.emplace(type, size / total);
		location->setPops(applyTypeMix(location->getPops(), shares));
		++mixed;
	}
	return mixed;
}

void EU5::LocationManager::importBuildings(const mappers::BuildingMapper& buildingMapper,
	 const BuildingTypeLoader& buildingTypes,
	 const LocationTemplateLoader& locationTemplates,
	 const DefaultMapParser& defaultMap)
{
	Log(LogLevel::Info) << "-> Rebuilding what CK3 built.";
	// Vanilla sets up a couple of buildings per town and nothing in the countryside. Every CK3 barony has half a dozen; brought over
	// whole, they would bankrupt every realm in upkeep. So: towns and cities only, and only what CK3 built the most of.
	constexpr size_t maxBuildings = 3;
	auto count = 0;
	auto misplaced = 0;
	for (const auto& [name, location]: locations)
	{
		if (location->getRank().empty() || location->getRank() == "rural_settlement")
			continue;
		auto built = tallyBuildings(sourceProvinces.at(name), buildingMapper);
		// A granary feeds villages; in a town EU5 won't have it, nor a quarry on the plains. Whatever can't stand here makes room for
		// what can.
		const LocationFacts facts{locationTemplates.getTraits(name).value_or(std::map<std::string, std::string>{}), defaultMap.isCoastal(name)};
		misplaced += static_cast<int>(std::erase_if(built, [&buildingTypes, &location, &facts](const auto& building) {
			return !buildingTypes.isAllowed(building.first, location->getRank()) || buildingTypes.isRuledOut(building.first, facts);
		}));
		for (const auto& building: pickBuildings(built, maxBuildings))
		{
			location->addBuilding(Building{building, 1});
			++count;
		}
	}
	Log(LogLevel::Info) << "<> " << count << " buildings stand. " << misplaced << " would not stand where CK3 had them.";
}

void EU5::LocationManager::fillEmptyTowns(const std::map<std::string, VanillaBlock>& vanillaLocationSetups,
	 const RegionManager& regionManager,
	 const DefaultMapParser& defaultMap)
{
	std::map<std::string, std::pair<std::string, std::string>> vanillaTowns;
	for (const auto& [name, setup]: vanillaLocationSetups)
		if (const auto &rank = setup.getValue("rank"), townSetup = setup.getValue("town_setup"); rank && townSetup)
			vanillaTowns.emplace(name, std::pair{*rank, *townSetup});

	auto filled = 0;
	auto empty = 0;
	for (const auto& [name, location]: locations)
	{
		if (location->getRank().empty() || location->getRank() == "rural_settlement" || !location->getTownSetup().empty() || !location->getBuildings().empty())
			continue;
		if (const auto& townSetup = pickTownSetup(name, location->getRank(), vanillaTowns, regionManager, defaultMap))
		{
			location->setTownSetup(*townSetup);
			++filled;
		}
		else
			++empty;
	}
	Log(LogLevel::Info) << "<> " << filled << " empty towns take the look of their neighbors.";
	if (empty > 0)
		Log(LogLevel::Warning) << empty << " towns have no buildings and no vanilla town anywhere near to look like. EU5 will complain.";
}

std::optional<int> EU5::LocationManager::getDistance(const std::string& location, const std::string& town, const RegionManager& regionManager)
{
	if (const auto& province = regionManager.getParentProvinceName(location); province && province == regionManager.getParentProvinceName(town))
		return 0;
	if (const auto& area = regionManager.getParentAreaName(location); area && area == regionManager.getParentAreaName(town))
		return 1;
	if (const auto& region = regionManager.getParentRegionName(location); region && region == regionManager.getParentRegionName(town))
		return 2;
	if (const auto& superRegion = regionManager.getParentSuperRegionName(location); superRegion && superRegion == regionManager.getParentSuperRegionName(town))
		return 3;
	return std::nullopt;
}

std::optional<std::string> EU5::LocationManager::pickTownSetup(const std::string& location,
	 const std::string& rank,
	 const std::map<std::string, std::pair<std::string, std::string>>& vanillaTowns,
	 const RegionManager& regionManager,
	 const DefaultMapParser& defaultMap)
{
	// A port's town setup has a wharf, which can't stand inland. These are the setups that some inland vanilla town has.
	std::set<std::string> inlandSetups;
	for (const auto& [town, rankAndSetup]: vanillaTowns)
		if (!defaultMap.isCoastal(town))
			inlandSetups.insert(rankAndSetup.second);

	// The vanilla towns around are sorted by how good a model they make, and the best sort decides. For an inland location a setup
	// fit for inland goes before a port's. Then a town of its rank goes before any other, then the nearer before the farther, and of
	// the towns of its rank equally near, those on the coast or inland like it before the rest.
	using Fit = std::tuple<bool, bool, int, bool>; // port's setup inland, other rank, distance, other coast: the lower, the better
	const auto coastal = defaultMap.isCoastal(location);
	std::map<Fit, std::map<std::string, int>> usedByFit; // fit -> town setup -> towns that have it
	for (const auto& [town, rankAndSetup]: vanillaTowns)
	{
		const auto& [townRank, townSetup] = rankAndSetup;
		const auto distance = getDistance(location, town, regionManager);
		if (!distance)
			continue;
		const auto portOnly = !coastal && !inlandSetups.contains(townSetup);
		const auto otherRank = townRank != rank;
		const auto otherCoast = !otherRank && defaultMap.isCoastal(town) != coastal;
		++usedByFit[Fit{portOnly, otherRank, *distance, otherCoast}][townSetup];
	}
	if (usedByFit.empty())
		return std::nullopt;

	// map order: the best fit comes first, and of its most used setups the alphabetically first.
	const auto& used = usedByFit.begin()->second;
	return std::ranges::max_element(used, [](const auto& lhs, const auto& rhs) {
		return lhs.second < rhs.second;
	})->first;
}

std::map<std::string, int> EU5::LocationManager::tallyBuildings(const std::vector<std::shared_ptr<CK3::Province>>& provinces,
	 const mappers::BuildingMapper& buildingMapper)
{
	// A university or Zanzibar's port has no level, and there's one of it in the world. It outranks any pile of farm levels.
	constexpr auto landmarkLevel = 1000;
	std::map<std::string, int> built;
	for (const auto& province: provinces)
	{
		if (!province)
			continue;
		for (const auto& ck3Building: province->getBuildings())
			if (const auto& eu5Building = buildingMapper.getEU5Building(ck3Building))
				built[*eu5Building] = std::max(built[*eu5Building], CK3::Province::getBuildingLevel(ck3Building));
		for (const auto& ck3Building: province->getSpecialBuildings())
			if (const auto& eu5Building = buildingMapper.getEU5Building(ck3Building))
				built[*eu5Building] = landmarkLevel;
	}
	return built;
}

std::vector<std::string> EU5::LocationManager::pickBuildings(const std::map<std::string, int>& built, const size_t maxBuildings)
{
	std::vector<std::pair<std::string, int>> sorted(built.begin(), built.end());
	std::ranges::stable_sort(sorted, [](const auto& lhs, const auto& rhs) {
		return lhs.second > rhs.second;
	});
	std::vector<std::string> picked;
	for (const auto& building: sorted | std::views::keys)
	{
		if (picked.size() >= maxBuildings)
			break;
		picked.emplace_back(building);
	}
	return picked;
}

double EU5::LocationManager::weighDevelopment(const std::string& location, const mappers::DevWeightsMapper& devWeightsMapper) const
{
	const auto& provinces = sourceProvinces.at(location);
	if (provinces.empty())
		return 0.0;
	if (devInputs.any())
	{
		// Fork (development_inputs): the same average and prosperity, with the ticked curves.
		double countyMean = 0.0;
		if (devInputs.emptyBaronies)
			if (const auto& county = sourceCounties.find(location); county != sourceCounties.end() && county->second)
				if (const auto& mean = countyHoldingMeans.find(county->second->getName()); mean != countyHoldingMeans.end())
					countyMean = mean->second;
		double sum = 0.0;
		for (const auto& province: provinces)
		{
			const auto barony = devWeightsMapper.getBaronyDevelopment(province->getProvinceSize(), province->countBuildings(), devInputs);
			if (!province->getHoldingType().empty())
				sum += barony;
			else if (devInputs.emptyBaronies) // farmland of a county with holdings: a share of what its holdings are worth, if more
				sum += std::max(barony - devWeightsMapper.getDevFromHolding(), countyMean * devWeightsMapper.getEmptyBaronyShare());
			else
				sum += barony - devWeightsMapper.getDevFromHolding();
		}
		return sum / static_cast<double>(provinces.size()) + getProsperity(location) * devWeightsMapper.getDevFromProsperity();
	}
	// Several baronies on one location are one bigger place, not several places on top of each other: we take their average.
	const auto total = std::accumulate(provinces.begin(), provinces.end(), 0.0, [&devWeightsMapper](double sum, const auto& province) {
		// An empty barony is land, not a holding.
		const auto holdingless = province->getHoldingType().empty() ? devWeightsMapper.getDevFromHolding() : 0.0;
		return sum + devWeightsMapper.getBaronyDevelopment(province->getProvinceSize(), province->countBuildings()) - holdingless;
	});
	// Prosperity is the county's, and counts once however many baronies the location has.
	return total / static_cast<double>(provinces.size()) + getProsperity(location) * devWeightsMapper.getDevFromProsperity();
}

void EU5::LocationManager::importDevelopment(const mappers::DevWeightsMapper& devWeightsMapper,
	 DevelopmentManager& developmentManager,
	 const RegionManager& regionManager)
{
	Log(LogLevel::Info) << "-> Weighing CK3's development.";
	for (const auto& [name, location]: locations)
	{
		if (sourceProvinces.at(name).empty())
			continue;
		const auto development = weighDevelopment(name, devWeightsMapper);
		// Fork (plan 10): balancing and terrain choice 3 change what's written; development_thresholds what the thresholds see.
		const auto written = writtenDevelopments.contains(name) ? writtenDevelopments.at(name) : development;
		const auto threshold = thresholdDevelopments.contains(name) ? thresholdDevelopments.at(name) : development;
		location->setDevelopment(threshold);
		developmentManager.setGeographicDevelopment(name, written, regionManager);
	}
	Log(LogLevel::Info) << "<> " << locations.size() << " locations weighed.";
}

void EU5::LocationManager::setDevelopmentInputs(const mappers::DevInputs& inputs, const mappers::DevWeightsMapper& devWeightsMapper)
{
	devInputs = inputs;
	countyHoldingMeans.clear();
	if (!inputs.emptyBaronies)
		return;
	// Every barony with a holding once (a barony covering three locations is still one barony), by the county of the location.
	std::map<std::string, std::pair<double, int>> sums; // county -> sum, count
	std::set<const CK3::Province*> counted;
	for (const auto& [location, provinces]: sourceProvinces)
	{
		const auto& county = sourceCounties.find(location);
		if (county == sourceCounties.end() || !county->second)
			continue;
		for (const auto& province: provinces)
		{
			if (province->getHoldingType().empty() || !counted.emplace(province.get()).second)
				continue;
			auto& [sum, count] = sums[county->second->getName()];
			sum += devWeightsMapper.getBaronyDevelopment(province->getProvinceSize(), province->countBuildings(), inputs);
			++count;
		}
	}
	for (const auto& [county, sumCount]: sums)
		countyHoldingMeans.emplace(county, sumCount.first / sumCount.second);
	Log(LogLevel::Info) << "<> " << countyHoldingMeans.size() << " counties measured for their empty baronies.";
}
