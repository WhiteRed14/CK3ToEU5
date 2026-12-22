#include "CharacterManager/CK3Character.h"
#include "Color.h"
#include "ConfederationManager/ConfederationManager.h"
#include "CountryManager/EU5Country.h"
#include "CountyManager/CountyDetail.h"
#include "DiplomacyManager/DiplomacyManager.h"
#include "MilitaryManager/MilitaryManager.h"
#include "TitleManager/Title.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <ranges>

TEST(EU5World_DiplomacyManagerTests, aFreeRealmCanBecomeASubject)
{
	EXPECT_TRUE(EU5::DiplomacyManager::canBecomeSubject("BUR", "FRA", {}));
}

TEST(EU5World_DiplomacyManagerTests, nobodyIsTheirOwnOverlord)
{
	EXPECT_FALSE(EU5::DiplomacyManager::canBecomeSubject("FRA", "FRA", {}));
	EXPECT_FALSE(EU5::DiplomacyManager::canBecomeSubject("FRA", "", {}));
}

TEST(EU5World_DiplomacyManagerTests, oneOverlordIsEnough)
{
	EXPECT_FALSE(EU5::DiplomacyManager::canBecomeSubject("BUR", "ENG", {{"BUR", "FRA"}}));
}

TEST(EU5World_DiplomacyManagerTests, noOverlordAnswersToItsOwnSubject)
{
	// FRA over BUR over NEV: NEV can't make FRA its tributary.
	EXPECT_FALSE(EU5::DiplomacyManager::canBecomeSubject("FRA", "NEV", {{"BUR", "FRA"}, {"NEV", "BUR"}}));
	EXPECT_TRUE(EU5::DiplomacyManager::canBecomeSubject("ENG", "NEV", {{"BUR", "FRA"}, {"NEV", "BUR"}}));
}

namespace
{
std::shared_ptr<EU5::Country> makeRealm(const std::string& tag,
	 const long long rulerID,
	 const std::set<std::string>& locations,
	 const std::string& capital = "")
{
	std::stringstream characterInput;
	std::stringstream titleInput("key=k_" + tag);
	auto title = std::make_shared<CK3::Title>(titleInput, rulerID, commonItems::Color::Factory());
	title->setHolder(std::make_shared<CK3::Character>(characterInput, rulerID));
	auto country = std::make_shared<EU5::Country>(tag);
	country->setSourceTitle(title);
	country->setLocations(locations);
	country->getDetails().capital = capital;
	return country;
}

std::shared_ptr<CK3::Title> makeTitle(const long long ID, const std::shared_ptr<CK3::Title>& djLiege = nullptr)
{
	std::stringstream input;
	auto title = std::make_shared<CK3::Title>(input, ID, commonItems::Color::Factory());
	if (djLiege)
		title->setDJLiege(djLiege);
	return title;
}

// A war as the save has it: both sides' participants, and the casus belli naming who leads each.
CK3::War makeWar(const std::string& attackers, const std::string& defenders, const long long attacker, const long long defender)
{
	std::stringstream input;
	input << "attacker={ participants={ " << attackers << " } } defender={ participants={ " << defenders << " } } ";
	input << "casus_belli={ attacker=" << attacker << " defender=" << defender << " }";
	return CK3::War(input);
}
} // namespace

TEST(EU5World_DiplomacyManagerTests, warSidesAreLeaderThenSubjectsAndAllies)
{
	// 13 rules nothing that made it.
	const auto sourceWar = makeWar("{ character=8 } { character=7 } { character=11 }", "{ character=12 } { character=9 } { character=13 }", 7, 9);
	const std::map<long long, std::string> characterTags{{7, "CAS"}, {8, "LEO"}, {9, "ARA"}, {11, "NAV"}, {12, "VAL"}};
	const std::map<std::string, std::string> overlords{{"LEO", "CAS"}, {"VAL", "ARA"}};

	const auto& war = EU5::DiplomacyManager::buildWar(sourceWar, characterTags, overlords);

	ASSERT_TRUE(war);
	EXPECT_THAT(war->attackers,
		 testing::ElementsAre(EU5::WarParticipant{"CAS", "Instigator", "", ""},
			  EU5::WarParticipant{"LEO", "Subject", "CAS", ""},
			  EU5::WarParticipant{"NAV", "Scripted", "CAS", "alliance"}));
	EXPECT_THAT(war->defenders, testing::ElementsAre(EU5::WarParticipant{"ARA", "Target", "", ""}, EU5::WarParticipant{"VAL", "Subject", "ARA", ""}));
}

TEST(EU5World_DiplomacyManagerTests, aRealmsOwnWarsStayInCK3)
{
	const auto rebellion = makeWar("{ character=8 }", "{ character=7 }", 8, 7);
	EXPECT_FALSE(EU5::DiplomacyManager::buildWar(rebellion, {{7, "CAS"}, {8, "LEO"}}, {{"LEO", "CAS"}}));

	// Two rulers of one realm, one on each side: that realm fights neither, and here nobody is left to attack.
	const auto split = makeWar("{ character=7 }", "{ character=9 } { character=17 }", 7, 9);
	EXPECT_FALSE(EU5::DiplomacyManager::buildWar(split, {{7, "CAS"}, {9, "ARA"}, {17, "CAS"}}, {}));

	// Nobody of the attackers is a country.
	const auto landless = makeWar("{ character=5 }", "{ character=9 }", 5, 9);
	EXPECT_FALSE(EU5::DiplomacyManager::buildWar(landless, {{9, "ARA"}}, {}));
}

TEST(EU5World_DiplomacyManagerTests, truceMonthsAreWholeMonthsLeft)
{
	EXPECT_EQ(0, EU5::DiplomacyManager::monthsLeft(date("1326.1.12"), date("1326.1.12")));
	EXPECT_EQ(0, EU5::DiplomacyManager::monthsLeft(date("1326.1.12"), date("1320.1.1")));
	EXPECT_EQ(1, EU5::DiplomacyManager::monthsLeft(date("1326.1.12"), date("1326.1.20")));
	EXPECT_EQ(26, EU5::DiplomacyManager::monthsLeft(date("1326.1.12"), date("1328.3.12")));
	EXPECT_EQ(25, EU5::DiplomacyManager::monthsLeft(date("1326.1.12"), date("1328.3.11")));
}

