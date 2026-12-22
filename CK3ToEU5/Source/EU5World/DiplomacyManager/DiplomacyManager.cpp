#include "DiplomacyManager.h"
#include "CharacterManager/CK3Character.h"
#include "CharacterManager/CharacterManager.h"
#include "ConfederationManager/ConfederationManager.h"
#include "CountryManager/EU5Country.h"
#include "CountyManager/CountyDetail.h"
#include "Log.h"
#include "MilitaryManager/MilitaryManager.h"
#include "ParserHelpers.h"
#include "TitleManager/Title.h"
#include <algorithm>
#include <ranges>
#include <sstream>
#include <tuple>

namespace
{
// The overlord at the top of the chain, or the realm itself if it answers to nobody.
std::string topOverlord(const std::string& tag, const std::map<std::string, std::string>& overlords)
{
	auto top = tag;
	std::set<std::string> seen{tag};
	while (overlords.contains(top) && seen.emplace(overlords.at(top)).second)
		top = overlords.at(top);
	return top;
}

// A defender location in what the casus belli is after, else the defending leader's capital, else any of its locations.
std::string findTarget(const std::vector<std::string>& defenderTags,
	 const std::vector<long long>& targetedTitles,
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& countries,
	 const std::map<std::string, std::shared_ptr<CK3::Title>>& sourceCounties)
{
	const std::set<long long> targeted(targetedTitles.begin(), targetedTitles.end());
	for (const auto& tag: defenderTags)
	{
		const auto& countryItr = countries.find(tag);
		if (countryItr == countries.end())
			continue;
		for (const auto& location: countryItr->second->getLocations())
		{
			const auto& countyItr = sourceCounties.find(location);
			if (countyItr == sourceCounties.end())
				continue;
			auto depth = 0;
			for (auto title = countyItr->second; title && depth < 10; title = title->getDJLiege(), ++depth)
				if (targeted.contains(title->getID()))
					return location;
		}
	}
	if (defenderTags.empty() || !countries.contains(defenderTags.front()))
		return {};
	const auto& leader = countries.at(defenderTags.front());
	if (!leader->getDetails().capital.empty())
		return leader->getDetails().capital;
	if (!leader->getLocations().empty())
		return *leader->getLocations().begin();
	return {};
}
} // namespace

std::map<std::string, std::string> EU5::DiplomacyManager::getTitleTags(const std::map<std::string, std::shared_ptr<Country>>& countries)
{
	std::map<std::string, std::string> titleTags;
	for (const auto& [tag, country]: countries)
		if (country->getSourceTitle())
			titleTags.emplace(country->getSourceTitle()->getName(), tag);
	return titleTags;
}

bool EU5::DiplomacyManager::canBecomeSubject(const std::string& subject, const std::string& overlord, const std::map<std::string, std::string>& overlords)
{
	if (subject.empty() || overlord.empty() || subject == overlord || overlords.contains(subject))
		return false;
	std::set<std::string> seen;
	for (auto above = overlord; overlords.contains(above) && !seen.contains(above); above = overlords.at(above))
	{
		seen.emplace(above);
		if (overlords.at(above) == subject)
			return false;
	}
	return true;
}

std::string EU5::DiplomacyManager::getTagForTitle(const std::shared_ptr<CK3::Title>& title, const std::map<std::string, std::string>& titleTags)
{
	if (!title)
		return {};
	if (const auto& tagItr = titleTags.find(title->getName()); tagItr != titleTags.end())
		return tagItr->second;
	return {};
}

void EU5::DiplomacyManager::importSubjects(const std::map<std::string, std::shared_ptr<Country>>& countries, const date& startDate)
{
	Log(LogLevel::Info) << "-> Sorting out who answers to whom.";
	const auto& titleTags = getTitleTags(countries);

	auto vassals = 0;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->getGeneratedLiege())
			continue;
		const auto& overlord = getTagForTitle(title->getGeneratedLiege(), titleTags);
		if (!canBecomeSubject(tag, overlord, overlords))
			continue;
		agreements.emplace_back(Agreement{"dependency", overlord, tag, "vassal", startDate});
		overlords.emplace(tag, overlord);
		++vassals;
	}

	auto tributaries = 0;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->getHolder() || !title->getHolder()->getSuzerain())
			continue;
		const auto& overlord = getTagForTitle(title->getHolder()->getSuzerain()->getPrimaryTitle(), titleTags);
		if (!canBecomeSubject(tag, overlord, overlords))
			continue;
		agreements.emplace_back(Agreement{"dependency", overlord, tag, "tributary", startDate});
		overlords.emplace(tag, overlord);
		++tributaries;
	}
	Log(LogLevel::Info) << "<> " << vassals << " vassals and " << tributaries << " tributaries.";
}

std::map<std::string, EU5::HRELand> EU5::DiplomacyManager::surveyHRELand(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const std::map<std::string, std::shared_ptr<CK3::Title>>& sourceCounties,
	 const RegionManager& regionManager)
{
	const auto& locationParents = regionManager.getLocationParents();
	std::map<std::string, HRELand> survey;
	for (const auto& [tag, country]: countries)
	{
		const auto& locations = country->getLocations();
		if (locations.empty())
			continue;
		HRELand land;
		auto onEmpireLand = 0;
		for (const auto& location: locations)
		{
			if (const auto& county = sourceCounties.find(location);
				 county != sourceCounties.end() && county->second && county->second->getCountyDetail() && county->second->getCountyDetail()->isDeJureHRE())
				++onEmpireLand;
			if (const auto& parents = locationParents.find(location); parents != locationParents.end() && !parents->second.area.empty())
				++land.areas[parents->second.area];
		}
		land.share = static_cast<double>(onEmpireLand) / static_cast<double>(locations.size());
		survey.emplace(tag, land);
	}
	return survey;
}

