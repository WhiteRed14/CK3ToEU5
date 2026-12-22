#include "SetupTemplateLoader/SetupTemplateLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(EU5World_SetupTemplateLoaderTests, aTemplateTellsItsCentralizationAndLaws)
{
	std::stringstream input;
	input << "starting_technology_level = 3\n";
	input << "government = {\n";
	input << "\ttype = monarchy\n";
	input << "\tcentralization_vs_decentralization = 40\n";
	input << "\tprivilege = { auxilium_et_consilium }\n";
	input << "\tlaws = { marriage_law = monogamous_marriage heir_religion_law = heir_same_religion }\n";
	input << "}\n";
	EU5::SetupTemplateLoader loader;
	loader.loadSetupTemplate("catholic_monarchy", input);

	const auto& setupTemplate = loader.getSetupTemplate("catholic_monarchy");
	ASSERT_TRUE(setupTemplate);
	EXPECT_EQ(40, setupTemplate->centralization);
	EXPECT_THAT(setupTemplate->laws,
		 testing::UnorderedElementsAre(testing::Pair("marriage_law", "monogamous_marriage"), testing::Pair("heir_religion_law", "heir_same_religion")));
	EXPECT_EQ("monogamous_marriage", setupTemplate->getLaw("marriage_law"));
	EXPECT_FALSE(setupTemplate->getLaw("succession_law"));
}

TEST(EU5World_SetupTemplateLoaderTests, aTemplateWithoutAGovernmentSaysNothingAndAnUnknownOneIsNone)
{
	std::stringstream input;
	input << "discovered_regions = { france_region }\n";
	EU5::SetupTemplateLoader loader;
	loader.loadSetupTemplate("expl_western_europe", input);

	const auto& setupTemplate = loader.getSetupTemplate("expl_western_europe");
	ASSERT_TRUE(setupTemplate);
	EXPECT_FALSE(setupTemplate->centralization);
	EXPECT_TRUE(setupTemplate->laws.empty());
	EXPECT_FALSE(setupTemplate->getLaw("marriage_law"));
	EXPECT_FALSE(loader.getSetupTemplate("nonsense"));
}

TEST(EU5World_SetupTemplateLoaderTests, aCentralizationThatIsNoNumberIsIgnored)
{
	std::stringstream input;
	input << "government = { centralization_vs_decentralization = lots }\n";
	EU5::SetupTemplateLoader loader;

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	loader.loadSetupTemplate("broken", input);
	std::cout.rdbuf(stdOutBuf);

	EXPECT_FALSE(loader.getSetupTemplate("broken")->centralization);
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] A setup template's centralization_vs_decentralization of lots is not a number."));
}

TEST(EU5World_SetupTemplateLoaderTests, aTemplateTellsItsGovernmentType)
{
	std::stringstream freeCity("government = { type = republic heir_selection = oligarchic_elective }");
	std::stringstream plain("government = { centralization_vs_decentralization = 10 }");
	EU5::SetupTemplateLoader loader;
	loader.loadSetupTemplate("catholic_free_city", freeCity);
	loader.loadSetupTemplate("plain", plain);

	EXPECT_EQ("republic", loader.getSetupTemplate("catholic_free_city")->governmentType);
	EXPECT_FALSE(loader.getSetupTemplate("plain")->governmentType);
}