TEST(EU5World_DiplomacyManagerTests, warsTrucesAndAlliancesCarryOverBetweenRealms)
{
	// Castile wants the duchy of 200, which Aragon holds a county of; Navarre is Castile's ally. Portugal and Aragon have a truce,
	// Castile and Aragon one too, but they are at war now. Leon is Castile's vassal and allied to Portugal: it can't be.
	const auto duchy = makeTitle(200);
	const auto otherDuchy = makeTitle(300);
	const std::map<std::string, std::shared_ptr<CK3::Title>> sourceCounties{{"zaragoza", makeTitle(201, otherDuchy)},
		 {"valencia", makeTitle(202, duchy)},
		 {"lisboa", makeTitle(301, otherDuchy)}};
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CAS", makeRealm("CAS", 7, {"toledo"}, "toledo")},
		 {"ARA", makeRealm("ARA", 9, {"valencia", "zaragoza"}, "zaragoza")},
		 {"NAV", makeRealm("NAV", 11, {"pamplona"})},
		 {"POR", makeRealm("POR", 12, {"lisboa"}, "lisboa")},
		 {"LEO", makeRealm("LEO", 8, {"leon"})}};
	countries.at("LEO")->getSourceTitle()->setGeneratedLiege(countries.at("CAS")->getSourceTitle());

	CK3::MilitaryManager military;
	std::stringstream wars(
		 "active_wars={ 1={ attacker={ participants={ { character=7 } { character=11 } } } defender={ participants={ { character=9 } } } "
		 "start_date=1320.6.1 casus_belli={ targeted_titles={ 200 } attacker=7 defender=9 } } "
		 "2={ attacker={ participants={ { character=12 } } } defender={ participants={ { character=7 } } } start_date=1326.6.1 "
		 "casus_belli={ targeted_titles={ 999 } attacker=12 defender=7 } } }");
	std::stringstream relations(
		 "active_relations={ { first=7 second=11 alliances={ { allied_through_0=7 } } } { first=8 second=12 alliances={ { allied_through_0=8 } } } "
		 "{ first=12 second=9 truce_0={ date=1328.3.12 } } { first=7 second=9 truce_1={ date=1330.1.1 } } }");
	military.loadWars(wars);
	military.loadRelations(relations);

	EU5::DiplomacyManager diplomacy;
	diplomacy.importSubjects(countries, date("1337.4.1"));
	diplomacy.importWars(countries, military, sourceCounties, date("1326.1.12"), date("1337.4.1"));
	diplomacy.importAlliances(countries, military);
	diplomacy.importTruces(countries, military, date("1326.1.12"), date("1337.4.1"));

	ASSERT_EQ(2, diplomacy.getWars().size());
	const auto& conquest = diplomacy.getWars()[0];
	EXPECT_EQ("valencia", conquest.targetLocation);
	EXPECT_EQ(date("1331.6.1"), conquest.startDate); // eleven years on, like the start.
	EXPECT_EQ(date("1337.3.1"), conquest.actionDate);
	EXPECT_EQ(2, conquest.attackers.size());
	const auto& lateWar = diplomacy.getWars()[1];
	EXPECT_EQ("toledo", lateWar.targetLocation);		// nothing of 999 is Castile's, so its capital.
	EXPECT_EQ(date("1337.3.1"), lateWar.startDate); // it would start after the action; it can't.

	EXPECT_THAT(diplomacy.getAgreements(), testing::Contains(EU5::Agreement{"scripted_mutual", "CAS", "NAV", "", std::nullopt, "alliance"}));
	EXPECT_EQ(2, diplomacy.getAgreements().size()); // Leon's vassalage, Castile and Navarre.

	EXPECT_THAT(diplomacy.getTruces(), testing::ElementsAre(EU5::Truce{"ARA", "POR", date("1337.3.1"), 27}));
}

TEST(EU5World_DiplomacyManagerTests, aCatholicPopeLeadsTheCatholicChurch)
{
	const auto pope = makeRealm("PAP", 1, {"roma"}, "roma");
	pope->getSourceTitle()->setThePope();
	pope->getDetails().religion = "catholic";
	const auto france = makeRealm("FRA", 2, {"paris"}, "paris");
	france->getDetails().religion = "catholic";

	EU5::DiplomacyManager manager;
	manager.importCatholicChurch({{"FRA", france}, {"PAP", pope}});

	ASSERT_EQ(1, manager.getInternationalOrganizations().size());
	const auto& church = manager.getInternationalOrganizations()[0];
	EXPECT_EQ("catholic_church", church.type);
	EXPECT_EQ("PAP", church.leader);
	EXPECT_THAT(church.members, testing::ElementsAre("PAP")); // the game gathers the faithful itself
}

TEST(EU5World_DiplomacyManagerTests, noChurchWithoutAPopeOrUnderAPopeOfAnotherFaith)
{
	const auto france = makeRealm("FRA", 2, {"paris"}, "paris");
	france->getDetails().religion = "catholic";
	EU5::DiplomacyManager popeless;
	popeless.importCatholicChurch({{"FRA", france}});
	EXPECT_TRUE(popeless.getInternationalOrganizations().empty());

	// A player's pope who reformed the faith into something EU5 has no Church for.
	const auto pope = makeRealm("PAP", 1, {"roma"}, "roma");
	pope->getSourceTitle()->setThePope();
	pope->getDetails().religion = "ck3_reformed_papacy";
	EU5::DiplomacyManager reformed;
	reformed.importCatholicChurch({{"FRA", france}, {"PAP", pope}});
	EXPECT_TRUE(reformed.getInternationalOrganizations().empty());
}

TEST(EU5World_DiplomacyManagerTests, withoutACelestialEmperorTheFallbackCityDecides)
{
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"YUA", makeRealm("YUA", 1, {"dadu"})}, {"SNG", makeRealm("SNG", 2, {"shangyuan"})}};

	EU5::DiplomacyManager beijing;
	beijing.importMiddleKingdom(nullptr, countries, "dadu");
	ASSERT_EQ(1, beijing.getInternationalOrganizations().size());
	EXPECT_EQ("YUA", beijing.getInternationalOrganizations()[0].leader);

	EU5::DiplomacyManager nanjing;
	nanjing.importMiddleKingdom(nullptr, countries, "shangyuan");
	ASSERT_EQ(1, nanjing.getInternationalOrganizations().size());
	EXPECT_EQ("SNG", nanjing.getInternationalOrganizations()[0].leader);

	EU5::DiplomacyManager nobody;
	nobody.importMiddleKingdom(nullptr, countries);
	EXPECT_TRUE(nobody.getInternationalOrganizations().empty());
}

