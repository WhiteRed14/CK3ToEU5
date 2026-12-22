#include "DevBalanceMapper/DevBalanceMapper.h"
#include "gtest/gtest.h"
#include <sstream>

TEST(Mappers_DevBalanceMapperTests, settingsDefaultToTheShippedValues)
{
	const mappers::DevBalanceMapper mapper;

	EXPECT_DOUBLE_EQ(0.5, mapper.getOwnShare());
	EXPECT_DOUBLE_EQ(0.5, mapper.getDeviationFactor());
	EXPECT_DOUBLE_EQ(0.6, mapper.getFloor());
	EXPECT_DOUBLE_EQ(43.0, mapper.getCap());
}

TEST(Mappers_DevBalanceMapperTests, settingsCanBeLoadedAndSharesAreClamped)
{
	std::stringstream input;
	input << "own_share = 1.5\n";
	input << "deviation_factor = -1\n";
	input << "floor = 0.8\n";
	input << "cap = 50\n";
	mappers::DevBalanceMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_DOUBLE_EQ(1.0, mapper.getOwnShare());
	EXPECT_DOUBLE_EQ(0.0, mapper.getDeviationFactor());
	EXPECT_DOUBLE_EQ(0.8, mapper.getFloor());
	EXPECT_DOUBLE_EQ(50.0, mapper.getCap());
}
