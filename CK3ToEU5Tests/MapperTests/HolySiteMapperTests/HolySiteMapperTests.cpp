#include "HolySiteMapper/HolySiteMapper.h"
#include "gtest/gtest.h"
#include <filesystem>
#include <gmock/gmock-matchers.h>

namespace
{
std::stringstream getRules()
{
	std::stringstream input;
	input << "importance = { holy_site = 2 eminent = 3 relics = { rarity = 5 add = 1 } relics = { rarity = 10 add = 1 } }\n";
	input << "holy_city = { rank = city rank = megalopolis eminent_development = 25 holy_site_development = 50\n";
	input << "\tname = { english = \"$LOCATION$ Holy City\" polish = \"Święte miasto $LOCATION$\" } }\n";
	input << "keep_gods = no\n";
	input << "location = { ck3 = rome eu5 = rome }\n";
	input << "link = { eu5 = christian_holy_site religion = catholic religion = bosnian_church }\n";
	input << "link = { eu5 = orthodox_church_holy_site religion = orthodox }\n";
	input << "link = { eu5 = episcopal_see religion = miaphysite }\n";
	input << "link = { eu5 = islam_holy_site group = muslim }\n";
	input << "link = { eu5 = mountain ck3 = mount_* ck3 = fuji }\n";
	input << "link = { eu5 = shrine religion = shinto }\n";
	input << "default = temple\n";
	input << "shared = { eu5 = episcopal_see type = orthodox_church_holy_site type = episcopal_see }\n";
	return input;
}
} // namespace

TEST(Mappers_HolySiteMapperTests, importanceComesFromEminenceAndRelics)
{
	auto input = getRules();
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ(2, mapper.getImportance(false, 0));
	EXPECT_EQ(3, mapper.getImportance(true, 4));
	EXPECT_EQ(4, mapper.getImportance(true, 5));
	EXPECT_EQ(4, mapper.getImportance(false, 12));
	EXPECT_EQ(5, mapper.getImportance(true, 12));
}

TEST(Mappers_HolySiteMapperTests, importanceStaysWithinOneToFive)
{
	std::stringstream input("importance = { holy_site = 0 eminent = 4 relics = { rarity = 1 add = 3 } }");
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ(1, mapper.getImportance(false, 0));
	EXPECT_EQ(5, mapper.getImportance(true, 1));
}

TEST(Mappers_HolySiteMapperTests, typesGoByFirstMatchingLink)
{
	auto input = getRules();
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("christian_holy_site", mapper.getType("jerusalem", "catholic", "", "christian"));
	EXPECT_EQ("islam_holy_site", mapper.getType("jerusalem", "sunni", "", "muslim"));
	EXPECT_EQ("temple", mapper.getType("jerusalem", "judaism", "", "jewish_group"));
	// Mountains for whoever isn't typed before them; Christians keep theirs even on a mountain.
	EXPECT_EQ("mountain", mapper.getType("mount_tai", "sanjiao", "", "buddhist"));
	EXPECT_EQ("mountain", mapper.getType("fuji", "shinto", "", "buddhist"));
	EXPECT_EQ("christian_holy_site", mapper.getType("mount_sinai", "catholic", "", "christian"));
	EXPECT_EQ("shrine", mapper.getType("ise_jingu", "shinto", "", "buddhist"));
}

TEST(Mappers_HolySiteMapperTests, aReligionCK3MadeIsTypedLikeTheOneItLooksLike)
{
	auto input = getRules();
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("christian_holy_site", mapper.getType("rome", "ck3_dynamic_faith_115", "catholic", "christian"));
	EXPECT_EQ("islam_holy_site", mapper.getType("fes", "ck3_masmudi", "sunni", "muslim"));
	EXPECT_EQ("temple", mapper.getType("kiev", "ck3_dynamic_faith_105", "alan_paganism", "folk_european_group"));
}

TEST(Mappers_HolySiteMapperTests, sharedTypesMeetInTheSharedOne)
{
	auto input = getRules();
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	std::map<std::string, std::string> alexandria{{"orthodox", "orthodox_church_holy_site"},
		 {"miaphysite", "episcopal_see"},
		 {"catholic", "christian_holy_site"}};
	mapper.applySharedTypes(alexandria);
	EXPECT_EQ("episcopal_see", alexandria.at("orthodox"));
	EXPECT_EQ("episcopal_see", alexandria.at("miaphysite"));
	EXPECT_EQ("christian_holy_site", alexandria.at("catholic"));

	std::map<std::string, std::string> athos{{"orthodox", "orthodox_church_holy_site"}, {"catholic", "christian_holy_site"}};
	mapper.applySharedTypes(athos);
	EXPECT_EQ("orthodox_church_holy_site", athos.at("orthodox"));
}

TEST(Mappers_HolySiteMapperTests, locationsCitiesAndGodsCanBeSet)
{
	auto input = getRules();
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("rome", mapper.getLocation("rome"));
	EXPECT_FALSE(mapper.getLocation("cologne"));
	EXPECT_THAT(mapper.getCityRanks(), testing::ElementsAre("city", "megalopolis"));
	EXPECT_EQ(25, mapper.getEminentCityDevelopment());
	EXPECT_EQ(50, mapper.getHolySiteCityDevelopment());
	EXPECT_EQ("$LOCATION$ Holy City", mapper.getCityNames().at("english"));
	EXPECT_EQ("Święte miasto $LOCATION$", mapper.getCityNames().at("polish"));
	EXPECT_FALSE(mapper.keepsGods());
}