TEST(EU5World_DiplomacyManagerTests, tribalConfederationsKeepTheirTribes)
{
	// Confederation 1 has three tribes and a feudal member; confederation 2 would have only one tribe left; the league isn't one.
	std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"KIP", makeRealm("KIP", 1, {"a"})},
		 {"CUM", makeRealm("CUM", 2, {"b"})},
		 {"PEC", makeRealm("PEC", 3, {"c"})},
		 {"HUN", makeRealm("HUN", 4, {"d"})},
		 {"BUL", makeRealm("BUL", 5, {"e"})},
		 {"VEN", makeRealm("VEN", 6, {"f"})},
		 {"GEN", makeRealm("GEN", 7, {"g"})}};
	for (const auto& tag: {"KIP", "CUM", "PEC", "BUL", "VEN", "GEN"})
		countries.at(tag)->getDetails().governmentType = "tribe";
	countries.at("HUN")->getDetails().governmentType = "monarchy";

	std::stringstream input(
		 "database={ 1={ type=nomadic_confederation name=\"Cuman Confederation\" members={ 1 2 4 3 } } 2={ type=nomadic_confederation members={ 5 4 } } "
		 "3={ type=trade_league members={ 6 7 } } }");
	CK3::ConfederationManager confederationManager;
	confederationManager.loadConfederations(input, commonItems::Color::Factory());

	EU5::DiplomacyManager diplomacy;
	diplomacy.importTribalConfederations(confederationManager, countries, date("1337.4.1"));

	ASSERT_EQ(1, diplomacy.getInternationalOrganizations().size());
	const auto& confederation = diplomacy.getInternationalOrganizations()[0];
	EXPECT_EQ("tribal_confederation", confederation.type);
	EXPECT_THAT(confederation.members, testing::ElementsAre("KIP", "CUM", "PEC"));
	EXPECT_EQ(date("1337.4.1"), confederation.creationDate);
}

TEST(EU5World_DiplomacyManagerTests, rulersRivalriesFriendshipsAndGrudgesCarryOverBetweenTheirRealms)
{
	// Castile's king rivals Aragon's and befriends Navarre's; Portugal's king holds a grudge against Castile's. Leon is Castile's vassal
	// and its lord rivals Portugal's: a subject leaves rivalries to its overlord. Castile's king and his own steward (no realm) are
	// rivals too, which is nobody else's business.
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CAS", makeRealm("CAS", 7, {"toledo"})},
		 {"ARA", makeRealm("ARA", 9, {"zaragoza"})},
		 {"NAV", makeRealm("NAV", 11, {"pamplona"})},
		 {"POR", makeRealm("POR", 12, {"lisboa"})},
		 {"LEO", makeRealm("LEO", 8, {"leon"})}};
	countries.at("LEO")->getSourceTitle()->setGeneratedLiege(countries.at("CAS")->getSourceTitle());

	CK3::MilitaryManager military;
	std::stringstream opinions(
		 "active_opinions={ { owner=7 target=9 scripted_relations={ rival={ flags=\"AA==\" } } } "
		 "{ owner=11 target=7 scripted_relations={ best_friend={ } } } { owner=12 target=7 scripted_relations={ grudge={ } } } "
		 "{ owner=8 target=12 scripted_relations={ rival={ } } } { owner=7 target=99 scripted_relations={ rival={ } } } }");
	military.loadOpinions(opinions);
	std::stringstream rules(
		 "link = { eu5 = rival ck3 = rival ck3 = nemesis }\n"
		 "link = { eu5 = opinion_good_relations ck3 = friend ck3 = best_friend }\n"
		 "link = { eu5 = opinion_angry ck3 = grudge one_way = yes }\n");
	mappers::RelationMapper relationMapper;
	relationMapper.loadMappingRules(rules);

	EU5::DiplomacyManager diplomacy;
	diplomacy.importSubjects(countries, date("1337.4.1"));
	diplomacy.importRelations(countries, military, relationMapper);

	EXPECT_THAT(diplomacy.getRivalries(), testing::UnorderedElementsAre(EU5::Rivalry{"CAS", "ARA"}, EU5::Rivalry{"ARA", "CAS"}));
	EXPECT_THAT(diplomacy.getOpinions(),
		 testing::UnorderedElementsAre(EU5::Opinion{"NAV", "CAS", "opinion_good_relations"},
			  EU5::Opinion{"CAS", "NAV", "opinion_good_relations"},
			  EU5::Opinion{"POR", "CAS", "opinion_angry"}));
}

TEST(EU5World_DiplomacyManagerTests, theEmpireTakesVanillasLawsAndImperialAuthority)
{
	const auto emperor = makeRealm("BOH", 1, {"prague"});
	emperor->getSourceTitle()->setHREEmperor();
	const auto prince = makeRealm("BAV", 2, {"munich"});
	prince->getSourceTitle()->setInHRE();
	const auto outsider = makeRealm("FRA", 3, {"paris"});
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"BOH", emperor}, {"BAV", prince}, {"FRA", outsider}};
	std::stringstream vanillaInput("type = hre leader = UBV laws = { hre_religion_catholic no_golden_bull_policy } variables = { imperial_authority = 5 }");
	const EU5::VanillaBlock vanillaHRE(vanillaInput);

	EU5::DiplomacyManager manager;
	manager.importHRE(makeTitle(100), countries, vanillaHRE);

	ASSERT_EQ(1, manager.getInternationalOrganizations().size());
	const auto& hre = manager.getInternationalOrganizations()[0];
	EXPECT_EQ("hre", hre.type);
	EXPECT_EQ("BOH", hre.leader); // Ours, not vanilla's.
	EXPECT_THAT(hre.members, testing::UnorderedElementsAre("BOH", "BAV"));
	EXPECT_THAT(hre.laws, testing::ElementsAre("hre_religion_catholic", "no_golden_bull_policy"));
	EXPECT_THAT(hre.variables, testing::ElementsAre(std::pair<std::string, std::string>{"imperial_authority", "5"}));
}

