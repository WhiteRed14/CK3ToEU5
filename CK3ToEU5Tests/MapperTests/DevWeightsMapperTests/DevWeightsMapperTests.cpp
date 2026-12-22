#include "DevWeightsMapper/DevWeightsMapper.h"
#include "gtest/gtest.h"

TEST(Mappers_DevWeightsMapperTests, WeightsDefaultToTheShippedValues)
{
	const mappers::DevWeightsMapper mapper;

	EXPECT_DOUBLE_EQ(8, mapper.getDevFromHolding());
	EXPECT_DOUBLE_EQ(4, mapper.getDevFromSize());
	EXPECT_DOUBLE_EQ(0.5, mapper.getDevFromBuilding());
	EXPECT_DOUBLE_EQ(0.1, mapper.getDevFromProsperity());
}

TEST(Mappers_DevWeightsMapperTests, WeightsCanBeLoaded)
{
	std::stringstream input;
	input << "dev_from_holding = 3\n";
	input << "dev_from_size = 2.5\n";
	input << "dev_from_building = 0.25\n";
	input << "dev_from_prosperity = 0.2\n";
	mappers::DevWeightsMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_DOUBLE_EQ(3, mapper.getDevFromHolding());
	EXPECT_DOUBLE_EQ(2.5, mapper.getDevFromSize());
	EXPECT_DOUBLE_EQ(0.25, mapper.getDevFromBuilding());
	EXPECT_DOUBLE_EQ(0.2, mapper.getDevFromProsperity());
}

TEST(Mappers_DevWeightsMapperTests, BaronyDevelopmentFollowsTheFormula)
{
	const mappers::DevWeightsMapper mapper;

	EXPECT_DOUBLE_EQ(19.5, mapper.getBaronyDevelopment(2, 15)); // the file's own example
	EXPECT_DOUBLE_EQ(8, mapper.getBaronyDevelopment(1, 0));
	EXPECT_DOUBLE_EQ(8, mapper.getBaronyDevelopment(0, -5)); // broken input is clamped
}

TEST(Mappers_DevWeightsMapperTests, CurvesDefaultToTheShippedValues)
{
	const mappers::DevWeightsMapper mapper;

	EXPECT_DOUBLE_EQ(4.25, mapper.getDevFromSizeRoot());
	EXPECT_DOUBLE_EQ(2.25, mapper.getDevFromBuildingRoot());
	EXPECT_DOUBLE_EQ(0.5, mapper.getEmptyBaronyShare());
}

TEST(Mappers_DevWeightsMapperTests, CurvesCanBeLoadedAndTheShareIsClamped)
{
	std::stringstream input;
	input << "dev_from_size_root = 3\n";
	input << "dev_from_building_root = 1.5\n";
	input << "empty_barony_share = 1.7\n";
	mappers::DevWeightsMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_DOUBLE_EQ(3, mapper.getDevFromSizeRoot());
	EXPECT_DOUBLE_EQ(1.5, mapper.getDevFromBuildingRoot());
	EXPECT_DOUBLE_EQ(1.0, mapper.getEmptyBaronyShare());
}

TEST(Mappers_DevWeightsMapperTests, NoInputTickedIsTheStraightFormula)
{
	const mappers::DevWeightsMapper mapper;
	const mappers::DevInputs none;

	EXPECT_FALSE(none.any());
	EXPECT_DOUBLE_EQ(mapper.getBaronyDevelopment(2, 15), mapper.getBaronyDevelopment(2, 15, none));
	EXPECT_DOUBLE_EQ(mapper.getBaronyDevelopment(9, 75), mapper.getBaronyDevelopment(9, 75, none));
}

TEST(Mappers_DevWeightsMapperTests, TickedInputsHaveDiminishingReturns)
{
	const mappers::DevWeightsMapper mapper;
	mappers::DevInputs size;
	size.sizeRoot = true;
	mappers::DevInputs buildings;
	buildings.buildingRoot = true;

	// Size 9 (8 levels above 1): 8 + 4.25 x sqrt(8) instead of 8 + 32; buildings stay straight.
	EXPECT_NEAR(8 + 4.25 * 2.8284271 + 10, mapper.getBaronyDevelopment(9, 20, size), 0.0001);
	// 20 building levels: 2.25 x sqrt(20) = 10.06, about the straight line's 10; 75 levels 19.49 instead of 37.5.
	EXPECT_NEAR(8 + 4 + 10.0623, mapper.getBaronyDevelopment(2, 20, buildings), 0.0001);
	EXPECT_NEAR(8 + 19.4856, mapper.getBaronyDevelopment(1, 75, buildings), 0.0001);
	// Broken input is still clamped.
	EXPECT_DOUBLE_EQ(8, mapper.getBaronyDevelopment(0, -5, buildings));
}
