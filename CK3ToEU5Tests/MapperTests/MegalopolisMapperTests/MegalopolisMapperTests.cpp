#include "MegalopolisMapper/MegalopolisMapper.h"
#include "gtest/gtest.h"
#include <sstream>

TEST(Mappers_MegalopolisMapperTests, thresholdsDefaultToTheShippedValues)
{
	const mappers::MegalopolisMapper mapper;

	EXPECT_DOUBLE_EQ(75.0, mapper.getMinDevelopment());
	EXPECT_EQ(20, mapper.getMinLocations());
	EXPECT_EQ(8, mapper.getMaxCount());
}

TEST(Mappers_MegalopolisMapperTests, thresholdsCanBeLoaded)
{
	std::stringstream input;
	input << "min_development = 60.5\n";
	input << "min_locations = -3\n"; // nonsense: 0
	input << "max_count = 2\n";
	mappers::MegalopolisMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_DOUBLE_EQ(60.5, mapper.getMinDevelopment());
	EXPECT_EQ(0, mapper.getMinLocations());
	EXPECT_EQ(2, mapper.getMaxCount());
}