TEST(EU5World_DiplomacyManagerTests, withoutAVanillaEmpireOursHasNoLawsOrVariables)
{
	const auto emperor = makeRealm("BOH", 1, {"prague"});
	emperor->getSourceTitle()->setHREEmperor();
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"BOH", emperor}};

	EU5::DiplomacyManager manager;
	manager.importHRE(makeTitle(100), countries, std::nullopt);

	ASSERT_EQ(1, manager.getInternationalOrganizations().size());
	EXPECT_TRUE(manager.getInternationalOrganizations()[0].laws.empty());
	EXPECT_TRUE(manager.getInternationalOrganizations()[0].variables.empty());
}

TEST(EU5World_DiplomacyManagerTests, theocraciesTakeTheArchbishopSeatsAndEveryoneSitsInTheSavesOrder)
{
	std::vector<std::shared_ptr<EU5::Country>> electorates;
	for (const auto& [tag, rulerID, government]: std::vector<std::tuple<std::string, long long, std::string>>{{"AAA", 1, "monarchy"},
				{"BBB", 2, "monarchy"},
				{"CCC", 3, "theocracy"},
				{"DDD", 4, "monarchy"},
				{"EEE", 5, "monarchy"},
				{"FFF", 6, "monarchy"},
				{"GGG", 7, "theocracy"}})
	{
		auto country = makeRealm(tag, rulerID, {});
		country->getDetails().governmentType = government;
		electorates.emplace_back(country);
	}

	// CK3 lists FFF first and AAA last: FFF gets a seat, AAA is the fifth monarchy and has none left.
	const auto& [electors, archbishopElectors] = EU5::DiplomacyManager::seatElectors(electorates, {6, 2, 7, 4, 5, 3, 1});

	EXPECT_THAT(electors, testing::ElementsAre("FFF", "BBB", "DDD", "EEE"));
	EXPECT_THAT(archbishopElectors, testing::ElementsAre("GGG", "CCC"));
}

TEST(EU5World_DiplomacyManagerTests, noMoreThanThreeArchbishopElectors)
{
	std::vector<std::shared_ptr<EU5::Country>> electorates;
	for (long long rulerID = 1; rulerID <= 4; ++rulerID)
	{
		auto country = makeRealm("TH" + std::to_string(rulerID), rulerID, {});
		country->getDetails().governmentType = "theocracy";
		electorates.emplace_back(country);
	}

	const auto& [electors, archbishopElectors] = EU5::DiplomacyManager::seatElectors(electorates, {1, 2, 3, 4});

	EXPECT_TRUE(electors.empty());
	EXPECT_THAT(archbishopElectors, testing::ElementsAre("TH1", "TH2", "TH3"));
}

TEST(EU5World_DiplomacyManagerTests, theBiggestTheocraciesTakeTheEmptyArchbishopSeats)
{
	std::vector<std::shared_ptr<EU5::Country>> members;
	for (const auto& [tag, government, locations]: std::vector<std::tuple<std::string, std::string, std::set<std::string>>>{{"ELE", "theocracy", {"a"}},
				{"SMA", "theocracy", {"b"}},
				{"BIG", "theocracy", {"c", "d", "e"}},
				{"MID", "theocracy", {"f", "g"}},
				{"EMP", "theocracy", {"h", "i", "j", "k"}},
				{"KIN", "monarchy", {"l", "m", "n", "o", "p"}}})
	{
		auto country = makeRealm(tag, 1, locations);
		country->getDetails().governmentType = government;
		members.emplace_back(country);
	}

	// ELE already sits. The emperor and the monarchy get no seat; BIG and MID outsize SMA.
	std::vector<std::string> archbishopElectors{"ELE"};
	EU5::DiplomacyManager::fillArchbishopSeats(archbishopElectors, members, "EMP");

	EXPECT_THAT(archbishopElectors, testing::ElementsAre("ELE", "BIG", "MID"));
}

TEST(EU5World_DiplomacyManagerTests, archbishopSeatsStayEmptyWithoutTheocracies)
{
	auto kingdom = makeRealm("KIN", 1, {"a"});
	kingdom->getDetails().governmentType = "monarchy";

	std::vector<std::string> archbishopElectors;
	EU5::DiplomacyManager::fillArchbishopSeats(archbishopElectors, {kingdom}, "EMP");

	EXPECT_TRUE(archbishopElectors.empty());
}

// hre_subjects: who joins the Empire besides its direct vassals.
namespace
{
EU5::HRELand land(const double share, const std::map<std::string, int>& areas)
{
	return EU5::HRELand{share, areas};
}
template <typename Map> std::vector<std::string> keysOf(const Map& map)
{
	const auto keys = map | std::views::keys;
	return {keys.begin(), keys.end()};
}
} // namespace

TEST(EU5World_DiplomacyManagerTests, withTheDefaultNobodyJoinsTheEmpire)
{
	const auto joiners = EU5::DiplomacyManager::pickHREJoiners({"BOH"},
		 {{"SLZ", "BOH"}},
		 {{"RUT", {"BOH"}}, {"BOH", {"RUT"}}},
		 {{"SLZ", land(1.0, {{"silesia_area", 3}})}, {"RUT", land(1.0, {{"kiev_area", 5}})}},
		 Configuration::HRESUBJECTS::Members);
	EXPECT_TRUE(joiners.empty());
}

TEST(EU5World_DiplomacyManagerTests, deJureSubjectsJoinWhenMostlyOnTheEmpiresLand)
{
	// SLZ is BOH's vassal on the Empire's land, OPP SLZ's vassal there too; MOR is BOH's vassal mostly outside; RUT is in personal
	// union with BOH, outside; POM, in union, inside. Exactly half is not "mostly".
	const auto joiners = EU5::DiplomacyManager::pickHREJoiners({"BOH"},
		 {{"SLZ", "BOH"}, {"OPP", "SLZ"}, {"MOR", "BOH"}, {"HLF", "BOH"}},
		 {{"BOH", {"RUT", "POM"}}, {"RUT", {"BOH", "POM"}}, {"POM", {"BOH", "RUT"}}},
		 {{"SLZ", land(0.8, {})}, {"OPP", land(1.0, {})}, {"MOR", land(0.2, {})}, {"HLF", land(0.5, {})}, {"RUT", land(0.0, {})},
			  {"POM", land(0.9, {})}},
		 Configuration::HRESUBJECTS::DeJure);
	EXPECT_EQ(3, joiners.size());
	EXPECT_EQ("a vassal of BOH", joiners.at("SLZ"));
	EXPECT_EQ("a vassal of SLZ", joiners.at("OPP"));
	EXPECT_EQ("in personal union with BOH", joiners.at("POM"));
}