std::map<std::string, std::string> EU5::DiplomacyManager::pickHREJoiners(const std::set<std::string>& members,
	 const std::map<std::string, std::string>& vassalOverlords,
	 const std::map<std::string, std::set<std::string>>& unionPartners,
	 const std::map<std::string, HRELand>& hreLand,
	 const Configuration::HRESUBJECTS hreSubjects)
{
	std::map<std::string, std::string> joiners;
	if (hreSubjects == Configuration::HRESUBJECTS::Members)
		return joiners;

	const auto mostlyEmpireLand = [&hreLand](const std::string& tag) {
		const auto& land = hreLand.find(tag);
		return land != hreLand.end() && land->second.share > HRE_LAND_MAJORITY;
	};
	// The subjects' land test: none for AllSubjects, "mostly the Empire's land" for the others.
	const auto subjectMayJoin = [&](const std::string& tag) {
		return hreSubjects == Configuration::HRESUBJECTS::AllSubjects || mostlyEmpireLand(tag);
	};

	auto inEmpire = members;
	// For DeJureHoles: how many locations each EU5 area has among the countries we know, and how many of them the Empire's
	// countries hold. An area the Empire holds more than half of is inside the Empire.
	std::map<std::string, int> areaLocations;
	for (const auto& land: hreLand | std::views::values)
		for (const auto& [area, count]: land.areas)
			areaLocations[area] += count;
	std::map<std::string, int> empireAreaLocations;
	const auto addAreas = [&hreLand, &empireAreaLocations](const std::string& tag) {
		if (const auto& land = hreLand.find(tag); land != hreLand.end())
			for (const auto& [area, count]: land->second.areas)
				empireAreaLocations[area] += count;
	};
	for (const auto& member: members)
		addAreas(member);
	const auto insideEmpire = [&](const std::string& tag) {
		const auto& land = hreLand.find(tag);
		return land != hreLand.end() && std::ranges::any_of(land->second.areas | std::views::keys, [&](const std::string& area) {
			const auto& held = empireAreaLocations.find(area);
			return held != empireAreaLocations.end() && held->second * 2 > areaLocations.at(area);
		});
	};

	// Everyone who might join: subjects, rulers' other crowns, and for DeJureHoles anyone whose land we know.
	std::set<std::string> candidates;
	for (const auto& subject: vassalOverlords | std::views::keys)
		candidates.emplace(subject);
	for (const auto& tag: unionPartners | std::views::keys)
		candidates.emplace(tag);
	if (hreSubjects == Configuration::HRESUBJECTS::DeJureHoles)
		for (const auto& tag: hreLand | std::views::keys)
			candidates.emplace(tag);

	// Rounds until nobody else qualifies: whoever joins can bring in their own vassals and crowns in the next round. Candidates go
	// in tag order and join at once, so two runs give the same Empire.
	for (auto joinedThisRound = true; joinedThisRound;)
	{
		joinedThisRound = false;
		for (const auto& tag: candidates)
		{
			if (inEmpire.contains(tag))
				continue;
			std::string reason;
			if (const auto& overlord = vassalOverlords.find(tag); overlord != vassalOverlords.end() && inEmpire.contains(overlord->second))
				reason = "a vassal of " + overlord->second;
			else if (const auto& partners = unionPartners.find(tag); partners != unionPartners.end())
				for (const auto& partner: partners->second)
					if (inEmpire.contains(partner))
					{
						reason = "in personal union with " + partner;
						break;
					}
			if (!reason.empty() && !subjectMayJoin(tag))
				reason.clear();
			if (reason.empty() && hreSubjects == Configuration::HRESUBJECTS::DeJureHoles && mostlyEmpireLand(tag) && insideEmpire(tag))
				reason = "mostly on the Empire's land, in an area the Empire holds";
			if (reason.empty())
				continue;
			joiners.emplace(tag, reason);
			inEmpire.emplace(tag);
			addAreas(tag);
			joinedThisRound = true;
		}
	}
	return joiners;
}

void EU5::DiplomacyManager::importHRE(const std::shared_ptr<CK3::Title>& hreTitle,
	 const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const std::optional<VanillaBlock>& vanillaHRE,
	 const Configuration::HRESUBJECTS hreSubjects,
	 const std::map<std::string, HRELand>& hreLand)
{
	if (!hreTitle)
		return;
	Log(LogLevel::Info) << "-> Crowning the Emperor.";

	// The members CK3's shattering flagged: the emperor and the Empire's direct vassals.
	std::set<std::string> flaggedMembers;
	for (const auto& [tag, country]: countries)
		if (const auto& title = country->getSourceTitle(); title && (title->isInHRE() || title->isHREEmperor()))
			flaggedMembers.emplace(tag);

	// And whoever the hre_subjects option brings along: vassals (not tributaries) and crowns in personal union of members.
	std::map<std::string, std::string> joiners;
	if (hreSubjects != Configuration::HRESUBJECTS::Members && !flaggedMembers.empty())
	{
		std::map<std::string, std::string> vassalOverlords;
		for (const auto& agreement: agreements)
			if (agreement.type == "dependency" && agreement.subjectType == "vassal")
				vassalOverlords.emplace(agreement.second, agreement.first);
		// A ruler of several countries holds them in personal union (TitleManager::formPersonalUnions keeps foreign crowns apart).
		std::map<long long, std::set<std::string>> rulerTags;
		for (const auto& [tag, country]: countries)
			if (const auto& title = country->getSourceTitle(); title && title->getHolder())
				rulerTags[title->getHolder()->getID()].emplace(tag);
		std::map<std::string, std::set<std::string>> unionPartners;
		for (const auto& tags: rulerTags | std::views::values)
			if (tags.size() > 1)
				for (const auto& tag: tags)
					for (const auto& partner: tags)
						if (partner != tag)
							unionPartners[tag].emplace(partner);

		joiners = pickHREJoiners(flaggedMembers, vassalOverlords, unionPartners, hreLand, hreSubjects);
		for (const auto& [tag, reason]: joiners)
			Log(LogLevel::Debug) << tag << " joins the Empire, " << reason << ".";
		Log(LogLevel::Info) << "<> " << joiners.size() << " countries join the Empire besides its direct vassals, per configuration.";
	}

	InternationalOrganization hre;
	hre.type = "hre";
	hre.creationDate = date("962.2.2");
	std::vector<std::shared_ptr<Country>> members;
	std::vector<std::shared_ptr<Country>> electorates;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || (!flaggedMembers.contains(tag) && !joiners.contains(tag)))
			continue;
		hre.members.emplace_back(tag);
		members.emplace_back(country);
		hre.locations.insert(hre.locations.end(), country->getLocations().begin(), country->getLocations().end());
		if (title->isHREEmperor())
			hre.leader = tag;
		if (title->isElectorate())
			electorates.emplace_back(country);
	}
	if (hre.members.empty())
	{
		Log(LogLevel::Info) << "<> " << hreTitle->getName() << " has no members left in EU5. No Empire.";
		return;
	}
	if (hre.leader.empty())
		Log(LogLevel::Warning) << "The Empire has members but no emperor. EU5 will elect one.";
	else
		hre.roles.emplace_back("emperor", std::vector{hre.leader});
	auto [electors, archbishopElectors] = seatElectors(electorates, hreTitle->getElectorIDs());
	fillArchbishopSeats(archbishopElectors, members, hre.leader);
	if (!electors.empty())
		hre.roles.emplace_back("elector", electors);
	if (!archbishopElectors.empty())
		hre.roles.emplace_back("archbishop_elector", archbishopElectors);
	// The Empire's script reads var:imperial_authority and its laws from the setup, and nothing else sets them. Without them EU5 shows
	// ERROR for imperial authority. Vanilla's own values are as good a start as any.
	if (vanillaHRE)
		copyVanillaLawsAndVariables(hre, *vanillaHRE);
	else
		Log(LogLevel::Warning) << "Vanilla setup has no HRE. Our Empire starts without its laws and imperial authority.";
	internationalOrganizations.emplace_back(hre);
	Log(LogLevel::Info) << "<> " << hreTitle->getName() << " is the Empire: " << hre.members.size() << " members, " << electors.size() << " electors, "
							  << archbishopElectors.size() << " archbishop electors, "
							  << (hre.leader.empty() ? std::string("no emperor") : hre.leader + " the emperor") << ".";
}

