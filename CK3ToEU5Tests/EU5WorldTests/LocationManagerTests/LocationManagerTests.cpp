#include "BuildingMapper/BuildingMapper.h"
#include "Color.h"
#include "CountryManager/EU5Country.h"
#include "LocationManager/LocationManager.h"
#include "ProvinceManager/CK3Province.h"
#include "TitleManager/Title.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(EU5World_LocationManagerTests, mostBaroniesTakeTheLocation)
{
	EXPECT_EQ("FRA", EU5::LocationManager::pickWinner({{"ENG", 1}, {"FRA", 3}, {"BUR", 2}}));
}

TEST(EU5World_LocationManagerTests, aTieGoesToTheFirstTagSoEveryRunAgrees)
{
	EXPECT_EQ("BUR", EU5::LocationManager::pickWinner({{"FRA", 2}, {"BUR", 2}}));
}

TEST(EU5World_LocationManagerTests, noVotesNoWinner)
{
	EXPECT_FALSE(EU5::LocationManager::pickWinner({}));
	EXPECT_FALSE(EU5::LocationManager::pickWinner({{"FRA", 0}}));
}

namespace
{
// A county of baronies, each sitting on one CK3 province.
std::shared_ptr<CK3::Title> makeCounty(const std::string& name, const std::vector<int>& provinceIDs)
{
	std::stringstream countyInput("key=" + name);
	auto county = std::make_shared<CK3::Title>(countyInput, 100 + provinceIDs.front(), commonItems::Color::Factory());
	std::map<long long, std::shared_ptr<CK3::Title>> baronies;
	for (const auto provinceID: provinceIDs)
	{
		std::stringstream baronyInput("key=b_" + std::to_string(provinceID));
		auto barony = std::make_shared<CK3::Title>(baronyInput, provinceID, commonItems::Color::Factory());
		std::stringstream provinceInput;
		barony->setProvince(std::make_shared<CK3::Province>(provinceInput, provinceID));
		baronies.emplace(provinceID, barony);
	}
	county->setDJVassals(baronies);
	return county;
}

std::shared_ptr<EU5::Country> makeRealm(const std::string& tag, const std::vector<std::shared_ptr<CK3::Title>>& counties)
{
	std::stringstream titleInput("key=k_" + tag);
	auto title = std::make_shared<CK3::Title>(titleInput, 0, commonItems::Color::Factory());
	std::map<std::string, std::shared_ptr<CK3::Title>> ownedCounties;
	for (const auto& county: counties)
		ownedCounties.emplace(county->getName(), county);
	title->setOwnedDFCounties(ownedCounties);
	auto country = std::make_shared<EU5::Country>(tag);
	country->setSourceTitle(title);
	return country;
}
} // namespace

TEST(EU5World_LocationManagerTests, aLocationGoesToTheRealmWithMostBaroniesOnItAndRemembersWhereItCameFrom)
{
	// Paris is three French baronies, of two counties, and an English one. Rouen is English. Province 7 lies under the Channel,
	// province 8 on a location EU5 doesn't have, and province 9 maps nowhere.
	std::stringstream mappings;
	mappings << "0.0.0 = {\n";
	mappings << "	link = { ck3 = 1 ck3 = 2 ck3 = 3 ck3 = 4 eu5 = paris }\n";
	mappings << "	link = { ck3 = 5 eu5 = rouen }\n";
	mappings << "	link = { ck3 = 7 eu5 = english_channel }\n";
	mappings << "	link = { ck3 = 8 eu5 = atlantis }\n";
	mappings << "}";
	mappers::ProvinceMapper provinceMapper;
	provinceMapper.loadProvinceMappings(mappings);
	EU5::RegionManager regions;
	std::stringstream regionInput(
		 "europe = { western_europe = { france_region = { ile_de_france_area = { paris_province = { paris rouen english_channel } } } } }");
	regions.loadRegions(regionInput);
	EU5::DefaultMapParser defaultMap;
	std::stringstream defaultMapInput("sea_zones = { english_channel }");
	defaultMap.loadDefaultMap(defaultMapInput);

	const auto france = makeRealm("FRA", {makeCounty("c_paris", {1, 2}), makeCounty("c_vexin", {3, 7, 8, 9})});
	const auto england = makeRealm("ENG", {makeCounty("c_rouen", {4, 5})});
	EU5::LocationManager manager;
	manager.assignLocations({{"ENG", england}, {"FRA", france}}, provinceMapper, regions, defaultMap);

	EXPECT_THAT(manager.getLocations(), testing::UnorderedElementsAre(testing::Key("paris"), testing::Key("rouen")));
	EXPECT_EQ("FRA", manager.getLocations().at("paris")->getOwner());
	EXPECT_THAT(manager.getLocations().at("paris")->getSourceProvinces(), testing::UnorderedElementsAre(1, 2, 3)); // the winner's only
	EXPECT_EQ("c_paris", manager.getSourceCounty("paris")->getName());															// two baronies to Vexin's one
	EXPECT_EQ("ENG", manager.getLocations().at("rouen")->getOwner());
	EXPECT_FALSE(manager.getSourceCounty("english_channel"));
	EXPECT_THAT(france->getLocations(), testing::ElementsAre("paris"));
	EXPECT_THAT(england->getLocations(), testing::ElementsAre("rouen"));
}

