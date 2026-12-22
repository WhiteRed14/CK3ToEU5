#include "CommonFunctions.h"
#include "DiscoveryManager/DiscoveryManager.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
using testing::ElementsAre;
using testing::Pair;
using testing::UnorderedElementsAre;

namespace
{
std::map<std::string, EU5::VanillaCountry> prepareVanillaCountries()
{
	std::map<std::string, EU5::VanillaCountry> countries;

	std::stringstream sweden;
	sweden << "own_control_core = { stockholm uppsala }\n";
	sweden << "include = \"catholic_monarchy\"\n"; // not about discovery at all
	sweden << "include = \"expl_scandinavia\"\n";
	sweden << "discovered_areas = { labrador_sea_area }\n";
	countries.emplace("SWE", EU5::VanillaCountry(sweden));

	std::stringstream novgorod;
	novgorod << "own_control_core = { novgorod }\n";
	novgorod << "include = \"expl_novgorod\"\n";
	countries.emplace("NOV", EU5::VanillaCountry(novgorod));

	std::stringstream ignorant;
	ignorant << "own_control_core = { nowhere }\n";
	countries.emplace("IGN", EU5::VanillaCountry(ignorant));

	return countries;
}

EU5::RegionManager prepareRegions()
{
	EU5::RegionManager regionManager;
	std::stringstream input;
	input << "europe = { western_europe = { scandinavian_region = { svealand_area = { uppland_province = { stockholm uppsala } } } } ";
	input << "eastern_europe = { russian_region = { novgorod_area = { novgorod_province = { novgorod } } } } }\n";
	regionManager.loadRegions(input);
	return regionManager;
}
} // namespace

TEST(EU5World_DiscoveryManagerTests, vanillaCountriesKnowTheirTemplatesAndLists)
{
	const auto countries = prepareVanillaCountries();

	EXPECT_THAT(countries.at("SWE").getDiscovery().templates, testing::ElementsAre("expl_scandinavia"));
	EXPECT_THAT(countries.at("SWE").getDiscovery().lists.at("discovered_areas"), testing::ElementsAre("labrador_sea_area"));
	EXPECT_TRUE(countries.at("IGN").getDiscovery().empty());

	// We only read them, they still go out with the rest, verbatim: both includes and the list. Locations are kept apart.
	EXPECT_EQ(3, countries.at("SWE").getItems().size());
}

TEST(EU5World_DiscoveryManagerTests, CK3RealmLearnsFromWhoeverHeldItsCapital)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());

	const auto& discovery = discoveryManager.getDiscovery({"stockholm", "novgorod"}, "stockholm", Configuration::DISCOVEREDBY::Vanilla);

	EXPECT_THAT(discovery.templates, testing::ElementsAre("expl_scandinavia"));
	EXPECT_THAT(discovery.lists.at("discovered_areas"), testing::ElementsAre("labrador_sea_area"));
}

TEST(EU5World_DiscoveryManagerTests, withoutAKnowingCapitalAllFormerOwnersAreAsked)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());

	// The capital's vanilla owner knew nothing, so the realm knows what Sweden and Novgorod knew, together.
	const auto& discovery = discoveryManager.getDiscovery({"uppsala", "novgorod", "nowhere"}, "nowhere", Configuration::DISCOVEREDBY::Vanilla);

	EXPECT_THAT(discovery.templates, testing::ElementsAre("expl_novgorod", "expl_scandinavia"));
}

TEST(EU5World_DiscoveryManagerTests, landsNobodyHeldTeachNothing)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());

	EXPECT_TRUE(discoveryManager.getDiscovery({"atlantis"}, "atlantis", Configuration::DISCOVEREDBY::Vanilla).empty());
}

TEST(EU5World_DiscoveryManagerTests, dynamicDiscoveryAddsAllOfCK3sMap)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());
	discoveryManager.loadCK3Map({"stockholm", "novgorod", "atlantis"}, prepareRegions()); // atlantis is not on EU5's map

	const auto& discovery = discoveryManager.getDiscovery({"stockholm"}, "stockholm", Configuration::DISCOVEREDBY::Dynamic);

	EXPECT_THAT(discoveryManager.getCK3Regions(), testing::ElementsAre("russian_region", "scandinavian_region"));
	EXPECT_THAT(discovery.templates, testing::ElementsAre("expl_scandinavia"));
	EXPECT_THAT(discovery.lists.at("discovered_regions"), testing::ElementsAre("russian_region", "scandinavian_region"));
	EXPECT_THAT(discovery.lists.at("discovered_areas"), testing::ElementsAre("labrador_sea_area", "svealand_area"));
}