std::pair<std::vector<std::string>, std::vector<std::string>> EU5::DiplomacyManager::seatElectors(const std::vector<std::shared_ptr<Country>>& electorates,
	 const std::vector<long long>& electorIDs)
{
	// EU5's Empire seats 4 electors and 3 archbishop electors, like vanilla's. Theocracies take the archbishop seats, everyone else the
	// secular ones, in the order CK3's election lists them. Whoever finds no seat left stays a prince.
	auto ordered = electorates;
	std::ranges::stable_sort(ordered, {}, [&electorIDs](const std::shared_ptr<Country>& country) {
		const auto& holder = country->getSourceTitle()->getHolder();
		if (!holder)
			return electorIDs.size();
		return static_cast<std::size_t>(std::distance(electorIDs.begin(), std::ranges::find(electorIDs, holder->getID())));
	});

	std::vector<std::string> electors;
	std::vector<std::string> archbishopElectors;
	for (const auto& country: ordered)
	{
		auto& seats = country->getDetails().governmentType == "theocracy" ? archbishopElectors : electors;
		const auto maxSeats = &seats == &archbishopElectors ? MAX_ARCHBISHOP_ELECTORS : MAX_ELECTORS;
		if (seats.size() < maxSeats)
			seats.emplace_back(country->getTag());
		else
			Log(LogLevel::Info) << "<> " << country->getTag() << " was a CK3 elector, but the Empire has no seat left for it.";
	}
	return {electors, archbishopElectors};
}

void EU5::DiplomacyManager::fillArchbishopSeats(std::vector<std::string>& archbishopElectors,
	 const std::vector<std::shared_ptr<Country>>& members,
	 const std::string& emperor)
{
	// CK3 rarely has three theocracies among its electors, and EU5 penalises imperial authority for every empty archbishop seat.
	// The biggest theocracies of the Empire take the seats left over. The emperor votes for himself already.
	if (archbishopElectors.size() >= MAX_ARCHBISHOP_ELECTORS)
		return;
	std::vector<std::shared_ptr<Country>> candidates;
	for (const auto& member: members)
		if (member->getDetails().governmentType == "theocracy" && member->getTag() != emperor && !std::ranges::contains(archbishopElectors, member->getTag()))
			candidates.emplace_back(member);
	std::ranges::stable_sort(candidates, std::ranges::greater{}, [](const std::shared_ptr<Country>& country) {
		return country->getLocations().size();
	});
	for (const auto& candidate: candidates)
	{
		if (archbishopElectors.size() >= MAX_ARCHBISHOP_ELECTORS)
			break;
		archbishopElectors.emplace_back(candidate->getTag());
		Log(LogLevel::Info) << "<> " << candidate->getTag() << " was no CK3 elector, but takes an empty archbishop seat.";
	}
	if (archbishopElectors.size() < MAX_ARCHBISHOP_ELECTORS)
		Log(LogLevel::Info) << "<> The Empire has only " << archbishopElectors.size() << " theocracies for " << MAX_ARCHBISHOP_ELECTORS << " archbishop seats.";
}

void EU5::DiplomacyManager::copyVanillaLawsAndVariables(InternationalOrganization& organization, const VanillaBlock& vanillaOrganization)
{
	for (const auto& [key, raw]: vanillaOrganization.getItems())
	{
		std::stringstream itemStream(raw);
		if (key == "laws")
			for (const auto& law: commonItems::getStrings(itemStream))
				organization.laws.emplace_back(law);
		else if (key == "variables")
			for (const auto& [variable, value]: commonItems::assignments(itemStream).getAssignments())
				organization.variables.emplace_back(variable, value);
	}
}