TEST(EU5World_LocationManagerTests, vanillaPeopleTakeCK3sCultureAndFaith)
{
	std::stringstream input;
	input << "define_pop = { type = burghers size = 0.910 culture = swedish religion = catholic }\n";
	input << "define_pop = { type = burghers size = 0.740 culture = holsatian religion = catholic }\n";
	input << "define_pop = { type = peasants size = 18.5 culture = swedish religion = catholic }\n";
	const EU5::VanillaBlock vanillaPops(input);

	const auto& pops = EU5::LocationManager::convertPops(vanillaPops, "norse", "norse_pagan");

	ASSERT_EQ(2, pops.size());
	EXPECT_EQ("burghers", pops[0].type);
	EXPECT_NEAR(1.65, pops[0].size, 0.0001); // two cultures of burghers are one now
	EXPECT_EQ("norse", pops[0].culture);
	EXPECT_EQ("norse_pagan", pops[0].religion);
	EXPECT_EQ("peasants", pops[1].type);
	EXPECT_NEAR(18.5, pops[1].size, 0.0001);
}

TEST(EU5World_LocationManagerTests, unmappedCultureKeepsVanillasPeople)
{
	std::stringstream input;
	input << "define_pop = { type = burghers size = 0.9 culture = swedish religion = catholic }\n";
	input << "define_pop = { type = burghers size = 0.7 culture = holsatian religion = catholic }\n";
	const EU5::VanillaBlock vanillaPops(input);

	const auto& pops = EU5::LocationManager::convertPops(vanillaPops, "", "norse_pagan");

	ASSERT_EQ(2, pops.size());
	EXPECT_EQ("swedish", pops[0].culture);
	EXPECT_EQ("holsatian", pops[1].culture);
	EXPECT_EQ("norse_pagan", pops[1].religion);
}

TEST(EU5World_LocationManagerTests, brokenPopsAreSkipped)
{
	std::stringstream input;
	input << "define_pop = { type = burghers size = lots culture = swedish religion = catholic }\n";
	input << "define_pop = { size = 1 culture = swedish religion = catholic }\n";
	input << "define_pop = { type = nobles size = 0 culture = swedish religion = catholic }\n";
	input << "define_pop = { type = clergy size = 0.1 culture = swedish religion = catholic }\n";
	const EU5::VanillaBlock vanillaPops(input);

	const auto& pops = EU5::LocationManager::convertPops(vanillaPops, "", "");

	ASSERT_EQ(1, pops.size());
	EXPECT_EQ("clergy", pops[0].type);
}

TEST(EU5World_LocationManagerTests, townsGoToTheBestBuiltAsFarAsVanillasQuotaGoes)
{
	const std::vector<EU5::TownCandidate> candidates{
		 {"paris", 2, 40, true},
		 {"rouen", 2, 35, false},
		 {"orleans", 1, 20, false},
		 {"tours", 1, 25, false},
		 {"blois", 1, 10, false},
		 {"village", 0, 2, false},
	};

	const auto& ranks = EU5::LocationManager::allotRanks(candidates, 1, 2);

	EXPECT_EQ("city", ranks.at("paris"));
	EXPECT_EQ("town", ranks.at("rouen")); // a city past the quota still makes a town
	EXPECT_EQ("town", ranks.at("tours"));
	EXPECT_FALSE(ranks.contains("orleans"));
	EXPECT_FALSE(ranks.contains("blois"));
	EXPECT_FALSE(ranks.contains("village"));
}

