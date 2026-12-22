#include "CommonFunctions.h"
#include "DevelopmentManager/DevelopmentManager.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
EU5::RegionManager prepareRegions()
{
	EU5::RegionManager regionManager;
	std::stringstream input;
	input << "europe = { western_europe = { scandinavian_region = { svealand_area = { uppland_province = { stockholm norrtalje uppsala } } } } }\n";
	regionManager.loadRegions(input);
	return regionManager;
}

EU5::VanillaBlock prepareFormula()
{
	std::stringstream input;
	input << "base = -2\n";
	input << "coastal = 5 # multiplies by natural harbor suitability\n";
	input << "scandinavian_region = 10\n";
	input << "svealand_area = 4\n";
	input << "uppland_province = 1.5\n";
	input << "stockholm = 3\n";
	return EU5::VanillaBlock(input);
}
} // namespace

TEST(EU5World_DevelopmentManagerTests, vanillaFormulaIsKeptAsItWas)
{
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareFormula());

	EXPECT_TRUE(developmentManager.isVanilla());
	EXPECT_THAT(developmentManager.getFormula(),
		 testing::ElementsAre(std::pair<std::string, std::string>{"base", "-2"},
			  std::pair<std::string, std::string>{"coastal", "5"},
			  std::pair<std::string, std::string>{"scandinavian_region", "10"},
			  std::pair<std::string, std::string>{"svealand_area", "4"},
			  std::pair<std::string, std::string>{"uppland_province", "1.5"},
			  std::pair<std::string, std::string>{"stockholm", "3"}));
}

TEST(EU5World_DevelopmentManagerTests, geographicDevelopmentAddsRegionAreaProvinceAndLocation)
{
	const auto regionManager = prepareRegions();
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareFormula());

	EXPECT_DOUBLE_EQ(18.5, developmentManager.getGeographicDevelopment("stockholm", regionManager)); // 10 + 4 + 1.5 + 3
	EXPECT_DOUBLE_EQ(15.5, developmentManager.getGeographicDevelopment("uppsala", regionManager));	 // no term of its own
	EXPECT_DOUBLE_EQ(0.0, developmentManager.getGeographicDevelopment("atlantis", regionManager));	 // nowhere at all
}

TEST(EU5World_DevelopmentManagerTests, locationsArePinnedToWhatWeWantThem)
{
	const auto regionManager = prepareRegions();
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareFormula());

	developmentManager.setGeographicDevelopment("stockholm", 25.0, regionManager);
	developmentManager.setGeographicDevelopment("uppsala", 8.25, regionManager);

	EXPECT_FALSE(developmentManager.isVanilla());
	EXPECT_DOUBLE_EQ(25.0, developmentManager.getGeographicDevelopment("stockholm", regionManager));
	EXPECT_DOUBLE_EQ(8.25, developmentManager.getGeographicDevelopment("uppsala", regionManager));
	EXPECT_DOUBLE_EQ(15.5, developmentManager.getGeographicDevelopment("norrtalje", regionManager)); // untouched

	// Vanilla's stockholm = 3 is gone, ours replaces it. Region, area and province stay for the places CK3 did not know.
	EXPECT_THAT(developmentManager.getFormula(),
		 testing::ElementsAre(std::pair<std::string, std::string>{"base", "-2"},
			  std::pair<std::string, std::string>{"coastal", "5"},
			  std::pair<std::string, std::string>{"scandinavian_region", "10"},
			  std::pair<std::string, std::string>{"svealand_area", "4"},
			  std::pair<std::string, std::string>{"uppland_province", "1.5"},
			  std::pair<std::string, std::string>{"stockholm", "9.5"},
			  std::pair<std::string, std::string>{"uppsala", "-7.25"}));
}

TEST(EU5World_DevelopmentManagerTests, locationsOffTheMapAreNotPinned)
{
	const auto regionManager = prepareRegions();
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareFormula());

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	developmentManager.setGeographicDevelopment("atlantis", 25.0, regionManager);
	std::cout.rdbuf(stdOutBuf);

	EXPECT_TRUE(developmentManager.isVanilla());
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] Cannot set development for atlantis, it is not on EU5's map."));
}