void EU5::DiplomacyManager::importCatholicChurch(const std::map<std::string, std::shared_ptr<Country>>& countries)
{
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->isThePope())
			continue;
		if (country->getDetails().religion != "catholic")
		{
			Log(LogLevel::Info) << "<> The pope's " << tag << " is not catholic in EU5. No Church.";
			return;
		}
		InternationalOrganization church;
		church.type = "catholic_church";
		church.creationDate = date("33.1.1");
		church.members = {tag};
		church.leader = tag;
		internationalOrganizations.emplace_back(church);
		Log(LogLevel::Info) << "<> " << tag << " leads the Catholic Church.";
		// EU5's pope is PAP: papacy_reform, the_papacy and the Pope's title are for that tag alone.
		if (tag != "PAP")
			Log(LogLevel::Warning) << "The pope's realm is " << tag << ", not PAP. EU5 will call its ruler a King-Archbishop, not the Pope.";
		return;
	}
	Log(LogLevel::Info) << "<> No pope sits in CK3's lands. No Church.";
}

void EU5::DiplomacyManager::importMiddleKingdom(const std::shared_ptr<CK3::Title>& celestialTitle,
	 const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const std::string& fallbackLocation,
	 const std::string& fallbackTag)
{
	std::string emperor;
	if (celestialTitle)
		for (const auto& [tag, country]: countries)
			if (country->getSourceTitle() && country->getSourceTitle()->getName() == celestialTitle->getName())
				emperor = tag;
	if (emperor.empty() && celestialTitle && celestialTitle->getHolder())
		if (const auto& primary = celestialTitle->getHolder()->getPrimaryTitle())
		{
			const auto& titleTags = getTitleTags(countries);
			if (const auto& tagItr = titleTags.find(primary->getName()); tagItr != titleTags.end())
				emperor = tagItr->second;
		}
	if (emperor.empty() && !fallbackTag.empty() && countries.contains(fallbackTag))
	{
		// Fork (celestial_emperor 5-7): the strongest, as EU5World measured it.
		emperor = fallbackTag;
		Log(LogLevel::Info) << "<> Nobody holds the Mandate of Heaven in CK3; " << emperor << " is the strongest and takes it.";
	}
	if (emperor.empty() && !fallbackLocation.empty())
	{
		for (const auto& [tag, country]: countries)
			if (country->getLocations().contains(fallbackLocation))
				emperor = tag;
		if (!emperor.empty())
			Log(LogLevel::Info) << "<> Nobody holds the Mandate of Heaven in CK3; " << emperor << " holds " << fallbackLocation << " and takes it.";
	}
	if (emperor.empty())
	{
		Log(LogLevel::Info) << "<> Nobody to hold the Mandate of Heaven. No Middle Kingdom.";
		return;
	}

	InternationalOrganization middleKingdom;
	middleKingdom.type = "middle_kingdom";
	middleKingdom.members = {emperor};
	for (const auto& [subject, overlord]: overlords)
		if (overlord == emperor)
			middleKingdom.members.emplace_back(subject);
	middleKingdom.leader = emperor;
	middleKingdom.regions = {"north_china_region", "south_china_region", "west_china_region"};
	internationalOrganizations.emplace_back(middleKingdom);
	Log(LogLevel::Info) << "<> " << emperor << " holds the Mandate of Heaven, with " << middleKingdom.members.size() - 1 << " subjects in the Middle Kingdom.";
}

const std::set<std::string> EU5::DiplomacyManager::CHINA_REGIONS = {"north_china_region", "south_china_region", "east_china_region", "west_china_region"};

std::string EU5::DiplomacyManager::pickMandateHolder(const std::map<std::string, double>& strengths)
{
	std::string strongest;
	double best = 0.0;
	for (const auto& [tag, strength]: strengths) // in tag order, so a tie keeps the first
		if (strength > best)
		{
			strongest = tag;
			best = strength;
		}
	return strongest;
}

std::vector<std::string> EU5::DiplomacyManager::pickMiddleKingdomJoiners(const std::string& emperor,
	 const std::map<std::string, MiddleKingdomCandidate>& candidates,
	 const std::set<std::string>& atWarWithEmperor,
	 const Configuration::MIDDLEKINGDOM choice)
{
	std::vector<std::string> joiners;
	if (choice == Configuration::MIDDLEKINGDOM::Subjects)
		return joiners;
	for (const auto& [tag, candidate]: candidates)
	{
		if (tag == emperor || !candidate.independent || candidate.rank == "rank_empire" || atWarWithEmperor.contains(tag))
			continue;
		bool joins = false;
		if (choice == Configuration::MIDDLEKINGDOM::EU5Rules)
			joins = candidate.capitalContinent == "asia" || candidate.cultureGroups.contains("chinese_group") ||
					  candidate.cultureGroups.contains("confucian_group") || candidate.religionGroup == "folk_asian_group" ||
					  candidate.religionGroup == "buddhist";
		else // China, ChinaTributaries
			joins = CHINA_REGIONS.contains(candidate.capitalRegion);
		if (joins)
			joiners.emplace_back(tag);
	}
	return joiners;
}

void EU5::DiplomacyManager::expandMiddleKingdom(const std::map<std::string, MiddleKingdomCandidate>& candidates,
	 const Configuration::MIDDLEKINGDOM choice,
	 const date& startDate)
{
	const auto& middleKingdom = std::ranges::find_if(internationalOrganizations, [](const InternationalOrganization& organization) {
		return organization.type == "middle_kingdom";
	});
	if (middleKingdom == internationalOrganizations.end() || choice == Configuration::MIDDLEKINGDOM::Subjects)
		return;
	const auto emperor = middleKingdom->leader;

	// Whoever fights on the other side of a war from the emperor.
	std::set<std::string> enemies;
	for (const auto& war: wars)
	{
		const auto onSide = [&emperor](const std::vector<WarParticipant>& side) {
			return std::ranges::any_of(side, [&emperor](const WarParticipant& participant) {
				return participant.tag == emperor;
			});
		};
		const auto* enemySide = onSide(war.attackers) ? &war.defenders : onSide(war.defenders) ? &war.attackers : nullptr;
		if (enemySide)
			for (const auto& participant: *enemySide)
				enemies.emplace(participant.tag);
	}

	auto joined = 0;
	auto tributaries = 0;
	for (const auto& tag: pickMiddleKingdomJoiners(emperor, candidates, enemies, choice))
	{
		if (std::ranges::find(middleKingdom->members, tag) != middleKingdom->members.end())
			continue;
		middleKingdom->members.emplace_back(tag);
		++joined;
		// ChinaTributaries: they pay tribute to the Son of Heaven too. Joiners are independent, so canBecomeSubject only guards
		// against a loop through the emperor's own overlords.
		if (choice == Configuration::MIDDLEKINGDOM::ChinaTributaries && canBecomeSubject(tag, emperor, overlords))
		{
			agreements.emplace_back(Agreement{"dependency", emperor, tag, "tributary", startDate});
			overlords.emplace(tag, emperor);
			++tributaries;
		}
	}
	Log(LogLevel::Info) << "<> " << joined << " more countries join the Middle Kingdom" << (tributaries > 0 ? ", " + std::to_string(tributaries) + " of them as tributaries" : "")
							  << "; " << enemies.size() << " at war with " << emperor << " stay out.";
}

