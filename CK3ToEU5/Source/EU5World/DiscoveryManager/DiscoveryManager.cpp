#include "DiscoveryManager.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "Parser.h"
#include "ParserHelpers.h"
#include <deque>
#include <fstream>
#include <ranges>

void EU5::DiscoveryManager::loadVanillaDiscovery(const std::map<std::string, VanillaCountry>& vanillaCountries)
{
	vanillaOwners.clear();
	vanillaDiscoveries.clear();

	for (const auto& [tag, country]: vanillaCountries)
	{
		for (const auto& location: country.getLocations())
			vanillaOwners.emplace(location, tag); // The first one to list it keeps it. Vanilla doesn't list a location twice.
		if (!country.getDiscovery().empty())
			vanillaDiscoveries.emplace(tag, country.getDiscovery());
	}
	Log(LogLevel::Info) << "<> " << vanillaDiscoveries.size() << " vanilla countries know something of the world.";
}

void EU5::DiscoveryManager::loadCK3Map(const std::set<std::string>& convertedLocations, const RegionManager& regionManager)
{
	ck3Regions.clear();
	locationAreas.clear();
	const auto& locationParents = regionManager.getLocationParents();
	for (const auto& location: convertedLocations)
	{
		const auto& parents = locationParents.find(location);
		if (parents == locationParents.end())
			continue;
		if (!parents->second.region.empty())
			ck3Regions.emplace(parents->second.region);
		if (!parents->second.area.empty())
			locationAreas.emplace(location, parents->second.area);
	}
}

EU5::Discovery EU5::DiscoveryManager::getVanillaOwnersDiscovery(const std::string& location) const
{
	const auto& owner = vanillaOwners.find(location);
	if (owner == vanillaOwners.end())
		return {};
	const auto& discovery = vanillaDiscoveries.find(owner->second);
	if (discovery == vanillaDiscoveries.end())
		return {};
	return discovery->second;
}

EU5::Discovery EU5::DiscoveryManager::getDiscovery(const std::set<std::string>& locations,
	 const std::string& capital,
	 const Configuration::DISCOVEREDBY discoveredBy) const
{
	auto discovery = getVanillaOwnersDiscovery(capital);
	if (discovery.empty())
	{
		// The capital was nobody's in vanilla, or its owner has no discoveries listed. Then the realm knows what all the vanilla
		// owners of its lands knew.
		for (const auto& location: locations)
			discovery.add(getVanillaOwnersDiscovery(location));
	}

	if (discoveredBy == Configuration::DISCOVEREDBY::Dynamic && !ck3Regions.empty())
		discovery.lists["discovered_regions"].insert(ck3Regions.begin(), ck3Regions.end());

	// On top of that a realm knows the areas of its own lands and of its capital. What it got from the vanilla owners need not
	// cover them.
	for (const auto& location: locations)
		if (const auto& area = locationAreas.find(location); area != locationAreas.end())
			discovery.lists["discovered_areas"].emplace(area->second);
	if (const auto& area = locationAreas.find(capital); area != locationAreas.end())
		discovery.lists["discovered_areas"].emplace(area->second);

	return discovery;
}

namespace
{
// Fork (plan 7): the international organizations whose members count as dealing with each other. Not catholic_church (that would
// be all of Catholic Europe at once) and not the Italian factions (whose members are neighbours anyway).
const std::set<std::string> partnerOrganizations = {"hre", "middle_kingdom", "tribal_confederation"};

void linkBothWays(std::map<std::string, std::set<std::string>>& partners, const std::string& first, const std::string& second)
{
	if (first.empty() || second.empty() || first == second)
		return;
	partners[first].emplace(second);
	partners[second].emplace(first);
}

// A group of countries that deal with each other: with leadersOnly, each member and each leader learn each other's lands,
// members don't learn each other's; else everyone learns everyone's.
void linkGroup(std::map<std::string, std::set<std::string>>& partners,
	 const std::vector<std::string>& members,
	 const std::vector<std::string>& leaders,
	 const bool leadersOnly)
{
	if (leadersOnly)
	{
		for (const auto& leader: leaders)
		{
			for (const auto& member: members)
				linkBothWays(partners, leader, member);
			for (const auto& otherLeader: leaders)
				linkBothWays(partners, leader, otherLeader);
		}
		return;
	}
	for (size_t i = 0; i < members.size(); ++i)
		for (size_t j = i + 1; j < members.size(); ++j)
			linkBothWays(partners, members[i], members[j]);
	for (const auto& leader: leaders)
		for (const auto& member: members)
			linkBothWays(partners, leader, member);
}
} // namespace