TEST(EU5World_LocationManagerTests, capitalsAreTownsWhateverTheQuota)
{
	const std::vector<EU5::TownCandidate> candidates{{"uppsala", 0, 3, true}, {"sigtuna", 1, 12, false}};

	const auto& ranks = EU5::LocationManager::allotRanks(candidates, 0, 0);

	EXPECT_EQ("town", ranks.at("uppsala"));
	EXPECT_FALSE(ranks.contains("sigtuna"));
}

TEST(EU5World_LocationManagerTests, capitalsCountAgainstTheQuotaAndProsperityBreaksTies)
{
	const std::vector<EU5::TownCandidate> candidates{
		 {"uppsala", 0, 3, true},
		 {"sigtuna", 1, 12, false, 20},
		 {"visby", 1, 12, false, 80},
		 {"kalmar", 1, 30, false, 10},
	};

	const auto& ranks = EU5::LocationManager::allotRanks(candidates, 0, 2);

	EXPECT_EQ("town", ranks.at("uppsala")); // the capital takes one of the two
	EXPECT_EQ("town", ranks.at("visby"));	 // the more prosperous before the better built
	EXPECT_FALSE(ranks.contains("sigtuna"));
	EXPECT_FALSE(ranks.contains("kalmar"));
}

TEST(EU5World_LocationManagerTests, byDevelopmentTheMostDevelopedGoFirst)
{
	// Krakow, a castle the rules let be a town only, is far more developed than the city holdings around it.
	const std::vector<EU5::TownCandidate> candidates{
		 {"poznan", 2, 40, true, 50, 53.0},
		 {"plock", 2, 30, false, 60, 50.0},
		 {"sandomierz", 2, 30, false, 90, 30.0},
		 {"krakow", 1, 58, false, 62, 71.0},
		 {"kalisz", 1, 12, false, 95, 25.0},
		 {"gniezno", 0, 20, false, 40, 29.0},
	};

	const auto& ranks = EU5::LocationManager::allotRanksByDevelopment(candidates, 1, 3);

	EXPECT_EQ("city", ranks.at("poznan"));		  // the most developed of those who may be cities
	EXPECT_EQ("town", ranks.at("plock"));		  // a would-be city past the quota
	EXPECT_EQ("town", ranks.at("krakow"));		  // before the more prosperous but smaller
	EXPECT_EQ("town", ranks.at("sandomierz"));	  // a would-be city past the quota, ahead of Kalisz by development
	EXPECT_FALSE(ranks.contains("kalisz"));	  // the quota is full
	EXPECT_FALSE(ranks.contains("gniezno")); // the rules don't let it be one
}

TEST(EU5World_LocationManagerTests, byDevelopmentACapitalIsSureOfATownButNotOfACity)
{
	const std::vector<EU5::TownCandidate> candidates{
		 {"uppsala", 2, 20, true, 30, 20.0},
		 {"visby", 2, 30, false, 80, 40.0},
		 {"sigtuna", 1, 12, false, 20, 30.0},
	};

	const auto& ranks = EU5::LocationManager::allotRanksByDevelopment(candidates, 1, 1);

	EXPECT_EQ("city", ranks.at("visby"));
	EXPECT_EQ("town", ranks.at("uppsala")); // the capital takes the one town
	EXPECT_FALSE(ranks.contains("sigtuna"));
}

TEST(EU5World_LocationManagerTests, onlyTheHighestBuiltBuildingsStay)
{
	const auto& picked = EU5::LocationManager::pickBuildings({{"barracks", 2}, {"marketplace", 5}, {"temple", 3}, {"castle", 1}}, 2);

	EXPECT_THAT(picked, testing::ElementsAre("marketplace", "temple"));
}

