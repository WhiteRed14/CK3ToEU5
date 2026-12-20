#include "HolySiteLoader/HolySiteLoader.h"
#include "HolySiteManager/HolySiteManager.h"
#include "HolySiteMapper/HolySiteMapper.h"
#include "outHolySites/outHolySites.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
mappers::HolySiteMapper makeMapper()
{
	std::stringstream input;
	input << "holy_city = { rank = city eminent_development = 25 holy_site_development = 50 }\n";
	input << "link = { eu5 = christian_holy_site religion = catholic }\n";
	input << "link = { eu5 = orthodox_church_holy_site religion = orthodox }\n";
	input << "link = { eu5 = episcopal_see religion = miaphysite }\n";
	input << "link = { eu5 = city religion = bogomilism }\n";
	input << "link = { eu5 = islam_holy_site group = muslim }\n";
	input << "default = temple\n";
	input << "shared = { eu5 = episcopal_see type = orthodox_church_holy_site type = episcopal_see }\n";
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);
	return mapper;
}

EU5::HolySiteClaim claim(const std::string& siteKey,
	 const std::string& location,
	 const std::string& religion,
	 const bool eminent,
	 const int importance,
	 const std::string& type = {})
{
	return EU5::HolySiteClaim{siteKey, siteKey.substr(4), location, religion, eminent, importance, type};
}

EU5::VanillaHolySite vanillaSite(const std::string& key,
	 const std::string& location,
	 const std::string& type,
	 const std::vector<std::string>& religions,
	 const bool hasGod = false)
{
	EU5::VanillaHolySite site;
	site.key = key;
	site.location = location;
	site.type = type;
	site.religions = religions;
	site.hasGod = hasGod;
	return site;
}

const std::map<std::string, EU5::HolySiteReligion> religions{{"catholic", {"christian", ""}},
	 {"orthodox", {"christian", ""}},
	 {"miaphysite", {"christian", ""}},
	 {"bogomilism", {"christian", ""}},
	 {"sunni", {"muslim", ""}},
	 {"judaism", {"jewish_group", ""}},
	 {"ck3_masmudi", {"muslim", "sunni"}}};
} // namespace

TEST(EU5World_HolySiteManagerTests, typesFollowTheRulesAndSharedSitesShareTheirType)
{
	const auto mapper = makeMapper();
	std::vector claims{claim("ck3_alexandria", "alexandria", "orthodox", false, 2),
		 claim("ck3_alexandria", "alexandria", "miaphysite", true, 3),
		 claim("ck3_alexandria", "alexandria", "judaism", false, 2),
		 claim("ck3_athos", "athos", "orthodox", true, 3),
		 claim("ck3_fes", "fez", "ck3_masmudi", true, 3)};

	EU5::HolySiteManager::assignTypes(claims, mapper, religions);

	EXPECT_EQ("episcopal_see", claims[0].type);
	EXPECT_EQ("episcopal_see", claims[1].type);
	EXPECT_EQ("temple", claims[2].type);
	EXPECT_EQ("orthodox_church_holy_site", claims[3].type); // alone at Athos
	EXPECT_EQ("islam_holy_site", claims[4].type);
}

TEST(EU5World_HolySiteManagerTests, whatEU5HasAlreadyIsDropped)
{
	// EU5 has Jerusalem for Catholics (and others), not for Jews.
	const std::vector claims{claim("ck3_jerusalem", "jerusalem", "catholic", true, 4, "christian_holy_site"),
		 claim("ck3_jerusalem", "jerusalem", "judaism", true, 4, "temple")};
	const std::vector vanilla{vanillaSite("jerusalem_the_holy_city_catholic", "jerusalem", "christian_holy_site", {"catholic", "bosnian_church"})};

	EXPECT_THAT(EU5::HolySiteManager::dropKnown(claims, vanilla), testing::ElementsAre(claims[1]));
}