std::map<long long, std::string> EU5::DiplomacyManager::getCharacterTags(const std::map<std::string, std::shared_ptr<Country>>& countries)
{
	std::map<long long, std::string> characterTags;
	for (const auto& [tag, country]: countries)
	{
		const auto& title = country->getSourceTitle();
		if (!title || !title->getHolder() || country->getLocations().empty()) // The landless won't be countries.
			continue;
		const auto& holder = title->getHolder();
		if (const auto& primary = holder->getPrimaryTitle(); primary && primary->getName() == title->getName())
			characterTags[holder->getID()] = tag;
		else
			characterTags.emplace(holder->getID(), tag);
	}
	return characterTags;
}

std::vector<std::string> EU5::DiplomacyManager::getSideTags(const long long leader,
	 const std::vector<long long>& characters,
	 const std::map<long long, std::string>& characterTags)
{
	std::vector<std::string> tags;
	for (const auto character: characters)
		if (const auto& tagItr = characterTags.find(character); tagItr != characterTags.end() && std::ranges::find(tags, tagItr->second) == tags.end())
			tags.emplace_back(tagItr->second);
	// The leader's realm goes first, if it became a country.
	if (const auto& leaderItr = characterTags.find(leader); leaderItr != characterTags.end())
		if (const auto& position = std::ranges::find(tags, leaderItr->second); position != tags.end())
			std::rotate(tags.begin(), position, position + 1);
	return tags;
}

std::vector<EU5::WarParticipant> EU5::DiplomacyManager::buildWarSide(const std::vector<std::string>& tags,
	 const std::string& leaderReason,
	 const std::string& enemyTop,
	 const std::map<std::string, std::string>& overlords)
{
	std::vector<WarParticipant> side{WarParticipant{tags.front(), leaderReason, "", ""}};
	for (const auto& tag: tags | std::views::drop(1))
	{
		if (topOverlord(tag, overlords) == enemyTop)
			continue;
		const auto& overlordItr = overlords.find(tag);
		if (overlordItr == overlords.end())
			side.emplace_back(WarParticipant{tag, "Scripted", tags.front(), "alliance"});
		else if (std::ranges::find(tags, overlordItr->second) != tags.end())
			side.emplace_back(WarParticipant{tag, "Subject", overlordItr->second, ""});
		// A subject whose overlord isn't on this side has nobody to call it in, and stays out.
	}
	return side;
}

std::optional<EU5::War> EU5::DiplomacyManager::buildWar(const CK3::War& sourceWar,
	 const std::map<long long, std::string>& characterTags,
	 const std::map<std::string, std::string>& overlords)
{
	auto attackerTags = getSideTags(sourceWar.getAttacker(), sourceWar.getAttackers(), characterTags);
	auto defenderTags = getSideTags(sourceWar.getDefender(), sourceWar.getDefenders(), characterTags);

	// A realm on both sides (two rulers of it, one on each) fights neither.
	const std::set<std::string> attackerSet(attackerTags.begin(), attackerTags.end());
	const std::set<std::string> defenderSet(defenderTags.begin(), defenderTags.end());
	std::erase_if(attackerTags, [&defenderSet](const std::string& tag) {
		return defenderSet.contains(tag);
	});
	std::erase_if(defenderTags, [&attackerSet](const std::string& tag) {
		return attackerSet.contains(tag);
	});
	if (attackerTags.empty() || defenderTags.empty())
		return std::nullopt;

	// A vassal against its liege is a realm's own business, and so is anyone of that realm joining in against it.
	const auto attackerTop = topOverlord(attackerTags.front(), overlords);
	const auto defenderTop = topOverlord(defenderTags.front(), overlords);
	if (attackerTop == defenderTop)
		return std::nullopt;

	War war;
	war.attackers = buildWarSide(attackerTags, "Instigator", defenderTop, overlords);
	war.defenders = buildWarSide(defenderTags, "Target", attackerTop, overlords);
	return war;
}

int EU5::DiplomacyManager::monthsLeft(const date& now, const date& end)
{
	if (end <= now)
		return 0;
	auto months = (end.getYear() - now.getYear()) * 12 + end.getMonth() - now.getMonth();
	if (end.getDay() < now.getDay())
		--months;
	return std::max(1, months);
}