TEST(Mappers_HolySiteMapperTests, defaultsWithoutRules)
{
	std::stringstream input;
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("temple", mapper.getType("jerusalem", "catholic", "", "christian"));
	EXPECT_EQ(2, mapper.getImportance(false, 20));
	EXPECT_EQ(3, mapper.getImportance(true, 20));
	EXPECT_TRUE(mapper.getCityRanks().empty());
	EXPECT_TRUE(mapper.keepsGods());
}

TEST(Mappers_HolySiteMapperTests, buildingsAndTheirNamesCanBeSet)
{
	std::stringstream input;
	input << "building = { ck3 = great_project_cathedral_01 importance = 1 group = christian }\n";
	input << "building = { ck3 = angkor_wat_01 importance = 7 group = dharmic group = buddhist type = temple named = yes }\n";
	input << "building = { ck3 = temple_04 everywhere = yes }\n";
	input << "building = { importance = 2 }\n"; // no building: ignored
	input << "building_name = { type = christian_holy_site type = episcopal_see english = \"$LOCATION$ Cathedral\" polish = \"Katedra w $LOCATION$\" }\n";
	input << "building_name = { english = \"Great Temple of $LOCATION$\" }\n";
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ(3, mapper.getBuildings().size());
	const auto& cathedral = mapper.getBuilding("great_project_cathedral_01");
	ASSERT_TRUE(cathedral);
	EXPECT_EQ(1, cathedral->importance);
	EXPECT_THAT(cathedral->groups, testing::ElementsAre("christian"));
	EXPECT_TRUE(cathedral->eu5Type.empty());
	EXPECT_FALSE(cathedral->named);
	EXPECT_FALSE(cathedral->everywhere);
	const auto& angkor = mapper.getBuilding("angkor_wat_01");
	ASSERT_TRUE(angkor);
	EXPECT_EQ(5, angkor->importance); // never above 5
	EXPECT_THAT(angkor->groups, testing::ElementsAre("buddhist", "dharmic"));
	EXPECT_EQ("temple", angkor->eu5Type);
	EXPECT_TRUE(angkor->named);
	EXPECT_TRUE(mapper.getBuilding("temple_04")->everywhere);
	EXPECT_EQ(1, mapper.getBuilding("temple_04")->importance);
	EXPECT_FALSE(mapper.getBuilding("temple_03"));

	EXPECT_EQ("$LOCATION$ Cathedral", mapper.getBuildingName("episcopal_see").at("english"));
	EXPECT_EQ("Katedra w $LOCATION$", mapper.getBuildingName("christian_holy_site").at("polish"));
	EXPECT_EQ("Great Temple of $LOCATION$", mapper.getBuildingName("islam_holy_site").at("english"));
	EXPECT_TRUE(mappers::HolySiteMapper().getBuildingName("temple").empty());
}

TEST(Mappers_HolySiteMapperTests, wildcardsMatchAnything)
{
	EXPECT_TRUE(mappers::HolySiteMapper::matchesPattern("mount_tai", "mount_*"));
	EXPECT_TRUE(mappers::HolySiteMapper::matchesPattern("mount_", "mount_*"));
	EXPECT_TRUE(mappers::HolySiteMapper::matchesPattern("holy_mount_tai", "*mount*"));
	EXPECT_TRUE(mappers::HolySiteMapper::matchesPattern("fuji", "fuji"));
	EXPECT_FALSE(mappers::HolySiteMapper::matchesPattern("fujisan", "fuji"));
	EXPECT_FALSE(mappers::HolySiteMapper::matchesPattern("amount_tai", "mount_*"));
	EXPECT_TRUE(mappers::HolySiteMapper::matchesPattern("anything", "*"));
}

TEST(Mappers_HolySiteMapperTests, theShippedRulesLoad)
{
	// The tests run in Release-Tests, next to the source tree.
	const std::filesystem::path shipped("../CK3ToEU5/Data_Files/configurables/holy_sites.txt");
	if (!std::filesystem::exists(shipped))
		GTEST_SKIP() << "No " << shipped.string() << " from here.";
	mappers::HolySiteMapper mapper;
	mapper.loadMappingRules(shipped);

	EXPECT_EQ("rome", mapper.getLocation("rome"));
	EXPECT_EQ("christian_holy_site", mapper.getType("jerusalem", "catholic", "", "christian"));
	EXPECT_EQ("orthodox_church_holy_site", mapper.getType("athos", "orthodox", "", "christian"));
	EXPECT_EQ("city", mapper.getType("constantinople", "bogomilism", "", "christian"));
	EXPECT_EQ("islam_holy_site", mapper.getType("mecca", "ck3_masmudi", "sunni", "muslim"));
	EXPECT_EQ("mountain", mapper.getType("mount_tai", "sanjiao", "", "buddhist"));
	EXPECT_EQ("temple", mapper.getType("uppsala", "norse", "", "folk_european_group"));
	EXPECT_EQ(5, mapper.getImportance(true, 12));
	EXPECT_EQ(45, mapper.getEminentCityDevelopment());
	EXPECT_EQ(50, mapper.getHolySiteCityDevelopment());
	EXPECT_TRUE(mapper.getCityRanks().contains("city"));
	EXPECT_EQ(1, mapper.getBuilding("great_project_cathedral_01")->importance);
	EXPECT_EQ(2, mapper.getBuilding("great_project_cathedral_02")->importance);
	EXPECT_TRUE(mapper.getBuilding("temple_04")->everywhere);
	EXPECT_EQ("$LOCATION$ Cathedral", mapper.getBuildingName("orthodox_church_holy_site").at("english"));
	EXPECT_EQ("Great Mosque of $LOCATION$", mapper.getBuildingName("islam_holy_site").at("english"));
	EXPECT_EQ("Great Temple of $LOCATION$", mapper.getBuildingName("temple").at("english"));
}