TEST(EU5World_HolySiteManagerTests, aSiteSplitsByTypeAndImportance)
{
	const std::vector claims{claim("ck3_jerusalem", "jerusalem", "catholic", true, 4, "christian_holy_site"),
		 claim("ck3_jerusalem", "jerusalem", "sunni", false, 3, "islam_holy_site"),
		 claim("ck3_jerusalem", "jerusalem", "ck3_masmudi", false, 3, "islam_holy_site"),
		 claim("ck3_jerusalem", "jerusalem", "judaism", true, 4, "temple"),
		 claim("ck3_jerusalem", "jerusalem", "samaritanism", false, 2, "temple"),
		 claim("ck3_cologne", "cologne", "catholic", false, 4, "christian_holy_site")};

	EXPECT_THAT(EU5::HolySiteManager::buildSites(claims),
		 testing::ElementsAre(
			  EU5::HolySite{"ck3_jerusalem_christian_holy_site", "jerusalem", "christian_holy_site", 4, {"catholic"}, "ck3_jerusalem"},
			  EU5::HolySite{"ck3_jerusalem_islam_holy_site", "jerusalem", "islam_holy_site", 3, {"ck3_masmudi", "sunni"}, "ck3_jerusalem"},
			  EU5::HolySite{"ck3_jerusalem_temple_2", "jerusalem", "temple", 2, {"samaritanism"}, "ck3_jerusalem"},
			  EU5::HolySite{"ck3_jerusalem_temple_4", "jerusalem", "temple", 4, {"judaism"}, "ck3_jerusalem"},
			  EU5::HolySite{"ck3_cologne", "cologne", "christian_holy_site", 4, {"catholic"}, "ck3_cologne"}));
}

TEST(EU5World_HolySiteManagerTests, eminentHolySitesInDevelopedCitiesBecomeHolyCities)
{
	const auto mapper = makeMapper();
	const std::vector claims{claim("ck3_site_of_ancestors_krakow", "krakow", "catholic", true, 5, "christian_holy_site"),
		 claim("ck3_site_of_communion_prague", "prague", "catholic", false, 4, "christian_holy_site"), // not eminent
		 claim("ck3_athens", "athens", "hellenism_religion", true, 3, "shrine"),							  // too little development
		 claim("ck3_kiev", "kyiv", "slavic", true, 3, "temple"),												  // only a town
		 claim("ck3_angkor", "angkor", "hindu", false, 2, "temple")};										  // not eminent, much developed
	const std::map<std::string, std::string> ranks{{"krakow", "city"}, {"prague", "city"}, {"athens", "city"}, {"kyiv", "town"}, {"angkor", "city"}};
	const std::map<std::string, double> developments{{"krakow", 60.5}, {"prague", 57.6}, {"athens", 24.9}, {"kyiv", 41.7}, {"angkor", 73.7}};

	EXPECT_THAT(EU5::HolySiteManager::buildCities(claims, ranks, developments, mapper, Configuration::HOLYSITECITIES::Eminent, {}),
		 testing::ElementsAre(EU5::HolySite{"ck3_holy_city_krakow", "krakow", "city", 5, {"catholic"}, ""}));
	EXPECT_THAT(EU5::HolySiteManager::buildCities(claims, ranks, developments, mapper, Configuration::HOLYSITECITIES::EminentAndDeveloped, {}),
		 testing::ElementsAre(EU5::HolySite{"ck3_holy_city_krakow", "krakow", "city", 5, {"catholic"}, ""},
			  EU5::HolySite{"ck3_holy_city_prague", "prague", "city", 4, {"catholic"}, ""},
			  EU5::HolySite{"ck3_holy_city_angkor", "angkor", "city", 2, {"hindu"}, ""}));
	EXPECT_TRUE(EU5::HolySiteManager::buildCities(claims, ranks, developments, mapper, Configuration::HOLYSITECITIES::None, {}).empty());
}