TEST(EU5World_LocationManagerTests, aUniversityOutranksAnyPileOfFarmLevels)
{
	std::stringstream mapInput;
	mapInput << "link = { eu5 = farming_village ck3 = farm_estates }\n";
	mapInput << "link = { eu5 = barracks ck3 = castle_training_grounds }\n";
	mapInput << "link = { eu5 = marketplace ck3 = market_town }\n";
	mapInput << "link = { eu5 = university ck3 = generic_university }\n";
	mappers::BuildingMapper buildingMapper;
	buildingMapper.loadMappingRules(mapInput);

	const auto province = std::make_shared<CK3::Province>();
	province->addBuilding("farm_estates_8");
	province->addBuilding("castle_training_grounds_6");
	province->addBuilding("market_town_5");
	province->addBuilding("generic_university");

	const auto& built = EU5::LocationManager::tallyBuildings({province, nullptr}, buildingMapper);

	EXPECT_EQ(8, built.at("farming_village"));
	EXPECT_EQ(6, built.at("barracks"));
	EXPECT_THAT(EU5::LocationManager::pickBuildings(built, 3), testing::ElementsAre("university", "farming_village", "barracks"));
}

TEST(EU5World_LocationManagerTests, deJureLandOthersHoldBecomesCores)
{
	// France is de jure Paris and Rouen; England holds Rouen, France Paris. Calais was never French.
	const std::map<std::string, std::shared_ptr<CK3::Title>> franceDeJure{{"c_paris", nullptr}, {"c_rouen", nullptr}};
	const std::map<std::string, EU5::HeldLocation> held{{"paris", {"c_paris", "FRA"}},
		 {"rouen", {"c_rouen", "ENG"}},
		 {"caen", {"c_rouen", "NRM"}},
		 {"calais", {"c_calais", "ENG"}}};

	EXPECT_THAT(EU5::LocationManager::pickDeJureCores("FRA", franceDeJure, held), testing::UnorderedElementsAre("rouen", "caen"));
	EXPECT_TRUE(EU5::LocationManager::pickDeJureCores("ENG", {}, held).empty());
}

TEST(EU5World_LocationManagerTests, aTownIsAsFarAsTheSmallestPieceOfTheMapItShares)
{
	EU5::RegionManager regions;
	std::stringstream regionInput;
	regionInput << "europe = { scandinavia = { sweden_region = { svealand_area = { uppland_province = { stockholm uppsala } ";
	regionInput << "vastmanland_province = { vasteras } } gotaland_area = { ostergotland_province = { linkoping } } } ";
	regionInput << "denmark_region = { sjaelland_area = { sjaelland_province = { roskilde } } } } ";
	regionInput << "british_isles = { england_region = { east_anglia_area = { norfolk_province = { norwich } } } } }\n";
	regions.loadRegions(regionInput);

	EXPECT_EQ(0, EU5::LocationManager::getDistance("uppsala", "stockholm", regions)); // its province
	EXPECT_EQ(1, EU5::LocationManager::getDistance("uppsala", "vasteras", regions));	 // its area
	EXPECT_EQ(2, EU5::LocationManager::getDistance("uppsala", "linkoping", regions)); // its region
	EXPECT_EQ(3, EU5::LocationManager::getDistance("uppsala", "roskilde", regions));	 // its super-region
	EXPECT_FALSE(EU5::LocationManager::getDistance("uppsala", "norwich", regions));	 // sharing a continent is too far
	EXPECT_FALSE(EU5::LocationManager::getDistance("uppsala", "atlantis", regions));
}

TEST(EU5World_LocationManagerTests, citiesOutrankTownsAndTownsTheCountryside)
{
	EXPECT_EQ(2, EU5::LocationManager::getRankOrder("megalopolis")); // vanilla's biggest is a city to us
	EXPECT_EQ(2, EU5::LocationManager::getRankOrder("city"));
	EXPECT_EQ(1, EU5::LocationManager::getRankOrder("town"));
	EXPECT_EQ(0, EU5::LocationManager::getRankOrder("rural_settlement"));
	EXPECT_EQ(0, EU5::LocationManager::getRankOrder(std::nullopt));
}

