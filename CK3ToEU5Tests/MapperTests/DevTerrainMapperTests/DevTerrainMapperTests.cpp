#include "DevTerrainMapper/DevTerrainMapper.h"
#include "gtest/gtest.h"
#include <sstream>

TEST(Mappers_DevTerrainMapperTests, nothingLoadedGivesNothing)
{
	const mappers::DevTerrainMapper mapper;

	EXPECT_FALSE(mapper.getTraitValue("vegetation", "farmland"));
	EXPECT_DOUBLE_EQ(0.0, mapper.getCoastal());
	EXPECT_FALSE(mapper.isCoastalTimesHarbor());
	EXPECT_DOUBLE_EQ(0.0, mapper.getRiverValue(3));
	EXPECT_EQ(0, mapper.getRiverSize(11));
	EXPECT_DOUBLE_EQ(0.0, mapper.getLakeShore());
}

TEST(Mappers_DevTerrainMapperTests, valuesCanBeLoaded)
{
	std::stringstream input;
	input << "# a comment\n";
	input << "vegetation = { farmland = 5.3 desert = -6.3 }\n";
	input << "climate = { mediterranean = 5 arid = nope }\n"; // not a number: skipped
	input << "topography = { mountains = -11.7 }\n";
	input << "coastal = 2.8\n";
	input << "coastal_times_harbor = yes\n";
	input << "river = { 1 = 1.3 5 = 6.7 }\n";
	input << "river_widths = { 4 = 1 11 = 4 15 = 5 }\n";
	input << "lake_shore = 1.5\n";
	input << "something_else = 3\n";
	mappers::DevTerrainMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_DOUBLE_EQ(5.3, *mapper.getTraitValue("vegetation", "farmland"));
	EXPECT_DOUBLE_EQ(-6.3, *mapper.getTraitValue("vegetation", "desert"));
	EXPECT_DOUBLE_EQ(5.0, *mapper.getTraitValue("climate", "mediterranean"));
	EXPECT_FALSE(mapper.getTraitValue("climate", "arid"));
	EXPECT_FALSE(mapper.getTraitValue("topography", "farmland")); // traits don't mix
	EXPECT_DOUBLE_EQ(-11.7, *mapper.getTraitValue("topography", "mountains"));
	EXPECT_EQ(3, mapper.getTraitValues().size());
	EXPECT_DOUBLE_EQ(2.8, mapper.getCoastal());
	EXPECT_TRUE(mapper.isCoastalTimesHarbor());
	EXPECT_DOUBLE_EQ(6.7, mapper.getRiverValue(5));
	EXPECT_DOUBLE_EQ(0.0, mapper.getRiverValue(2));
	EXPECT_EQ(4, mapper.getRiverSize(11));
	EXPECT_EQ(0, mapper.getRiverSize(1)); // a river's source mark, not a width
	EXPECT_DOUBLE_EQ(1.5, mapper.getLakeShore());
}