void EU5::DiplomacyManager::importWars(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const CK3::MilitaryManager& militaryManager,
	 const std::map<std::string, std::shared_ptr<CK3::Title>>& sourceCounties,
	 const date& conversionDate,
	 const date& startDate)
{
	Log(LogLevel::Info) << "-> Carrying CK3's wars over.";
	const auto& characterTags = getCharacterTags(countries);
	// As in vanilla's setup, everyone joins their war a month before the start date. The war itself began as long before the start
	// as it did before the save's date, and no later than that month.
	auto actionDate = startDate;
	actionDate.ChangeByMonths(-1);
	const auto yearShift = CharacterManager::yearShift(conversionDate, startDate);

	auto internal = 0;
	for (const auto& sourceWar: militaryManager.getWars())
	{
		auto war = buildWar(sourceWar, characterTags, overlords);
		if (!war)
		{
			++internal;
			continue;
		}
		std::vector<std::string> defenderTags;
		for (const auto& defender: war->defenders)
			defenderTags.emplace_back(defender.tag);
		war->targetLocation = findTarget(defenderTags, sourceWar.getTargetedTitles(), countries, sourceCounties);
		if (war->targetLocation.empty())
		{
			Log(LogLevel::Warning) << "The war on " << war->defenders.front().tag << " has nothing to fight over: its defenders hold no location. Dropping it.";
			continue;
		}
		war->actionDate = actionDate;
		war->startDate = actionDate;
		if (sourceWar.getStartDate())
		{
			auto start = *sourceWar.getStartDate();
			start.ChangeByYears(yearShift);
			war->startDate = std::min(start, actionDate);
		}
		wars.emplace_back(*war);
	}
	Log(LogLevel::Info) << "<> " << wars.size() << " wars carried over, " << internal
							  << " stayed in CK3 (fought inside one realm, or by those who aren't countries in EU5).";
}

void EU5::DiplomacyManager::importAlliances(const std::map<std::string, std::shared_ptr<Country>>& countries, const CK3::MilitaryManager& militaryManager)
{
	const auto& characterTags = getCharacterTags(countries);
	std::set<std::pair<std::string, std::string>> alliances;
	for (const auto& [first, second]: militaryManager.getAlliances())
	{
		const auto& firstItr = characterTags.find(first);
		const auto& secondItr = characterTags.find(second);
		if (firstItr == characterTags.end() || secondItr == characterTags.end() || firstItr->second == secondItr->second)
			continue;
		// Subjects leave their foreign policy to the overlord.
		if (overlords.contains(firstItr->second) || overlords.contains(secondItr->second))
			continue;
		alliances.emplace(std::minmax(firstItr->second, secondItr->second));
	}
	for (const auto& [first, second]: alliances)
		agreements.emplace_back(Agreement{"scripted_mutual", first, second, "", std::nullopt, "alliance"});
	Log(LogLevel::Info) << "<> " << alliances.size() << " alliances.";
}

void EU5::DiplomacyManager::importRelations(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const CK3::MilitaryManager& militaryManager,
	 const mappers::RelationMapper& relationMapper)
{
	const auto& characterTags = getCharacterTags(countries);
	std::set<Opinion> feelings;
	std::set<Rivalry> rivals;
	for (const auto& [characters, ck3Relations]: militaryManager.getScriptedRelations())
	{
		const auto& ownerItr = characterTags.find(characters.first);
		const auto& targetItr = characterTags.find(characters.second);
		if (ownerItr == characterTags.end() || targetItr == characterTags.end() || ownerItr->second == targetItr->second)
			continue; // Not between two rulers, or a realm's own business.
		for (const auto& ck3Relation: ck3Relations)
		{
			const auto& relation = relationMapper.getEU5Relation(ck3Relation);
			if (!relation)
				continue;
			std::vector<std::pair<std::string, std::string>> directions{{ownerItr->second, targetItr->second}};
			if (!relation->oneWay)
				directions.emplace_back(targetItr->second, ownerItr->second);
			for (const auto& [first, second]: directions)
			{
				if (relation->relation != "rival")
					feelings.emplace(Opinion{first, second, relation->relation});
				else if (!overlords.contains(first) && !overlords.contains(second))
					rivals.emplace(Rivalry{first, second});
			}
		}
	}
	opinions.assign(feelings.begin(), feelings.end());
	rivalries.assign(rivals.begin(), rivals.end());
	Log(LogLevel::Info) << "<> " << rivalries.size() << " rivalries and " << opinions.size() << " opinions between realms.";
}

void EU5::DiplomacyManager::importTruces(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const CK3::MilitaryManager& militaryManager,
	 const date& conversionDate,
	 const date& startDate)
{
	const auto& characterTags = getCharacterTags(countries);
	auto actionDate = startDate;
	actionDate.ChangeByMonths(-1);

	std::set<std::pair<std::string, std::string>> fighting;
	for (const auto& war: wars)
		for (const auto& attacker: war.attackers)
			for (const auto& defender: war.defenders)
				fighting.emplace(std::minmax(attacker.tag, defender.tag));

	std::map<std::pair<std::string, std::string>, int> monthsByPair;
	for (const auto& [characters, end]: militaryManager.getTruces())
	{
		const auto& firstItr = characterTags.find(characters.first);
		const auto& secondItr = characterTags.find(characters.second);
		if (firstItr == characterTags.end() || secondItr == characterTags.end() || firstItr->second == secondItr->second)
			continue;
		if (topOverlord(firstItr->second, overlords) == topOverlord(secondItr->second, overlords))
			continue;
		const auto pair = std::minmax(firstItr->second, secondItr->second);
		const auto months = monthsLeft(conversionDate, end);
		if (months == 0 || fighting.contains(pair))
			continue;
		monthsByPair[pair] = std::max(monthsByPair[pair], months);
	}
	// A truce is counted from a month before the start date, so it gets a month more: at the start it has as long left as in CK3.
	for (const auto& [pair, months]: monthsByPair)
		truces.emplace_back(Truce{pair.first, pair.second, actionDate, months + 1});
	Log(LogLevel::Info) << "<> " << truces.size() << " truces.";
}