TEST(EU5World_DiplomacyManagerTests, allSubjectsJoinWhereverTheirLandIs)
{
	// Tributaries aren't vassals and never come in: TRB isn't in the vassal list, as importHRE leaves tributaries out of it.
	const auto joiners = EU5::DiplomacyManager::pickHREJoiners({"BOH"},
		 {{"MOR", "BOH"}, {"OPP", "MOR"}},
		 {{"BOH", {"RUT"}}, {"RUT", {"BOH"}}},
		 {},
		 Configuration::HRESUBJECTS::AllSubjects);
	EXPECT_THAT(keysOf(joiners), testing::ElementsAre("MOR", "OPP", "RUT"));
}

TEST(EU5World_DiplomacyManagerTests, holesOnTheEmpiresLandInsideItAreFilled)
{
	// Brabant: BRA 3 locations, LUX 1, FRA 1, so the Empire holds 3 of 5: LUX, all on the Empire's land, joins. FRA is mostly
	// French. Then the Ardennes: LUX 2, MTZ 1, so with LUX in the Empire holds 2 of 3, and MTZ joins too. GEN is all Empire land
	// but nowhere near. MOR is all Empire land too, in an area where BRA holds 1 location of 5: scattered holdings don't make a hole.
	const auto joiners = EU5::DiplomacyManager::pickHREJoiners({"BRA"},
		 {},
		 {},
		 {{"BRA", land(1.0, {{"brabant_area", 3}, {"maghreb_area", 1}})},
			  {"LUX", land(1.0, {{"brabant_area", 1}, {"ardennes_area", 2}})},
			  {"MTZ", land(0.7, {{"ardennes_area", 1}})},
			  {"FRA", land(0.1, {{"brabant_area", 1}, {"ile_de_france_area", 5}})},
			  {"GEN", land(1.0, {{"liguria_area", 2}})},
			  {"MOR", land(1.0, {{"maghreb_area", 4}})}},
		 Configuration::HRESUBJECTS::DeJureHoles);
	EXPECT_THAT(keysOf(joiners), testing::ElementsAre("LUX", "MTZ"));
	EXPECT_EQ("mostly on the Empire's land, in an area the Empire holds", joiners.at("LUX"));
}

TEST(EU5World_DiplomacyManagerTests, theEmpiresLandIsWhereItsCountiesWere)
{
	const auto makeCounty = [](const long long ID, const bool empire) {
		std::stringstream input;
		auto county = std::make_shared<CK3::Title>(input, ID, commonItems::Color::Factory());
		auto detail = std::make_shared<CK3::CountyDetail>();
		if (empire)
			detail->setDeJureHRE();
		county->setCountyDetail(detail);
		return county;
	};
	const std::map<std::string, std::shared_ptr<CK3::Title>> sourceCounties{{"prague", makeCounty(1, true)},
		 {"brno", makeCounty(2, true)},
		 {"krakow", makeCounty(3, false)},
		 {"olomouc", makeCounty(4, true)}};
	std::stringstream regions(
		 "europe = { central_europe = { bohemia_region = { bohemia_area = { prague_province = { prague } } moravia_area = { brno_province = { brno "
		 "olomouc } } } poland_region = { lesser_poland_area = { krakow_province = { krakow } } } } }");
	EU5::RegionManager regionManager;
	regionManager.loadRegions(regions);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"BOH", makeRealm("BOH", 1, {"prague", "brno"})},
		 {"POL", makeRealm("POL", 2, {"krakow", "olomouc", "nowhere"})}};

	const auto survey = EU5::DiplomacyManager::surveyHRELand(countries, sourceCounties, regionManager);

	EXPECT_EQ(land(1.0, {{"bohemia_area", 1}, {"moravia_area", 1}}), survey.at("BOH"));
	EXPECT_DOUBLE_EQ(1.0 / 3.0, survey.at("POL").share); // nowhere has no county, so it isn't the Empire's land
	EXPECT_EQ((std::map<std::string, int>{{"lesser_poland_area", 1}, {"moravia_area", 1}}), survey.at("POL").areas);
}

TEST(EU5World_DiplomacyManagerTests, theEmpireTakesInSubjectsAndUnionsAsConfigured)
{
	// POL's ruler is the emperor and also rules RUT in personal union. SLZ was split off POL's realm as its vassal; MAZ is POL's
	// tributary. FRA is a stranger.
	const auto emperor = makeRealm("POL", 1, {"krakow"});
	emperor->getSourceTitle()->setHREEmperor();
	const auto unionCrown = makeRealm("RUT", 1, {"kiev"});
	const auto vassal = makeRealm("SLZ", 2, {"wroclaw"});
	vassal->getSourceTitle()->setGeneratedLiege(emperor->getSourceTitle());
	const auto outsider = makeRealm("FRA", 3, {"paris"});
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"POL", emperor}, {"RUT", unionCrown}, {"SLZ", vassal}, {"FRA", outsider}};

	EU5::DiplomacyManager asBefore;
	asBefore.importSubjects(countries, date("1337.4.1"));
	asBefore.importHRE(makeTitle(100), countries, std::nullopt);
	ASSERT_EQ(1, asBefore.getInternationalOrganizations().size());
	EXPECT_THAT(asBefore.getInternationalOrganizations()[0].members, testing::ElementsAre("POL"));

	EU5::DiplomacyManager allSubjects;
	allSubjects.importSubjects(countries, date("1337.4.1"));
	allSubjects.importHRE(makeTitle(100), countries, std::nullopt, Configuration::HRESUBJECTS::AllSubjects);
	ASSERT_EQ(1, allSubjects.getInternationalOrganizations().size());
	const auto& hre = allSubjects.getInternationalOrganizations()[0];
	EXPECT_THAT(hre.members, testing::ElementsAre("POL", "RUT", "SLZ"));
	EXPECT_THAT(hre.locations, testing::UnorderedElementsAre("krakow", "kiev", "wroclaw"));
	EXPECT_EQ("POL", hre.leader);

	// On the Empire's land only SLZ is; without a survey nobody passes the land test.
	EU5::DiplomacyManager deJure;
	deJure.importSubjects(countries, date("1337.4.1"));
	deJure.importHRE(makeTitle(100), countries, std::nullopt, Configuration::HRESUBJECTS::DeJure, {{"SLZ", EU5::HRELand{1.0, {}}}, {"RUT", EU5::HRELand{0.0, {}}}});
	EXPECT_THAT(deJure.getInternationalOrganizations()[0].members, testing::ElementsAre("POL", "SLZ"));
	EU5::DiplomacyManager noSurvey;
	noSurvey.importSubjects(countries, date("1337.4.1"));
	noSurvey.importHRE(makeTitle(100), countries, std::nullopt, Configuration::HRESUBJECTS::DeJure);
	EXPECT_THAT(noSurvey.getInternationalOrganizations()[0].members, testing::ElementsAre("POL"));
}

