#include "BuildingCountriesMapper/BuildingCountriesMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>

TEST(Mappers_BuildingCountriesMapperTests, withoutAFileTheShippedValuesHold)
{
	std::stringstream input;
	mappers::BuildingCountriesMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_THAT(mapper.getHansaTags(), testing::ElementsAre("HSA"));
	EXPECT_THAT(mapper.getBankTags(), testing::ElementsAre("ACC", "BRD", "PRZ"));
	EXPECT_THAT(mapper.getHansaRegions(), testing::ElementsAre("baltic_region", "north_german_region", "scandinavian_region"));
	EXPECT_THAT(mapper.getBankSeatRegions(), testing::ElementsAre("italy_region"));
	EXPECT_THAT(mapper.getReligionGroups(), testing::ElementsAre("christian"));
	EXPECT_THAT(mapper.getClanGovernments(), testing::ElementsAre("japan_administrative_government", "japan_feudal_government"));
	EXPECT_EQ(2, mapper.getClanShoen());
	EXPECT_EQ(2, mapper.getClanYamashiro());
}

TEST(Mappers_BuildingCountriesMapperTests, theFileReplacesListsAndNumbers)
{
	std::stringstream input;
	input << "hansa_tags = { HSA LUB }\n";
	input << "bank_tags = { PRZ }\n";
	input << "hansa_regions = { baltic_region }\n";
	input << "bank_seat_regions = { italy_region france_region }\n";
	input << "religion_groups = { christian muslim }\n";
	input << "clan_governments = { japan_feudal_government }\n";
	input << "clan_shoen = 4\n";
	input << "clan_yamashiro = -1\n"; // nonsense: none
	mappers::BuildingCountriesMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_THAT(mapper.getHansaTags(), testing::ElementsAre("HSA", "LUB"));
	EXPECT_THAT(mapper.getBankTags(), testing::ElementsAre("PRZ"));
	EXPECT_THAT(mapper.getHansaRegions(), testing::ElementsAre("baltic_region"));
	EXPECT_THAT(mapper.getBankSeatRegions(), testing::ElementsAre("france_region", "italy_region"));
	EXPECT_THAT(mapper.getReligionGroups(), testing::ElementsAre("christian", "muslim"));
	EXPECT_THAT(mapper.getClanGovernments(), testing::ElementsAre("japan_feudal_government"));
	EXPECT_EQ(4, mapper.getClanShoen());
	EXPECT_EQ(0, mapper.getClanYamashiro());
}