void EU5::DiplomacyManager::importTribalConfederations(const CK3::ConfederationManager& confederationManager,
	 const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const date& startDate)
{
	const auto& characterTags = getCharacterTags(countries);
	std::set<std::string> taken; // A tribe sits in one confederation at most.
	auto formed = 0;
	for (const auto& confederation: confederationManager.getConfederations() | std::views::values)
	{
		if (!confederation || confederation->getType() != "nomadic_confederation")
			continue;
		InternationalOrganization tribalConfederation;
		tribalConfederation.type = "tribal_confederation";
		tribalConfederation.creationDate = startDate;
		for (const auto memberID: confederation->getMemberIDs())
		{
			const auto& tagItr = characterTags.find(memberID);
			if (tagItr == characterTags.end() || taken.contains(tagItr->second) || overlords.contains(tagItr->second))
				continue;
			// EU5 throws out whoever isn't a tribe, and so do we.
			if (countries.at(tagItr->second)->getDetails().governmentType != "tribe")
				continue;
			if (std::ranges::find(tribalConfederation.members, tagItr->second) == tribalConfederation.members.end())
				tribalConfederation.members.emplace_back(tagItr->second);
		}
		if (tribalConfederation.members.size() < 2) // EU5 disbands it below two.
		{
			Log(LogLevel::Debug) << "Confederation " << confederation->getName() << " has fewer than two tribes in EU5; it won't be one.";
			continue;
		}
		taken.insert(tribalConfederation.members.begin(), tribalConfederation.members.end());
		internationalOrganizations.emplace_back(tribalConfederation);
		++formed;
	}
	Log(LogLevel::Info) << "<> " << formed << " tribal confederations.";
}

namespace
{
// "= { NAP PAP BLG }" -> NAP PAP BLG.
std::vector<std::string> listOf(const std::string& item)
{
	std::vector<std::string> values;
	std::stringstream stream(item);
	for (std::string token; stream >> token;)
		if (token != "=" && token != "{" && token != "}")
			values.emplace_back(token);
	return values;
}

std::set<std::string> vanillaMembers(const std::optional<EU5::VanillaBlock>& organization)
{
	std::set<std::string> members;
	if (!organization)
		return members;
	for (const auto& [key, value]: organization->getItems())
		if (key == "members")
			for (const auto& tag: listOf(value))
				members.insert(tag);
	return members;
}
} // namespace

std::set<std::string> EU5::DiplomacyManager::getVanillaMembers(const std::optional<VanillaBlock>& organization)
{
	return vanillaMembers(organization);
}

std::map<std::string, EU5::ItalianSide> EU5::DiplomacyManager::mapVanillaFactionLand(const std::optional<VanillaBlock>& vanillaGuelphs,
	 const std::optional<VanillaBlock>& vanillaGhibellines,
	 const std::map<std::string, std::set<std::string>>& vanillaOwnedLocations)
{
	const auto guelphs = vanillaMembers(vanillaGuelphs);
	const auto ghibellines = vanillaMembers(vanillaGhibellines);
	std::map<std::string, ItalianSide> land;
	for (const auto& [tag, locations]: vanillaOwnedLocations)
	{
		const auto isGuelph = guelphs.contains(tag);
		const auto isGhibelline = ghibellines.contains(tag);
		if (isGuelph == isGhibelline)
			continue; // in neither, or in both (vanilla lists ATI in both)
		for (const auto& location: locations)
			land.emplace(location, isGuelph ? ItalianSide::Guelph : ItalianSide::Ghibelline);
	}
	return land;
}

std::set<std::string> EU5::DiplomacyManager::yieldToVanillaFactions(std::vector<InternationalOrganization>& organizations,
	 const std::set<std::string>& vanillaTypes)
{
	std::set<std::string> dropped;
	std::erase_if(organizations, [&vanillaTypes, &dropped](const InternationalOrganization& organization) {
		if ((organization.type == "guelphs_io" || organization.type == "ghibellines_io") && vanillaTypes.contains(organization.type))
		{
			dropped.insert(organization.type);
			return true;
		}
		return false;
	});
	return dropped;
}

std::vector<EU5::ItalianCountry> EU5::DiplomacyManager::surveyItaly(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const RegionManager& regionManager,
	 const std::map<std::string, std::string>& religionGroups,
	 const std::map<std::string, ItalianSide>& vanillaFactionLand) const
{
	// The two powers: the HRE's emperor (its leader, as importHRE made it) and the Pope (the Church's leader, or PAP).
	std::string emperor;
	std::set<std::string> hreMembers;
	std::string pope;
	for (const auto& organization: internationalOrganizations)
	{
		if (organization.type == "hre")
		{
			emperor = organization.leader;
			hreMembers.insert(organization.members.begin(), organization.members.end());
		}
		else if (organization.type == "catholic_church")
			pope = organization.leader;
	}
	if (pope.empty() && countries.contains("PAP"))
		pope = "PAP";
	std::string emperorsRuler;
	if (const auto& emperorItr = countries.find(emperor); emperorItr != countries.end())
		emperorsRuler = emperorItr->second->getDetails().ruler;

	// Who is allied, friendly or rival with whom, either way round.
	std::set<std::pair<std::string, std::string>> allies;
	for (const auto& agreement: agreements)
		if (agreement.type == "scripted_mutual" && agreement.relation == "alliance")
		{
			allies.emplace(agreement.first, agreement.second);
			allies.emplace(agreement.second, agreement.first);
		}
	std::set<std::pair<std::string, std::string>> friends;
	for (const auto& opinion: opinions)
		if (opinion.type == "opinion_good_relations")
		{
			friends.emplace(opinion.first, opinion.second);
			friends.emplace(opinion.second, opinion.first);
		}
	std::set<std::pair<std::string, std::string>> rivals;
	for (const auto& rivalry: rivalries)
	{
		rivals.emplace(rivalry.first, rivalry.second);
		rivals.emplace(rivalry.second, rivalry.first);
	}

	std::vector<ItalianCountry> italy;
	for (const auto& [tag, country]: countries)
	{
		if (country->isVanilla() || tag == emperor)
			continue; // EU5's auto_leave_trigger throws the emperor out of both factions.
		const auto& details = country->getDetails();
		if (details.capital.empty() || regionManager.getParentRegionName(details.capital) != "italy_region")
			continue;
		if (const auto& group = religionGroups.find(details.religion); group == religionGroups.end() || group->second != "christian")
			continue;

		ItalianCountry italian;
		italian.tag = tag;
		italian.thePope = tag == pope || tag == "PAP" || (country->getSourceTitle() && country->getSourceTitle()->isThePope());
		italian.hreMember = hreMembers.contains(tag);
		italian.catholic = details.religion == "catholic";
		italian.subject = overlords.contains(tag);
		italian.locations = static_cast<int>(country->getLocations().size());
		for (const auto& location: country->getLocations())
			if (const auto& side = vanillaFactionLand.find(location); side != vanillaFactionLand.end())
				++(side->second == ItalianSide::Guelph ? italian.vanillaGuelphLand : italian.vanillaGhibellineLand);

		// The ties guelphs_ghibellines.txt weighs.
		italian.ties.insert(italian.hreMember ? "hre_member" : "outside_hre");
		if (const auto& overlord = overlords.find(tag); overlord != overlords.end())
		{
			if (overlord->second == emperor)
				italian.ties.insert("emperors_subject");
			if (overlord->second == pope)
				italian.ties.insert("popes_subject");
		}
		if (!emperorsRuler.empty() && details.ruler == emperorsRuler)
			italian.ties.insert("emperors_ruler");
		if (allies.contains({tag, emperor}))
			italian.ties.insert("emperors_ally");
		if (friends.contains({tag, emperor}))
			italian.ties.insert("emperors_friend");
		if (rivals.contains({tag, emperor}))
			italian.ties.insert("emperors_rival");
		if (allies.contains({tag, pope}))
			italian.ties.insert("popes_ally");
		if (friends.contains({tag, pope}))
			italian.ties.insert("popes_friend");
		if (rivals.contains({tag, pope}))
			italian.ties.insert("popes_rival");
		if (details.governmentType == "theocracy")
			italian.ties.insert("theocracy");
		italy.emplace_back(italian);
	}
	return italy;
}