std::map<std::string, std::set<std::string>> EU5::DiscoveryManager::mapPartners(const std::vector<Agreement>& agreements,
	 const std::vector<War>& wars,
	 const std::vector<InternationalOrganization>& organizations,
	 const std::vector<std::pair<std::string, std::string>>& families,
	 const bool leadersOnly)
{
	std::map<std::string, std::set<std::string>> partners;

	// Overlords and subjects: an overlord and all its direct subjects are a group led by the overlord.
	std::map<std::string, std::vector<std::string>> subjects; // overlord -> its subjects
	for (const auto& agreement: agreements)
	{
		if (agreement.type == "dependency")
			subjects[agreement.first].emplace_back(agreement.second);
		else if (agreement.type == "scripted_mutual" && agreement.relation == "alliance")
			linkBothWays(partners, agreement.first, agreement.second);
	}
	for (const auto& [overlord, itsSubjects]: subjects)
		linkGroup(partners, itsSubjects, {overlord}, leadersOnly);

	// Wars: both sides are one group, led by the two war leaders (each side's first participant).
	for (const auto& war: wars)
	{
		std::vector<std::string> participants;
		std::vector<std::string> leaders;
		for (const auto* side: {&war.attackers, &war.defenders})
		{
			if (side->empty())
				continue;
			leaders.emplace_back(side->front().tag);
			for (const auto& participant: *side)
				participants.emplace_back(participant.tag);
		}
		linkGroup(partners, participants, leaders, leadersOnly);
	}

	for (const auto& organization: organizations)
	{
		if (!partnerOrganizations.contains(organization.type))
			continue;
		std::vector<std::string> leaders;
		if (!organization.leader.empty())
			leaders.emplace_back(organization.leader);
		linkGroup(partners, organization.members, leaders, leadersOnly);
	}

	// Family is family, whoever leads.
	for (const auto& [first, second]: families)
		linkBothWays(partners, first, second);

	return partners;
}

std::vector<std::pair<std::string, std::string>> EU5::DiscoveryManager::findFamilyTies(const std::map<long long, std::set<std::string>>& rulerTags,
	 const std::map<long long, long long>& spouses,
	 const std::map<long long, std::vector<long long>>& children)
{
	std::set<std::pair<std::string, std::string>> ties;
	const auto tie = [&ties](const std::set<std::string>& firstTags, const std::set<std::string>& secondTags) {
		for (const auto& first: firstTags)
			for (const auto& second: secondTags)
				if (first != second)
					ties.emplace(std::min(first, second), std::max(first, second));
	};
	const auto tagsOf = [&rulerTags](const long long characterID) -> const std::set<std::string>* {
		const auto& tags = rulerTags.find(characterID);
		return tags == rulerTags.end() ? nullptr : &tags->second;
	};

	// One ruler, several countries: a personal union.
	for (const auto& tags: rulerTags | std::views::values)
		tie(tags, tags);

	for (const auto& [characterID, spouseID]: spouses)
		if (const auto* tags = tagsOf(characterID))
			if (const auto* spouseTags = tagsOf(spouseID))
				tie(*tags, *spouseTags);

	for (const auto& [parentID, childIDs]: children)
	{
		const auto* parentTags = tagsOf(parentID);
		std::vector<const std::set<std::string>*> rulingChildren;
		for (const auto childID: childIDs)
			if (const auto* childTags = tagsOf(childID))
			{
				rulingChildren.emplace_back(childTags);
				if (parentTags)
					tie(*parentTags, *childTags);
			}
		// Siblings: two ruling children of the same parent. (Half-siblings too, when the shared parent is the one listing them.)
		for (size_t i = 0; i < rulingChildren.size(); ++i)
			for (size_t j = i + 1; j < rulingChildren.size(); ++j)
				tie(*rulingChildren[i], *rulingChildren[j]);
	}

	return {ties.begin(), ties.end()};
}