namespace
{
EU5::ItalianCountry italian(const std::string& tag, const std::set<std::string>& ties, const int guelphLand = 0, const int ghibellineLand = 0)
{
	EU5::ItalianCountry country;
	country.tag = tag;
	country.hreMember = ties.contains("hre_member");
	country.catholic = true;
	country.locations = 1;
	country.vanillaGuelphLand = guelphLand;
	country.vanillaGhibellineLand = ghibellineLand;
	country.ties = ties;
	return country;
}

mappers::ItalianFactionMapper italianWeights()
{
	std::stringstream input("threshold = 2 weights = { hre_member = 1 outside_hre = -1 emperors_ally = 2 popes_subject = -3 theocracy = -1 }");
	mappers::ItalianFactionMapper weights;
	weights.loadMappingRules(input);
	return weights;
}
} // namespace

TEST(EU5World_DiplomacyManagerTests, italianSidesFollowTheChosenRule)
{
	auto pope = italian("PAP", {"outside_hre", "theocracy"});
	pope.thePope = true;
	const std::vector italy{pope,
		 italian("MLO", {"hre_member", "emperors_ally"}, 1, 4),
		 italian("FLO", {"outside_hre"}, 3, 0),
		 italian("SPO", {"outside_hre", "popes_subject"}),
		 italian("SIC", {"hre_member"}, 2, 2)};
	const auto weights = italianWeights();
	using EU5::ItalianSide;

	EXPECT_TRUE(EU5::DiplomacyManager::pickItalianSides(italy, Configuration::GUELPHS::None, weights).empty());

	// Vanilla's land: most of it decides; none, or a tie, is neutral. The Pope is a Guelph however little land he has.
	EXPECT_EQ((std::map<std::string, ItalianSide>{{"PAP", ItalianSide::Guelph}, {"MLO", ItalianSide::Ghibelline}, {"FLO", ItalianSide::Guelph}}),
		 EU5::DiplomacyManager::pickItalianSides(italy, Configuration::GUELPHS::VanillaLand, weights));

	// The Empire against the rest; the Pope is a Guelph even as a member.
	EXPECT_EQ((std::map<std::string, ItalianSide>{{"PAP", ItalianSide::Guelph},
					  {"MLO", ItalianSide::Ghibelline},
					  {"FLO", ItalianSide::Guelph},
					  {"SPO", ItalianSide::Guelph},
					  {"SIC", ItalianSide::Ghibelline}}),
		 EU5::DiplomacyManager::pickItalianSides(italy, Configuration::GUELPHS::Empire, weights));

	// Politics: MLO 1 + 2 = 3, Ghibelline; FLO -1 and SIC +1 stay neutral; SPO -1 - 3 = -4, Guelph.
	EXPECT_EQ((std::map<std::string, ItalianSide>{{"PAP", ItalianSide::Guelph}, {"MLO", ItalianSide::Ghibelline}, {"SPO", ItalianSide::Guelph}}),
		 EU5::DiplomacyManager::pickItalianSides(italy, Configuration::GUELPHS::Politics, weights));
}

TEST(EU5World_DiplomacyManagerTests, theBiggestCatholicFreeMemberLeadsAFaction)
{
	auto big = italian("BIG", {});
	big.locations = 10;
	big.subject = true; // a subject may not lead
	auto orthodox = italian("ORT", {});
	orthodox.locations = 8;
	orthodox.catholic = false;
	auto middle = italian("MID", {});
	middle.locations = 5;
	auto alsoMiddle = italian("MIE", {});
	alsoMiddle.locations = 5;
	const std::vector italy{big, orthodox, middle, alsoMiddle};
	using EU5::ItalianSide;
	const std::map<std::string, ItalianSide> sides{{"BIG", ItalianSide::Guelph}, {"ORT", ItalianSide::Guelph}, {"MID", ItalianSide::Guelph}, {"MIE", ItalianSide::Guelph}};

	EXPECT_EQ("MID", EU5::DiplomacyManager::pickFactionLeader(italy, sides, ItalianSide::Guelph));
	EXPECT_EQ("", EU5::DiplomacyManager::pickFactionLeader(italy, sides, ItalianSide::Ghibelline));
}

TEST(EU5World_DiplomacyManagerTests, vanillaFactionLandIsWhatTheirMembersOwned)
{
	std::stringstream guelphInput("type = guelphs_io members = { NAP FLO ATI }");
	std::stringstream ghibellineInput("type = ghibellines_io members = { MLO ATI }");
	const std::map<std::string, std::set<std::string>> owned{{"NAP", {"naples"}}, {"MLO", {"milano", "pavia"}}, {"ATI", {"asti"}}, {"VEN", {"venezia"}}};

	const auto land = EU5::DiplomacyManager::mapVanillaFactionLand(EU5::VanillaBlock(guelphInput), EU5::VanillaBlock(ghibellineInput), owned);

	using EU5::ItalianSide;
	EXPECT_EQ((std::map<std::string, ItalianSide>{{"naples", ItalianSide::Guelph}, {"milano", ItalianSide::Ghibelline}, {"pavia", ItalianSide::Ghibelline}}), land);
}