TEST(EU5World_LocationManagerTests, anEmptyTownLooksLikeVanillasNearestTownOfItsKind)
{
	EU5::RegionManager regions;
	std::stringstream regionInput;
	regionInput << "europe = { scandinavia = { sweden_region = { svealand_area = { uppland_province = { stockholm uppsala sala } ";
	regionInput << "vastmanland_province = { vasteras arboga } } gotaland_area = { ostergotland_province = { linkoping } } } } }\n";
	regions.loadRegions(regionInput);
	EU5::DefaultMapParser ports;
	std::stringstream portInput;
	portInput << "LandProvince;SeaZone;x;y;\nstockholm;baltic_sea;1;2;x\nvasteras;malaren;1;2;x\n";
	ports.loadPorts(portInput);
	const std::map<std::string, std::pair<std::string, std::string>> vanillaTowns{{"stockholm", {"town", "important_scandinavian_town"}},
		 {"uppsala", {"town", "scandinavian_town"}},
		 {"vasteras", {"town", "baltic_town"}},
		 {"linkoping", {"city", "scandinavian_city"}}};

	// Sala is inland in Uppland: Uppsala's look. Arboga, inland in Vastmanland, has only coastal Vasteras in its province, whose port
	// setup won't do inland: Uppsala's again, from its area.
	EXPECT_EQ("scandinavian_town", EU5::LocationManager::pickTownSetup("sala", "town", vanillaTowns, regions, ports));
	EXPECT_EQ("scandinavian_town", EU5::LocationManager::pickTownSetup("arboga", "town", vanillaTowns, regions, ports));
	// Where vanilla has nothing but ports, an inland town still looks like one rather than nothing.
	const std::map<std::string, std::pair<std::string, std::string>> onlyPorts{{"vasteras", {"town", "baltic_town"}}};
	EXPECT_EQ("baltic_town", EU5::LocationManager::pickTownSetup("arboga", "town", onlyPorts, regions, ports));
	// A city in Uppland: no vanilla city in its province or area, Linkoping is one in its region. Its rank beats being near.
	EXPECT_EQ("scandinavian_city", EU5::LocationManager::pickTownSetup("sala", "city", vanillaTowns, regions, ports));
	EXPECT_FALSE(EU5::LocationManager::pickTownSetup("atlantis", "town", vanillaTowns, regions, ports));
}

namespace
{
// Like the 1172 test save: vanilla's Constantinople is a village of a country ruling from elsewhere, Dadu a city and a capital,
// Krakow and Angkor rich capitals, Caserta a rich city state, Kyoto a poorer empire's seat, Pavia a subject's capital.
std::vector<EU5::MegalopolisCandidate> megalopolisCandidates()
{
	std::vector<EU5::MegalopolisCandidate> candidates;
	candidates.push_back({"constantinople", "", true, false, false, 0, 50.7});
	candidates.push_back({"dadu", "city", true, true, false, 68, 52.6});
	candidates.push_back({"krakow", "city", false, true, false, 162, 91.0});
	candidates.push_back({"angkor", "city", false, true, true, 54, 98.3});
	candidates.push_back({"caserta", "city", false, true, false, 3, 77.2});
	candidates.push_back({"kyoto", "city", false, true, true, 281, 62.0});
	candidates.push_back({"pavia", "city", false, false, false, 0, 95.0});
	candidates.push_back({"tver", "town", false, true, true, 40, 80.0});
	return candidates;
}
} // namespace

TEST(EU5World_LocationManagerTests, megalopolisChoicesPickTheirOwn)
{
	using enum Configuration::MEGALOPOLIS;
	using testing::ElementsAre;
	const mappers::MegalopolisMapper settings;
	const auto candidates = megalopolisCandidates();

	EXPECT_TRUE(EU5::LocationManager::pickMegalopolises(candidates, None, settings).empty());
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(candidates, VanillaCapitals, settings), ElementsAre("dadu"));
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(candidates, VanillaAlways, settings), ElementsAre("constantinople", "dadu"));
	// Two vanilla megalopolises among the candidates: the two most developed independent city capitals (not Pavia, a subject's).
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(candidates, MostDeveloped, settings), ElementsAre("angkor", "krakow"));
	// 75+ and 20+ locations: not Caserta (3 locations), not Tver (a town).
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(candidates, Thresholds, settings), ElementsAre("angkor", "krakow"));
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(candidates, ImperialSeats, settings), ElementsAre("angkor", "kyoto"));
}