TEST(EU5World_HolySiteManagerTests, aHolyCityIsOneSitePerImportanceForAllItsReligions)
{
	// Two CK3 sites in Kufa, and Jerusalem for many: city religions take their best importance there. Bogomils' holy site is
	// a city already, and EU5 has a holy city of Sunnis in Jerusalem.
	const auto mapper = makeMapper();
	const std::vector claims{claim("ck3_jerusalem", "jerusalem", "catholic", true, 4, "christian_holy_site"),
		 claim("ck3_jerusalem", "jerusalem", "judaism", true, 3, "temple"),
		 claim("ck3_jerusalem", "jerusalem", "bogomilism", true, 4, "city"),
		 claim("ck3_jerusalem", "jerusalem", "sunni", true, 4, "islam_holy_site"),
		 claim("ck3_kufa", "kufa", "shia", true, 3, "islam_holy_site"),
		 claim("ck3_nadjaf", "kufa", "shia", true, 4, "islam_holy_site")};
	const std::map<std::string, std::string> ranks{{"jerusalem", "city"}, {"kufa", "city"}};
	const std::map<std::string, double> developments{{"jerusalem", 38.3}, {"kufa", 37.5}};
	const std::vector vanilla{vanillaSite("jerusalem_holy_city", "jerusalem", "city", {"sunni"})};

	EXPECT_THAT(EU5::HolySiteManager::buildCities(claims, ranks, developments, mapper, Configuration::HOLYSITECITIES::Eminent, vanilla),
		 testing::ElementsAre(EU5::HolySite{"ck3_holy_city_jerusalem_4", "jerusalem", "city", 4, {"catholic"}, ""},
			  EU5::HolySite{"ck3_holy_city_jerusalem_3", "jerusalem", "city", 3, {"judaism"}, ""},
			  EU5::HolySite{"ck3_holy_city_kufa", "kufa", "city", 4, {"shia"}, ""}));
}

TEST(EU5World_HolySiteManagerTests, replacingTakesReplacedReligionsOutOfEU5Sites)
{
	std::stringstream input;
	input << "jerusalem_the_holy_city_catholic = { location = jerusalem type = christian_holy_site importance = 5 religions = { catholic bosnian_church } }\n";
	input << "the_vatican = { location = rome type = christian_holy_site importance = 4 religions = { catholic } }\n";
	EU5::HolySiteLoader catholicLoader;
	catholicLoader.loadHolySites(input, "catholic.txt");
	std::stringstream hinduInput;
	hinduInput << "ganesha_temple = { location = pune type = temple importance = 3 religions = { hindu } god = ganesha_god }\n";
	hinduInput << "varanasi_holy_city = { location = varanasi type = city importance = 5 religions = { hindu } }\n";
	EU5::HolySiteLoader hinduLoader;
	hinduLoader.loadHolySites(hinduInput, "hindu.txt");
	std::stringstream incaInput("wanakawri = { location = cusco type = mountain importance = 4 religions = { inti } }");
	EU5::HolySiteLoader incaLoader;
	incaLoader.loadHolySites(incaInput, "inti.txt");
	std::map<std::string, std::vector<EU5::VanillaHolySite>> files;
	files.merge(std::map(catholicLoader.getHolySites()));
	files.merge(std::map(hinduLoader.getHolySites()));
	files.merge(std::map(incaLoader.getHolySites()));

	const auto& changed = EU5::HolySiteManager::replaceVanilla(files, {"catholic", "hindu"}, true);

	// The Incas are left alone; the Vatican goes; Jerusalem stays for the Krstjani; Ganesha's temple stays for its god.
	ASSERT_EQ(2, changed.size());
	const auto& catholic = changed.at("catholic.txt");
	ASSERT_EQ(1, catholic.size());
	EXPECT_EQ("jerusalem_the_holy_city_catholic", catholic[0].key);
	EXPECT_THAT(catholic[0].religions, testing::ElementsAre("bosnian_church"));
	EXPECT_THAT(catholic[0].block.toString(catholic[0].key), testing::HasSubstr("religions = { bosnian_church }"));
	const auto& hindu = changed.at("hindu.txt");
	ASSERT_EQ(1, hindu.size());
	EXPECT_EQ("ganesha_temple", hindu[0].key);

	const auto& godless = EU5::HolySiteManager::replaceVanilla(files, {"catholic", "hindu"}, false);
	EXPECT_TRUE(godless.at("hindu.txt").empty());
}