TEST(EU5World_DiplomacyManagerTests, italyIsSurveyedAndItsFactionsFounded)
{
	// POL's ruler is the emperor and rules VEN too. MLO and VEN are HRE members; PAP is the Pope, with SPO its vassal; FLO stands
	// apart; the Muslim emir of Palermo can't join either side.
	std::stringstream regions(
		 "europe = { south_europe = { italy_region = { lombardy_area = { milano_province = { milano pavia } } tuscany_area = { florence_province = { "
		 "florence } } venetia_area = { venezia_province = { venezia } } latium_area = { roma_province = { roma viterbo orvieto spoleto } } "
		 "sicily_area = { palermo_province = { palermo } } } poland_region = { lesser_poland_area = { krakow_province = { krakow } } } } }");
	EU5::RegionManager regionManager;
	regionManager.loadRegions(regions);
	const auto realm = [](const std::string& tag, const long long id, const std::set<std::string>& locations, const std::string& capital, const std::string& religion) {
		auto country = makeRealm(tag, id, locations, capital);
		country->getDetails().religion = religion;
		country->getDetails().ruler = "ck3_" + std::to_string(id);
		country->getDetails().governmentType = "monarchy";
		return country;
	};
	const auto pol = realm("POL", 1, {"krakow"}, "krakow", "catholic");
	pol->getSourceTitle()->setHREEmperor();
	const auto ven = realm("VEN", 1, {"venezia"}, "venezia", "catholic");
	ven->getSourceTitle()->setInHRE();
	const auto mlo = realm("MLO", 2, {"milano", "pavia"}, "milano", "catholic");
	mlo->getSourceTitle()->setInHRE();
	const auto pap = realm("PAP", 3, {"roma", "viterbo", "orvieto"}, "roma", "catholic");
	pap->getSourceTitle()->setThePope();
	pap->getDetails().governmentType = "theocracy";
	const auto spo = realm("SPO", 4, {"spoleto"}, "spoleto", "catholic");
	spo->getSourceTitle()->setGeneratedLiege(pap->getSourceTitle());
	const auto flo = realm("FLO", 5, {"florence"}, "florence", "catholic");
	const auto pal = realm("PAL", 6, {"palermo"}, "palermo", "sunni");
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"POL", pol}, {"VEN", ven}, {"MLO", mlo}, {"PAP", pap}, {"SPO", spo}, {"FLO", flo}, {"PAL", pal}};
	const std::map<std::string, std::string> religionGroups{{"catholic", "christian"}, {"sunni", "muslim"}};
	using EU5::ItalianSide;
	const std::map<std::string, ItalianSide> vanillaLand{{"milano", ItalianSide::Ghibelline}, {"florence", ItalianSide::Guelph}};

	EU5::DiplomacyManager diplomacy;
	diplomacy.importSubjects(countries, date("1337.4.1"));
	diplomacy.importHRE(makeTitle(100), countries, std::nullopt);
	diplomacy.importCatholicChurch(countries);

	const auto italy = diplomacy.surveyItaly(countries, regionManager, religionGroups, vanillaLand);
	std::map<std::string, EU5::ItalianCountry> byTag;
	for (const auto& country: italy)
		byTag.emplace(country.tag, country);
	EXPECT_THAT(keysOf(byTag), testing::ElementsAre("FLO", "MLO", "PAP", "SPO", "VEN")); // not the emperor, not the emir
	EXPECT_TRUE(byTag.at("PAP").thePope);
	EXPECT_THAT(byTag.at("PAP").ties, testing::UnorderedElementsAre("outside_hre", "theocracy"));
	EXPECT_THAT(byTag.at("VEN").ties, testing::UnorderedElementsAre("hre_member", "emperors_ruler"));
	EXPECT_THAT(byTag.at("SPO").ties, testing::UnorderedElementsAre("outside_hre", "popes_subject"));
	EXPECT_TRUE(byTag.at("SPO").subject);
	EXPECT_EQ(1, byTag.at("MLO").vanillaGhibellineLand); // milano; pavia was nobody's
	EXPECT_EQ(1, byTag.at("FLO").vanillaGuelphLand);

	diplomacy.importItalianFactions(countries, regionManager, religionGroups, vanillaLand, Configuration::GUELPHS::Empire, mappers::ItalianFactionMapper());
	const auto& organizations = diplomacy.getInternationalOrganizations();
	ASSERT_EQ(4, organizations.size()); // the HRE, the Church, and the two factions
	EXPECT_EQ("guelphs_io", organizations[2].type);
	EXPECT_THAT(organizations[2].members, testing::ElementsAre("FLO", "PAP", "SPO"));
	EXPECT_EQ("PAP", organizations[2].leader);
	EXPECT_EQ("ghibellines_io", organizations[3].type);
	EXPECT_THAT(organizations[3].members, testing::ElementsAre("MLO", "VEN"));
	EXPECT_EQ("MLO", organizations[3].leader);

	// By vanilla's land: MLO held Ghibelline land, FLO Guelph land, VEN and SPO none.
	EU5::DiplomacyManager byLand;
	byLand.importHRE(makeTitle(100), countries, std::nullopt);
	byLand.importItalianFactions(countries, regionManager, religionGroups, vanillaLand, Configuration::GUELPHS::VanillaLand, mappers::ItalianFactionMapper());
	ASSERT_EQ(3, byLand.getInternationalOrganizations().size());
	EXPECT_THAT(byLand.getInternationalOrganizations()[1].members, testing::ElementsAre("FLO", "PAP"));
	EXPECT_THAT(byLand.getInternationalOrganizations()[2].members, testing::ElementsAre("MLO"));

	// Where vanilla's own Guelphs survive, ours give way.
	auto ours = byLand.getInternationalOrganizations();
	EXPECT_THAT(EU5::DiplomacyManager::yieldToVanillaFactions(ours, {"guelphs_io", "hre"}), testing::ElementsAre("guelphs_io"));
	ASSERT_EQ(2, ours.size());
	EXPECT_EQ("hre", ours[0].type); // other organizations are never touched
	EXPECT_EQ("ghibellines_io", ours[1].type);
}