TEST(EU5World_LocationManagerTests, megalopolisThresholdsCapTheCountMostDevelopedFirst)
{
	std::stringstream input;
	input << "min_development = 60 min_locations = 0 max_count = 3\n";
	mappers::MegalopolisMapper settings;
	settings.loadMappingRules(input);

	// Above 60: Angkor 98.3, Krakow 91, Caserta 77.2, Kyoto 62. The cap of 3 leaves out Kyoto.
	EXPECT_THAT(EU5::LocationManager::pickMegalopolises(megalopolisCandidates(), Configuration::MEGALOPOLIS::Thresholds, settings),
		 testing::ElementsAre("angkor", "caserta", "krakow"));
}

TEST(EU5World_LocationManagerTests, aTypeMixKeepsEachCultureAndFaithsShare)
{
	const std::vector<EU5::Pop> pops = {{"peasants", 8.0, "polish", "catholic"}, {"nobles", 0.5, "polish", "catholic"}, {"peasants", 1.5, "german", "catholic"}};
	const auto& mixed = EU5::LocationManager::applyTypeMix(pops, {{"peasants", 0.7}, {"burghers", 0.3}, {"slaves", 0.00001}});

	// Polish 8.5, German 1.5; the slaves' share would be less than a person and is dropped.
	EXPECT_THAT(mixed,
		 testing::UnorderedElementsAre(EU5::Pop{"peasants", 8.5 * 0.7, "polish", "catholic"},
			  EU5::Pop{"burghers", 8.5 * 0.3, "polish", "catholic"},
			  EU5::Pop{"peasants", 1.5 * 0.7, "german", "catholic"},
			  EU5::Pop{"burghers", 1.5 * 0.3, "german", "catholic"}));
}

TEST(EU5World_LocationManagerTests, ranksAreNamedForThePopMixes)
{
	EXPECT_EQ("village", EU5::LocationManager::rankName(""));
	EXPECT_EQ("village", EU5::LocationManager::rankName("rural_settlement"));
	EXPECT_EQ("megalopolis", EU5::LocationManager::rankName("megalopolis"));
}

TEST(EU5World_LocationManagerTests, aBaronyRealmTakesItsOwnLocationFromItsCountysRealm)
{
	// Fork (plan 9): the barony on province 2 is a free city of its own. Its location votes for it alone; the county's other barony
	// still goes to the county's realm, and the county stays the source county of both.
	std::stringstream mappings;
	mappings << "0.0.0 = {\n";
	mappings << "	link = { ck3 = 1 eu5 = cologne }\n";
	mappings << "	link = { ck3 = 2 eu5 = deutz }\n";
	mappings << "}";
	mappers::ProvinceMapper provinceMapper;
	provinceMapper.loadProvinceMappings(mappings);
	EU5::RegionManager regions;
	std::stringstream regionInput("europe = { western_europe = { rhineland_region = { cologne_area = { cologne_province = { cologne deutz } } } } }");
	regions.loadRegions(regionInput);
	EU5::DefaultMapParser defaultMap;
	std::stringstream defaultMapInput("");
	defaultMap.loadDefaultMap(defaultMapInput);

	const auto county = makeCounty("c_koln", {1, 2});
	const auto& freeCity = county->getDJVassals().at(2);
	freeCity->setDJLiege(county);
	const auto lotharingia = makeRealm("LOT", {county});
	const auto deutz = std::make_shared<EU5::Country>("DEU");
	deutz->setSourceTitle(freeCity);
	EU5::LocationManager manager;
	manager.assignLocations({{"DEU", deutz}, {"LOT", lotharingia}}, provinceMapper, regions, defaultMap);

	EXPECT_EQ("LOT", manager.getLocations().at("cologne")->getOwner());
	EXPECT_EQ("DEU", manager.getLocations().at("deutz")->getOwner());
	EXPECT_THAT(deutz->getLocations(), testing::ElementsAre("deutz"));
	EXPECT_THAT(lotharingia->getLocations(), testing::ElementsAre("cologne"));
	EXPECT_EQ("c_koln", manager.getSourceCounty("deutz")->getName());
}
