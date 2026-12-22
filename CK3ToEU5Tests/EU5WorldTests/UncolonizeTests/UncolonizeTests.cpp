#include "Uncolonize/Uncolonize.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
using EU5::Uncolonize::LandLocation;
using EU5::Uncolonize::RealmLand;
using enum Configuration::UNCOLONIZE;

// A tribe at home in area_a, with a built-up place and a thin one away from home; a small poor tribe; a big poor tribe; and a
// kingdom that isn't eligible.
std::vector<RealmLand> realms()
{
	return {
		 {"TRI",
			  true,
			  "area_a",
			  {{"home", "area_a", 0.5, true}, {"home_thin", "area_a", 0.2, true}, {"far_built", "area_b", 8.0, true}, {"far_thin", "area_b", 1.0, false}}},
		 {"SMA", true, "area_c", {{"small_1", "area_c", 1.0, true}, {"small_2", "area_d", 2.0, false}}},
		 {"BIG", true, "area_e", {{"big_1", "area_e", 1.0, true}, {"big_2", "area_e", 1.0, true}, {"big_3", "area_f", 1.0, true}}},
		 {"KIN", false, "area_g", {{"kin_1", "area_g", 0.1, true}, {"kin_2", "area_h", 0.1, false}}},
	};
}
} // namespace

TEST(EU5World_UncolonizeTests, outskirtsAreThinLandAwayFromTheCapitalsArea)
{
	const EU5::Uncolonize::Rules rules{3.0, 3.0, 2};
	EXPECT_THAT(EU5::Uncolonize::pickUncolonized(realms(), Outskirts, rules), testing::ElementsAre("big_3", "far_thin", "small_2"));
}

TEST(EU5World_UncolonizeTests, wholeRealmsMustBeSmallAndPoor)
{
	// SMA has 2 locations averaging 1.5; BIG has 3, one too many; TRI averages 2.4 but has 4.
	const EU5::Uncolonize::Rules rules{3.0, 3.0, 2};
	EXPECT_THAT(EU5::Uncolonize::pickUncolonized(realms(), WholeRealms, rules), testing::ElementsAre("small_1", "small_2"));
}

TEST(EU5World_UncolonizeTests, bothTakeWholeRealmsThenTheOthersOutskirts)
{
	const EU5::Uncolonize::Rules rules{3.0, 3.0, 2};
	EXPECT_THAT(EU5::Uncolonize::pickUncolonized(realms(), OutskirtsAndRealms, rules), testing::ElementsAre("big_3", "far_thin", "small_1", "small_2"));
}

TEST(EU5World_UncolonizeTests, vanillaEmptyTakesWhatNoVanillaCountryOwns)
{
	// kin_2 is vanilla's empty land too, but KIN isn't eligible.
	EXPECT_THAT(EU5::Uncolonize::pickUncolonized(realms(), VanillaEmpty, {}), testing::ElementsAre("far_thin", "small_2"));
}

TEST(EU5World_UncolonizeTests, noneAndARealmWithoutCapitalTakeNoOutskirts)
{
	auto noCapital = realms();
	for (auto& realm: noCapital)
		realm.capitalArea.clear();
	EXPECT_TRUE(EU5::Uncolonize::pickUncolonized(noCapital, Outskirts, {}).empty());
	EXPECT_TRUE(EU5::Uncolonize::pickUncolonized(realms(), None, {}).empty());
}

TEST(EU5World_UncolonizeTests, theMostPeopleWinTheFirstKeyBreaksTies)
{
	EXPECT_EQ("sami", EU5::Uncolonize::dominant({{"finnish", 2.0}, {"sami", 3.5}}));
	EXPECT_EQ("finnish", EU5::Uncolonize::dominant({{"finnish", 2.0}, {"sami", 2.0}}));
	EXPECT_EQ("", EU5::Uncolonize::dominant({}));
	EXPECT_EQ("", EU5::Uncolonize::dominant({{"nobody", 0.0}}));
}

TEST(EU5World_UncolonizeTests, aKeyAlwaysGetsTheSameMutedColor)
{
	const auto color = EU5::Uncolonize::pickColor("Z00sami");
	EXPECT_EQ(color, EU5::Uncolonize::pickColor("Z00sami"));
	EXPECT_NE(color, EU5::Uncolonize::pickColor("Z01sami"));
	for (const auto channel: color)
	{
		EXPECT_GE(channel, 70);
		EXPECT_LE(channel, 189);
	}
}