TEST(EU5World_DevelopmentManagerTests, brokenTermsAreDropped)
{
	std::stringstream input;
	input << "base = -2\n";
	input << "broken = { 1 2 }\n";
	input << "nonsense = lots\n";
	EU5::DevelopmentManager developmentManager;

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	developmentManager.loadVanillaFormula(EU5::VanillaBlock(input));
	std::cout.rdbuf(stdOutBuf);

	EXPECT_THAT(developmentManager.getFormula(), testing::ElementsAre(std::pair<std::string, std::string>{"base", "-2"}));
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] Development term broken is not a simple value. Dropping it."));
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] Development term nonsense = lots is not a number. Dropping it."));
}

namespace
{
EU5::VanillaBlock prepareLandFormula()
{
	std::stringstream input;
	input << "base = -2\n";
	input << "coastal = 5\n";
	input << "river = 0.5\n";
	input << "farmland = 3\n";
	input << "mediterranean = 2\n";
	input << "hills = -2\n";
	input << "flatland = 1\n";
	return EU5::VanillaBlock(input);
}

mappers::DevTerrainMapper prepareTerrain()
{
	std::stringstream input;
	input << "vegetation = { farmland = 5.3 }\n";
	input << "climate = { mediterranean = 5 subpolar = -1.2 }\n";
	input << "topography = { hills = -5.8 }\n";
	input << "coastal = 2.8\n";
	input << "coastal_times_harbor = no\n";
	input << "river = { 1 = 1.3 2 = 2.7 }\n";
	input << "lake_shore = 1.5\n";
	mappers::DevTerrainMapper mapper;
	mapper.loadMappingRules(input);
	return mapper;
}

const std::map<std::string, std::string> sicily = {{"vegetation", "farmland"}, {"climate", "mediterranean"}, {"topography", "hills"}};
} // namespace

TEST(EU5World_DevelopmentManagerTests, landTermsAddBaseTraitsCoastAndRiver)
{
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareLandFormula());

	EXPECT_DOUBLE_EQ(1.0, developmentManager.getLandTerms(sicily, false, 0.0, 0)); // -2 + 3 + 2 - 2
	EXPECT_DOUBLE_EQ(5.0, developmentManager.getLandTerms(sicily, true, 0.6, 2));	 // + 5 x 0.6 + 0.5 x 2
	EXPECT_DOUBLE_EQ(-2.0, developmentManager.getLandTerms({}, true, 0.0, 0));		 // a port with no harbour suitability
}

TEST(EU5World_DevelopmentManagerTests, terrainDifferenceIsOursMinusVanillas)
{
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareLandFormula());
	const auto terrain = prepareTerrain();

	// (5.3 - 3) + (5 - 2) + (-5.8 + 2) = 1.5
	EXPECT_NEAR(1.5, developmentManager.getTerrainDifference(terrain, sicily, false, 0.0, 0, false), 0.0001);
	// + coast 2.8 (no harbour factor) - 5 x 0.6 + river size 2: 2.7 - 1 + lake shore 1.5
	EXPECT_NEAR(1.5 - 0.2 + 1.7 + 1.5, developmentManager.getTerrainDifference(terrain, sicily, true, 0.6, 2, true), 0.0001);
	// flatland isn't in our file: vanilla's term stays, no difference. subpolar has no vanilla term: counted from 0.
	EXPECT_NEAR(-1.2, developmentManager.getTerrainDifference(terrain, {{"topography", "flatland"}, {"climate", "subpolar"}}, false, 0.0, 0, false), 0.0001);
}

TEST(EU5World_DevelopmentManagerTests, ourLandTermsCanReplaceVanillasInTheFormula)
{
	EU5::DevelopmentManager developmentManager;
	developmentManager.loadVanillaFormula(prepareLandFormula());
	developmentManager.overrideLandTerms(prepareTerrain());

	EXPECT_THAT(developmentManager.getFormula(),
		 testing::ElementsAre(std::pair<std::string, std::string>{"base", "-2"},
			  std::pair<std::string, std::string>{"coastal", "2.8"},
			  std::pair<std::string, std::string>{"river", "1.3"}, // size 1's value: EU5 multiplies it by the size
			  std::pair<std::string, std::string>{"farmland", "5.3"},
			  std::pair<std::string, std::string>{"mediterranean", "5"},
			  std::pair<std::string, std::string>{"hills", "-5.8"},
			  std::pair<std::string, std::string>{"flatland", "1"},
			  std::pair<std::string, std::string>{"subpolar", "-1.2"})); // a new key goes last
	EXPECT_NEAR(-2 + 5.3 + 5 - 5.8, developmentManager.getLandTerms(sicily, false, 0.0, 0), 0.0001);
}