// Fork (plan 6): who takes the Mandate, and who joins the Middle Kingdom.
using testing::ElementsAre;

TEST(EU5World_DiplomacyManagerTests, theStrongestTakesTheMandate)
{
	EXPECT_EQ("Y11", EU5::DiplomacyManager::pickMandateHolder({{"Y11", 136.0}, {"Y1K", 124.0}, {"Y1U", 120.0}}));
	EXPECT_EQ("AAA", EU5::DiplomacyManager::pickMandateHolder({{"BBB", 5.0}, {"AAA", 5.0}})); // a tie: first tag
	EXPECT_TRUE(EU5::DiplomacyManager::pickMandateHolder({{"AAA", 0.0}}).empty());
	EXPECT_TRUE(EU5::DiplomacyManager::pickMandateHolder({}).empty());
}

TEST(EU5World_DiplomacyManagerTests, theStrongestGoesBeforeTheFallbackCity)
{
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"YUA", makeRealm("YUA", 1, {"dadu"})}, {"SNG", makeRealm("SNG", 2, {"shangyuan"})}};

	EU5::DiplomacyManager strongest;
	strongest.importMiddleKingdom(nullptr, countries, "dadu", "SNG");
	ASSERT_EQ(1, strongest.getInternationalOrganizations().size());
	EXPECT_EQ("SNG", strongest.getInternationalOrganizations()[0].leader);

	EU5::DiplomacyManager unknown; // a tag that isn't a country is ignored
	unknown.importMiddleKingdom(nullptr, countries, "", "XXX");
	EXPECT_TRUE(unknown.getInternationalOrganizations().empty());
}

namespace
{
std::map<std::string, EU5::DiplomacyManager::MiddleKingdomCandidate> prepareCandidates()
{
	using Candidate = EU5::DiplomacyManager::MiddleKingdomCandidate;
	return {
		 {"SNG", Candidate{"east_china_region", "asia", true, "rank_empire", {"chinese_group"}, "folk_asian_group"}}, // the emperor
		 {"SHU", Candidate{"west_china_region", "asia", true, "rank_kingdom", {"chinese_group"}, "folk_asian_group"}},
		 {"MIN", Candidate{"south_china_region", "asia", false, "rank_duchy", {"chinese_group"}, "folk_asian_group"}}, // someone's subject
		 {"JIN", Candidate{"north_china_region", "asia", true, "rank_empire", {"tungusic_group"}, "folk_asian_group"}}, // an empire
		 {"WEI", Candidate{"north_china_region", "asia", true, "rank_kingdom", {"chinese_group"}, "folk_asian_group"}}, // at war with SNG
		 {"KOR", Candidate{"korea_region", "asia", true, "rank_kingdom", {"korean_group"}, "buddhist"}},
		 {"PER", Candidate{"persia_region", "asia", true, "rank_kingdom", {"iranian_group"}, "muslim"}},
		 {"TIB", Candidate{"tibet_region", "asia", true, "rank_kingdom", {"tibetan_group"}, "buddhist"}},
		 {"FRA", Candidate{"france_region", "europe", true, "rank_kingdom", {"french_group"}, "christian"}},
		 {"SIN", Candidate{"france_region", "europe", true, "rank_county", {"confucian_group"}, "christian"}}, // Chinese abroad
	};
}
} // namespace

TEST(EU5World_DiplomacyManagerTests, middleKingdomJoinersFollowTheChoice)
{
	const auto candidates = prepareCandidates();
	const std::set<std::string> atWar = {"WEI"};
	using enum Configuration::MIDDLEKINGDOM;

	EXPECT_TRUE(EU5::DiplomacyManager::pickMiddleKingdomJoiners("SNG", candidates, atWar, Subjects).empty());
	EXPECT_THAT(EU5::DiplomacyManager::pickMiddleKingdomJoiners("SNG", candidates, atWar, China), ElementsAre("SHU"));
	EXPECT_THAT(EU5::DiplomacyManager::pickMiddleKingdomJoiners("SNG", candidates, atWar, ChinaTributaries), ElementsAre("SHU"));
	EXPECT_THAT(EU5::DiplomacyManager::pickMiddleKingdomJoiners("SNG", candidates, atWar, EU5Rules), ElementsAre("KOR", "PER", "SHU", "SIN", "TIB"));
	EXPECT_THAT(EU5::DiplomacyManager::pickMiddleKingdomJoiners("SNG", candidates, {}, China), ElementsAre("SHU", "WEI"));
}

TEST(EU5World_DiplomacyManagerTests, middleKingdomGrowsAndTakesTribute)
{
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"SNG", makeRealm("SNG", 1, {"shangyuan"})}, {"SHU", makeRealm("SHU", 2, {"chengdu"})}};
	const auto candidates = prepareCandidates();

	EU5::DiplomacyManager members;
	members.importMiddleKingdom(nullptr, countries, "shangyuan");
	members.expandMiddleKingdom(candidates, Configuration::MIDDLEKINGDOM::China, date("1337.4.1"));
	ASSERT_EQ(1, members.getInternationalOrganizations().size());
	EXPECT_THAT(members.getInternationalOrganizations()[0].members, ElementsAre("SNG", "SHU", "WEI"));
	EXPECT_TRUE(members.getAgreements().empty());

	EU5::DiplomacyManager tributaries;
	tributaries.importMiddleKingdom(nullptr, countries, "shangyuan");
	tributaries.expandMiddleKingdom(candidates, Configuration::MIDDLEKINGDOM::ChinaTributaries, date("1337.4.1"));
	EXPECT_THAT(tributaries.getAgreements(),
		 ElementsAre(EU5::Agreement{"dependency", "SNG", "SHU", "tributary", date("1337.4.1")}, EU5::Agreement{"dependency", "SNG", "WEI", "tributary", date("1337.4.1")}));
	EXPECT_EQ("SNG", tributaries.getOverlords().at("SHU"));

	EU5::DiplomacyManager noEmperor; // nothing to grow
	noEmperor.expandMiddleKingdom(candidates, Configuration::MIDDLEKINGDOM::China, date("1337.4.1"));
	EXPECT_TRUE(noEmperor.getInternationalOrganizations().empty());
}