std::map<std::string, EU5::ItalianSide> EU5::DiplomacyManager::pickItalianSides(const std::vector<ItalianCountry>& italy,
	 const Configuration::GUELPHS guelphs,
	 const mappers::ItalianFactionMapper& weights)
{
	std::map<std::string, ItalianSide> sides;
	if (guelphs == Configuration::GUELPHS::None)
		return sides;
	for (const auto& italian: italy)
	{
		auto side = ItalianSide::Neutral;
		if (italian.thePope)
			side = ItalianSide::Guelph; // EU5 never lets PAP leave the Guelphs, and its scripts expect it there.
		else if (guelphs == Configuration::GUELPHS::VanillaLand)
		{
			// The faction most of its old-faction land belonged to; neutral on a tie, or with none of it (Sicily, Venice in 1337).
			if (italian.vanillaGuelphLand > italian.vanillaGhibellineLand)
				side = ItalianSide::Guelph;
			else if (italian.vanillaGhibellineLand > italian.vanillaGuelphLand)
				side = ItalianSide::Ghibelline;
		}
		else if (guelphs == Configuration::GUELPHS::Empire)
			side = italian.hreMember ? ItalianSide::Ghibelline : ItalianSide::Guelph;
		else if (guelphs == Configuration::GUELPHS::Politics)
		{
			const auto score = weights.score(italian.ties);
			if (score >= weights.getThreshold())
				side = ItalianSide::Ghibelline;
			else if (score <= -weights.getThreshold())
				side = ItalianSide::Guelph;
		}
		if (side != ItalianSide::Neutral)
			sides.emplace(italian.tag, side);
	}
	return sides;
}

std::string EU5::DiplomacyManager::pickFactionLeader(const std::vector<ItalianCountry>& italy,
	 const std::map<std::string, ItalianSide>& sides,
	 const ItalianSide side)
{
	// EU5 re-scores the leader by tax base every month; until then, the biggest who may lead.
	std::string leader;
	auto leaderSize = -1;
	for (const auto& italian: italy)
	{
		const auto& sideItr = sides.find(italian.tag);
		if (sideItr == sides.end() || sideItr->second != side || !italian.catholic || italian.subject)
			continue;
		if (italian.locations > leaderSize)
		{
			leader = italian.tag;
			leaderSize = italian.locations;
		}
	}
	return leader;
}

void EU5::DiplomacyManager::importItalianFactions(const std::map<std::string, std::shared_ptr<Country>>& countries,
	 const RegionManager& regionManager,
	 const std::map<std::string, std::string>& religionGroups,
	 const std::map<std::string, ItalianSide>& vanillaFactionLand,
	 const Configuration::GUELPHS guelphs,
	 const mappers::ItalianFactionMapper& weights)
{
	if (guelphs == Configuration::GUELPHS::None)
		return;
	Log(LogLevel::Info) << "-> Choosing sides between Pope and Emperor in Italy.";
	const auto italy = surveyItaly(countries, regionManager, religionGroups, vanillaFactionLand);
	const auto sides = pickItalianSides(italy, guelphs, weights);
	for (const auto& italian: italy)
	{
		const auto& side = sides.find(italian.tag);
		std::string ties;
		for (const auto& tie: italian.ties)
			ties += " " + tie;
		Log(LogLevel::Debug) << italian.tag << ": "
								  << (side == sides.end() ? "neutral" : side->second == ItalianSide::Guelph ? "Guelph" : "Ghibelline") << " (vanilla land "
								  << italian.vanillaGuelphLand << " Guelph, " << italian.vanillaGhibellineLand << " Ghibelline; ties" << ties
								  << "; score " << weights.score(italian.ties) << ")";
	}

	for (const auto& [type, side, name]: {std::tuple{"guelphs_io", ItalianSide::Guelph, "Guelphs"}, std::tuple{"ghibellines_io", ItalianSide::Ghibelline, "Ghibellines"}})
	{
		InternationalOrganization faction;
		faction.type = type;
		faction.creationDate = date("1125.5.23"); // vanilla's
		for (const auto& italian: italy)
			if (const auto& sideItr = sides.find(italian.tag); sideItr != sides.end() && sideItr->second == side)
				faction.members.emplace_back(italian.tag);
		if (faction.members.empty())
		{
			Log(LogLevel::Info) << "<> Nobody in Italy is of the " << name << ".";
			continue;
		}
		faction.leader = pickFactionLeader(italy, sides, side);
		Log(LogLevel::Info) << "<> " << faction.members.size() << " " << name << ", led by " << (faction.leader.empty() ? std::string("nobody") : faction.leader) << ".";
		internationalOrganizations.emplace_back(faction);
	}
}