void EU5::DiscoveryManager::loadRanges(const std::string& fileName)
{
	std::ifstream file(fileName);
	if (!file.is_open())
	{
		Log(LogLevel::Warning) << "Could not open " << fileName << ". Every country sees " << defaultRange << " area(s) around its own.";
		return;
	}
	loadRanges(file);
}

void EU5::DiscoveryManager::loadRanges(std::istream& theStream)
{
	// rank_kingdom = 3, default = 1. A negative number counts as 0: only the country's own areas.
	ranges.clear();
	commonItems::parser rangeParser;
	rangeParser.registerKeyword("default", [this](std::istream& stream) {
		defaultRange = std::max(0, commonItems::getInt(stream));
	});
	rangeParser.registerRegex(commonItems::catchallRegex, [this](const std::string& rank, std::istream& stream) {
		ranges[rank] = std::max(0, commonItems::getInt(stream));
	});
	rangeParser.parseStream(theStream);
}

int EU5::DiscoveryManager::getRange(const std::string& rank) const
{
	if (const auto& range = ranges.find(rank); range != ranges.end())
		return range->second;
	return defaultRange;
}

void EU5::DiscoveryManager::loadAreaNeighbours(const std::map<std::string, std::set<std::string>>& locationNeighbours, const RegionManager& regionManager)
{
	areaNeighbours.clear();
	const auto& locationParents = regionManager.getLocationParents();
	for (const auto& [location, itsNeighbours]: locationNeighbours)
	{
		const auto& parents = locationParents.find(location);
		if (parents == locationParents.end() || parents->second.area.empty())
			continue;
		for (const auto& neighbour: itsNeighbours)
		{
			const auto& neighbourParents = locationParents.find(neighbour);
			if (neighbourParents == locationParents.end() || neighbourParents->second.area.empty() || neighbourParents->second.area == parents->second.area)
				continue;
			areaNeighbours[parents->second.area].emplace(neighbourParents->second.area);
			areaNeighbours[neighbourParents->second.area].emplace(parents->second.area);
		}
	}
	Log(LogLevel::Info) << "<> " << areaNeighbours.size() << " areas know their neighbours.";
}

std::set<std::string> EU5::DiscoveryManager::areasWithin(const std::set<std::string>& start,
	 const int steps,
	 const std::map<std::string, std::set<std::string>>& areaNeighbours)
{
	std::set<std::string> reached = start;
	std::deque<std::pair<std::string, int>> queue; // area, steps taken to get there
	for (const auto& area: start)
		queue.emplace_back(area, 0);
	while (!queue.empty())
	{
		const auto [area, taken] = queue.front();
		queue.pop_front();
		if (taken >= steps)
			continue;
		const auto& neighbours = areaNeighbours.find(area);
		if (neighbours == areaNeighbours.end())
			continue;
		for (const auto& neighbour: neighbours->second)
			if (reached.emplace(neighbour).second)
				queue.emplace_back(neighbour, taken + 1);
	}
	return reached;
}

std::set<std::string> EU5::DiscoveryManager::getAreas(const std::set<std::string>& locations) const
{
	std::set<std::string> areas;
	for (const auto& location: locations)
		if (const auto& area = locationAreas.find(location); area != locationAreas.end())
			areas.emplace(area->second);
	return areas;
}
