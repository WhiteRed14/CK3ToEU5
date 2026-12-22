#include "RepublicsTheocraciesMapper/RepublicsTheocraciesMapper.h"
#include "gtest/gtest.h"
#include <sstream>

TEST(Mappers_RepublicsTheocraciesMapperTests, withoutAFileTheShippedValuesHold)
{
	std::stringstream input;
	mappers::RepublicsTheocraciesMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("republic", mapper.getKind("republic_government"));
	EXPECT_EQ("republic", mapper.getKind("merchant_government"));
	EXPECT_EQ("theocracy", mapper.getKind("theocracy_government"));
	EXPECT_EQ("theocracy", mapper.getKind("ecclesiastical_government"));
	EXPECT_EQ("", mapper.getKind("feudal_government"));
	EXPECT_EQ("", mapper.getKind("holy_order_government")); // orders are independent or landless anyway
	EXPECT_DOUBLE_EQ(30.0, mapper.getMinBaronyDevelopment());
	EXPECT_EQ(8, mapper.getMinBaronyBuildings());
	EXPECT_EQ(3, mapper.getPerLiegeMax());
	EXPECT_EQ("italy_region", mapper.getItaly());
	EXPECT_EQ("europe", mapper.getEurope());
}

TEST(Mappers_RepublicsTheocraciesMapperTests, theFileReplacesListsAndNumbers)
{
	std::stringstream input;
	input << "republic_governments = { republic_government }\n";
	input << "theocracy_governments = { theocracy_government holy_order_government }\n";
	input << "min_barony_development = 12.5\n";
	input << "min_barony_buildings = 4\n";
	input << "per_liege_max = -2\n"; // nonsense: none per liege
	input << "italy = lombardy_region\n";
	input << "europe = eurasia\n";
	mappers::RepublicsTheocraciesMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("republic", mapper.getKind("republic_government"));
	EXPECT_EQ("", mapper.getKind("merchant_government")); // the list replaced the default one
	EXPECT_EQ("theocracy", mapper.getKind("holy_order_government"));
	EXPECT_EQ("", mapper.getKind("ecclesiastical_government"));
	EXPECT_DOUBLE_EQ(12.5, mapper.getMinBaronyDevelopment());
	EXPECT_EQ(4, mapper.getMinBaronyBuildings());
	EXPECT_EQ(0, mapper.getPerLiegeMax());
	EXPECT_EQ("lombardy_region", mapper.getItaly());
	EXPECT_EQ("eurasia", mapper.getEurope());
}
