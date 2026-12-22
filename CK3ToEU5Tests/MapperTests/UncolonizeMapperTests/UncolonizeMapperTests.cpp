#include "UncolonizeMapper/UncolonizeMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>

TEST(Mappers_UncolonizeMapperTests, withoutAFileTheShippedValuesHold)
{
	std::stringstream input;
	mappers::UncolonizeMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_THAT(mapper.getGovernments(), testing::ElementsAre("steppe_horde", "tribe"));
	EXPECT_DOUBLE_EQ(3.0, mapper.getOutskirtsMaxDevelopment());
	EXPECT_DOUBLE_EQ(3.0, mapper.getRealmMaxDevelopment());
	EXPECT_EQ(10, mapper.getRealmMaxLocations());
}

TEST(Mappers_UncolonizeMapperTests, theFileReplacesListsAndNumbers)
{
	std::stringstream input;
	input << "governments = { tribe monarchy }\n";
	input << "outskirts_max_development = 1.5\n";
	input << "realm_max_development = 4\n";
	input << "realm_max_locations = -3\n"; // nonsense: no realm is small enough
	input << "something_else = { 1 2 }\n";
	mappers::UncolonizeMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_THAT(mapper.getGovernments(), testing::ElementsAre("monarchy", "tribe"));
	EXPECT_DOUBLE_EQ(1.5, mapper.getOutskirtsMaxDevelopment());
	EXPECT_DOUBLE_EQ(4.0, mapper.getRealmMaxDevelopment());
	EXPECT_EQ(0, mapper.getRealmMaxLocations());
}