TEST(EU5World_DiscoveryManagerTests, aRealmKnowsItsOwnLandsWhateverItsPredecessorsKnew)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());
	discoveryManager.loadCK3Map({"stockholm", "novgorod", "nowhere"}, prepareRegions());

	// Sweden held the capital and knew of Scandinavia and Labrador, not of Novgorod.
	const auto& discovery = discoveryManager.getDiscovery({"stockholm", "novgorod"}, "stockholm", Configuration::DISCOVEREDBY::Vanilla);
	EXPECT_THAT(discovery.lists.at("discovered_areas"), testing::ElementsAre("labrador_sea_area", "novgorod_area", "svealand_area"));

	// Lands EU5's map has no area for teach nothing.
	EXPECT_TRUE(discoveryManager.getDiscovery({"nowhere"}, "nowhere", Configuration::DISCOVEREDBY::Vanilla).empty());
}

TEST(EU5World_DiscoveryManagerTests, vanillaDiscoveryIgnoresCK3sMap)
{
	EU5::DiscoveryManager discoveryManager;
	discoveryManager.loadVanillaDiscovery(prepareVanillaCountries());
	discoveryManager.loadCK3Map({"stockholm", "novgorod"}, prepareRegions());

	const auto& discovery = discoveryManager.getDiscovery({"stockholm"}, "stockholm", Configuration::DISCOVEREDBY::Vanilla);

	EXPECT_FALSE(discovery.lists.contains("discovered_regions"));
}

// Fork (plan 7): discoveredBy 3-6.

namespace
{
std::vector<EU5::Agreement> prepareAgreements()
{
	return {
		 EU5::Agreement{"dependency", "FRA", "BUR", "vassal"},
		 EU5::Agreement{"dependency", "FRA", "BRI", "tributary"},
		 EU5::Agreement{"scripted_mutual", "FRA", "CAS", "", std::nullopt, "alliance"},
		 EU5::Agreement{"scripted_mutual", "ENG", "POR", "", std::nullopt, "royal_marriage"}, // not an alliance: no tie
	};
}
} // namespace

TEST(EU5World_DiscoveryManagerTests, overlordsSubjectsAndAlliesAreConnected)
{
	const auto partners = EU5::DiscoveryManager::mapPartners(prepareAgreements(), {}, {}, {}, false);

	EXPECT_THAT(partners.at("FRA"), UnorderedElementsAre("BUR", "BRI", "CAS"));
	EXPECT_THAT(partners.at("BUR"), UnorderedElementsAre("FRA", "BRI")); // the overlord and its other subject
	EXPECT_THAT(partners.at("CAS"), UnorderedElementsAre("FRA"));
	EXPECT_FALSE(partners.contains("ENG"));
}

TEST(EU5World_DiscoveryManagerTests, withLeadersOnlySubjectsDontLearnEachOther)
{
	const auto partners = EU5::DiscoveryManager::mapPartners(prepareAgreements(), {}, {}, {}, true);

	EXPECT_THAT(partners.at("FRA"), UnorderedElementsAre("BUR", "BRI", "CAS"));
	EXPECT_THAT(partners.at("BUR"), UnorderedElementsAre("FRA"));
}

TEST(EU5World_DiscoveryManagerTests, warsConnectBothSides)
{
	EU5::War war;
	war.attackers = {EU5::WarParticipant{"ENG"}, EU5::WarParticipant{"GAS"}};
	war.defenders = {EU5::WarParticipant{"FRA"}, EU5::WarParticipant{"BUR"}};

	const auto everyone = EU5::DiscoveryManager::mapPartners({}, {war}, {}, {}, false);
	EXPECT_THAT(everyone.at("GAS"), UnorderedElementsAre("ENG", "FRA", "BUR"));

	const auto leaders = EU5::DiscoveryManager::mapPartners({}, {war}, {}, {}, true);
	EXPECT_THAT(leaders.at("GAS"), UnorderedElementsAre("ENG", "FRA"));
	EXPECT_THAT(leaders.at("ENG"), UnorderedElementsAre("GAS", "FRA", "BUR"));
}

TEST(EU5World_DiscoveryManagerTests, empireMembersAreConnectedButNotTheChurch)
{
	EU5::InternationalOrganization hre;
	hre.type = "hre";
	hre.leader = "BOH";
	hre.members = {"BOH", "SAX", "BAV"};
	EU5::InternationalOrganization church;
	church.type = "catholic_church";
	church.leader = "PAP";
	church.members = {"PAP", "FRA", "SAX"};

	const auto everyone = EU5::DiscoveryManager::mapPartners({}, {}, {hre, church}, {}, false);
	EXPECT_THAT(everyone.at("SAX"), UnorderedElementsAre("BOH", "BAV"));
	EXPECT_FALSE(everyone.contains("PAP"));

	const auto leaders = EU5::DiscoveryManager::mapPartners({}, {}, {hre, church}, {}, true);
	EXPECT_THAT(leaders.at("SAX"), UnorderedElementsAre("BOH"));
	EXPECT_THAT(leaders.at("BOH"), UnorderedElementsAre("SAX", "BAV"));
}

