#include "PopulationWeightsMapper/PopulationWeightsMapper.h"
#include "gtest/gtest.h"
#include <sstream>

namespace
{
mappers::PopulationWeightsMapper prepareMapper()
{
	std::stringstream input;
	input << "dev_base = 10\n";
	input << "rank_town = 1.5 rank_city = 2.5\n";
	input << "vegetation = { farmland = 1 }\n";
	input << "climate = { mediterranean = 1.5 arctic = -0.33 }\n";
	input << "topography = { mountains = -0.5 }\n";
	input << "coastal = 0.25 river = 0.1\n";
	input << "river_widths = { 4 = 1 11 = 4 }\n";
	input << "share_min = 0.2 share_max = 5 rescale_min = 0.4 rescale_max = 3 empty_location_share = 0.3\n";
	mappers::PopulationWeightsMapper mapper;
	mapper.loadMappingRules(input);
	return mapper;
}
const std::map<std::string, std::string> sicily = {{"vegetation", "farmland"}, {"climate", "mediterranean"}, {"topography", "mountains"}};
} // namespace

TEST(Mappers_PopulationWeightsMapperTests, noFactorWeighsTheSameEverywhere)
{
	const auto mapper = prepareMapper();
	const mappers::PopulationFactors none;

	EXPECT_DOUBLE_EQ(1.0, mapper.getWeight(90, "city", sicily, true, 3, none));
}

TEST(Mappers_PopulationWeightsMapperTests, factorsMultiply)
{
	const auto mapper = prepareMapper();
	mappers::PopulationFactors development;
	development.development = true;
	mappers::PopulationFactors rank;
	rank.rank = true;
	mappers::PopulationFactors terrain;
	terrain.terrain = true;
	mappers::PopulationFactors water;
	water.water = true;
	const mappers::PopulationFactors all{true, true, true, true};

	EXPECT_DOUBLE_EQ(100.0, mapper.getWeight(90, "city", sicily, true, 3, development)); // 10 + 90
	EXPECT_DOUBLE_EQ(10.0, mapper.getWeight(-5, "city", sicily, true, 3, development));	 // below 0 counts as 0
	EXPECT_DOUBLE_EQ(2.5, mapper.getWeight(90, "city", sicily, true, 3, rank));
	EXPECT_DOUBLE_EQ(1.0, mapper.getWeight(90, "", sicily, true, 3, rank)); // a village, rank_village not in the file: 1
	EXPECT_DOUBLE_EQ(2.5, mapper.getWeight(90, "city", sicily, true, 3, terrain)); // 2 x 2.5 x 0.5
	EXPECT_DOUBLE_EQ(1.55, mapper.getWeight(90, "city", sicily, true, 3, water)); // 1 + 0.25 + 0.3
	EXPECT_DOUBLE_EQ(100.0 * 2.5 * 2.5 * 1.55, mapper.getWeight(90, "city", sicily, true, 3, all));
}

TEST(Mappers_PopulationWeightsMapperTests, riverWidthsAndLimitsCanBeLoaded)
{
	const auto mapper = prepareMapper();

	EXPECT_EQ(4, mapper.getRiverSize(11));
	EXPECT_EQ(0, mapper.getRiverSize(2));
	EXPECT_DOUBLE_EQ(0.2, mapper.getShareMin());
	EXPECT_DOUBLE_EQ(5.0, mapper.getShareMax());
	EXPECT_DOUBLE_EQ(0.4, mapper.getRescaleMin());
	EXPECT_DOUBLE_EQ(3.0, mapper.getRescaleMax());
	EXPECT_DOUBLE_EQ(0.3, mapper.getEmptyLocationShare());
}

TEST(Mappers_PopulationWeightsMapperTests, limitsDefaultToTheShippedValues)
{
	const mappers::PopulationWeightsMapper mapper;

	EXPECT_DOUBLE_EQ(0.25, mapper.getShareMin());
	EXPECT_DOUBLE_EQ(4.0, mapper.getShareMax());
	EXPECT_DOUBLE_EQ(0.5, mapper.getRescaleMin());
	EXPECT_DOUBLE_EQ(2.0, mapper.getRescaleMax());
	EXPECT_DOUBLE_EQ(0.5, mapper.getEmptyLocationShare());
	EXPECT_DOUBLE_EQ(25.0, mapper.getWeight(0, "city", {}, false, 0, {true, true, false, false})); // (10 + 0) x 2.5
}