TEST(EU5World_HolySiteManagerTests, buildingsMakeOneLesserSitePerLocationAndReligionWhereTheReligionHasNone)
{
	const std::vector<EU5::HolySiteClaim> siteClaims{claim("ck3_site_of_ancestors", "krakow", "catholic", false, 2)};
	const std::vector<EU5::HolySiteClaim> buildingClaims{
		 {{}, "great_project_cathedral_01", "krakow", "catholic", false, 1, {}},		 // Krakow is a Catholic holy site already
		 {{}, "great_project_cathedral_01", "krakow", "orthodox", false, 1, {}},		 // but not an Orthodox one
		 {{}, "great_project_cathedral_01", "gniezno", "catholic", false, 1, {}},
		 {{}, "great_project_cathedral_02", "gniezno", "catholic", false, 2, {}},		 // more important: takes Gniezno's place
		 {{}, "temple_04", "gniezno", "catholic", false, 2, {}},							 // as important: the first stays
		 {{}, "the_friday_mosque_01", "herat", "sunni", false, 2, "islam_holy_site"}, // its own type
	};

	const auto& picked = EU5::HolySiteManager::pickBuildingClaims(buildingClaims, siteClaims);
	ASSERT_EQ(3, picked.size());
	EXPECT_EQ((EU5::HolySiteClaim{"ck3_great_project_cathedral_01_krakow", "great_project_cathedral_01", "krakow", "orthodox", false, 1, {}}), picked[0]);
	EXPECT_EQ((EU5::HolySiteClaim{"ck3_great_project_cathedral_02_gniezno", "great_project_cathedral_02", "gniezno", "catholic", false, 2, {}}), picked[1]);
	EXPECT_EQ("ck3_the_friday_mosque_01_herat", picked[2].siteKey);

	auto typed = picked;
	EU5::HolySiteManager::assignTypes(typed, makeMapper(), religions);
	EXPECT_EQ("orthodox_church_holy_site", typed[0].type);
	EXPECT_EQ("christian_holy_site", typed[1].type);
	EXPECT_EQ("islam_holy_site", typed[2].type); // kept, not looked up
}

TEST(EU5World_HolySiteManagerTests, theLocationIsTheOneNamedLikeTheBaronyOrTheBiggest)
{
	const std::map<std::string, std::string> ranks{{"pazhaverkadu", "town"}, {"kanchipuram", "rural_settlement"}, {"ponneri", "city"}};
	const std::map<std::string, double> developments{{"pazhaverkadu", 30}, {"kanchipuram", 10}, {"ponneri", 5}, {"tiruttani", 50}};

	EXPECT_EQ("kanchipuram", EU5::HolySiteManager::pickLocation("b_kanchipuram", {"pazhaverkadu", "kanchipuram", "ponneri"}, ranks, developments));
	EXPECT_EQ("ponneri", EU5::HolySiteManager::pickLocation("b_kanchi", {"pazhaverkadu", "kanchipuram", "ponneri"}, ranks, developments));
	EXPECT_EQ("tiruttani", EU5::HolySiteManager::pickLocation("b_kanchi", {"tiruttani", "nowhere"}, {}, developments));
	EXPECT_FALSE(EU5::HolySiteManager::pickLocation("b_kanchi", {}, ranks, developments));
}

TEST(EU5World_HolySiteLoaderTests, holySitesAreLoadedWithTheirReligionsAndGods)
{
	std::stringstream input;
	input << "# - location = <location key>\n";
	input << "the_vatican = {\n\tlocation = rome\n\ttype = christian_holy_site\n\timportance = 4\n\treligions = { catholic bosnian_church }\n}\n";
	input << "ganesha_temple = { location = pune type = temple importance = 3 religions = { hindu } god = ganesha_god }\n";
	input << "nowhere = { type = temple }\n";
	EU5::HolySiteLoader loader;
	loader.loadHolySites(input, "test.txt");

	const auto& sites = loader.getHolySites().at("test.txt");
	ASSERT_EQ(2, sites.size());
	EXPECT_EQ("the_vatican", sites[0].key);
	EXPECT_EQ("rome", sites[0].location);
	EXPECT_EQ("christian_holy_site", sites[0].type);
	EXPECT_EQ(4, sites[0].importance);
	EXPECT_THAT(sites[0].religions, testing::ElementsAre("catholic", "bosnian_church"));
	EXPECT_FALSE(sites[0].hasGod);
	EXPECT_TRUE(sites[1].hasGod);
}

TEST(Output_HolySitesTests, holySiteIsWrittenWhole)
{
	std::stringstream output;
	OUT::outHolySite(output, EU5::HolySite{"ck3_holy_city_krakow", "krakow", "city", 5, {"bosnian_church", "catholic"}, ""});

	EXPECT_EQ("ck3_holy_city_krakow = {\n\tlocation = krakow\n\ttype = city\n\timportance = 5\n\treligions = { bosnian_church catholic }\n}\n", output.str());
}