TEST(EU5World_DiscoveryManagerTests, familiesAreConnectedEvenWithLeadersOnly)
{
	const auto partners = EU5::DiscoveryManager::mapPartners({}, {}, {}, {{"ARA", "HUN"}}, true);

	EXPECT_THAT(partners.at("ARA"), ElementsAre("HUN"));
	EXPECT_THAT(partners.at("HUN"), ElementsAre("ARA"));
}

TEST(EU5World_DiscoveryManagerTests, familyTiesAreFound)
{
	// 1 rules POL and MAZ; 2, his wife, rules BOH; 3, his son, rules SIL; 4, his daughter, rules HUN; 5 rules nothing and is
	// the father of 6 (ruling CRO) and 7 (ruling SER). 8 rules ARA and is nobody's kin here.
	const std::map<long long, std::set<std::string>> rulerTags = {{1, {"POL", "MAZ"}}, {2, {"BOH"}}, {3, {"SIL"}}, {4, {"HUN"}}, {6, {"CRO"}}, {7, {"SER"}}, {8, {"ARA"}}};
	const std::map<long long, long long> spouses = {{1, 2}, {8, 99}};
	const std::map<long long, std::vector<long long>> children = {{1, {3, 4}}, {5, {6, 7}}};

	const auto ties = EU5::DiscoveryManager::findFamilyTies(rulerTags, spouses, children);

	EXPECT_THAT(ties,
		 UnorderedElementsAre(Pair("MAZ", "POL"), // one ruler
			  Pair("BOH", "POL"),
			  Pair("BOH", "MAZ"), // spouses
			  Pair("POL", "SIL"),
			  Pair("MAZ", "SIL"),
			  Pair("HUN", "POL"),
			  Pair("HUN", "MAZ"), // parent and children
			  Pair("HUN", "SIL"),
			  Pair("CRO", "SER"))); // siblings
}

TEST(EU5World_DiscoveryManagerTests, areasWithinCountSteps)
{
	// a - b - c - d, and e off on its own
	const std::map<std::string, std::set<std::string>> neighbours = {{"a", {"b"}}, {"b", {"a", "c"}}, {"c", {"b", "d"}}, {"d", {"c"}}};

	EXPECT_THAT(EU5::DiscoveryManager::areasWithin({"a"}, 0, neighbours), ElementsAre("a"));
	EXPECT_THAT(EU5::DiscoveryManager::areasWithin({"a"}, 2, neighbours), ElementsAre("a", "b", "c"));
	EXPECT_THAT(EU5::DiscoveryManager::areasWithin({"a", "d"}, 1, neighbours), ElementsAre("a", "b", "c", "d"));
	EXPECT_THAT(EU5::DiscoveryManager::areasWithin({"e"}, 5, neighbours), ElementsAre("e"));
}

TEST(EU5World_DiscoveryManagerTests, rangesComeByRank)
{
	EU5::DiscoveryManager discoveryManager;
	EXPECT_EQ(1, discoveryManager.getRange("rank_kingdom")); // nothing loaded

	std::stringstream input;
	input << "rank_county = 1 rank_kingdom = 3 rank_empire = -2 default = 2\n";
	discoveryManager.loadRanges(input);

	EXPECT_EQ(1, discoveryManager.getRange("rank_county"));
	EXPECT_EQ(3, discoveryManager.getRange("rank_kingdom"));
	EXPECT_EQ(0, discoveryManager.getRange("rank_empire"));
	EXPECT_EQ(2, discoveryManager.getRange("rank_duchy"));
}

TEST(EU5World_DiscoveryManagerTests, touchingLocationsMakeTouchingAreas)
{
	EU5::DiscoveryManager discoveryManager;
	const auto regionManager = prepareRegions();
	// stockholm and uppsala share svealand_area; novgorod is novgorod_area; nowhere has no area.
	const std::map<std::string, std::set<std::string>> neighbours = {{"stockholm", {"uppsala", "novgorod", "nowhere"}},
		 {"uppsala", {"stockholm"}},
		 {"novgorod", {"stockholm"}}};
	discoveryManager.loadAreaNeighbours(neighbours, regionManager);

	EXPECT_THAT(discoveryManager.getAreaNeighbours(),
		 UnorderedElementsAre(Pair("svealand_area", ElementsAre("novgorod_area")), Pair("novgorod_area", ElementsAre("svealand_area"))));
	discoveryManager.loadCK3Map({"stockholm", "novgorod"}, regionManager);
	EXPECT_THAT(discoveryManager.getAreas({"stockholm", "nowhere"}), ElementsAre("svealand_area"));
	EXPECT_THAT(discoveryManager.getAreasWithin({"svealand_area"}, 1), ElementsAre("novgorod_area", "svealand_area"));
}
