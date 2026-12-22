#include "DevelopmentManager/DevelopmentBalance.h"
#include "gtest/gtest.h"
#include <numeric>
#include <ranges>

namespace
{
using Values = EU5::DevelopmentBalance::Values;

// A province of three: Herat's holding and two empty baronies beside it, like the 1172 test save.
const Values herat = {{"herat", 54.0}, {"karokh", 0.0}, {"adraskan", 6.0}};
const EU5::DevelopmentBalance::Groups heratProvince = {{"herat", "herat_province"}, {"karokh", "herat_province"}, {"adraskan", "herat_province"}};

double total(const Values& values)
{
	const auto numbers = values | std::views::values;
	return std::accumulate(numbers.begin(), numbers.end(), 0.0);
}
} // namespace

TEST(EU5World_DevelopmentBalanceTests, smoothingBlendsWithTheProvinceMeanAndKeepsTheTotal)
{
	const auto smoothed = EU5::DevelopmentBalance::smooth(herat, heratProvince, 0.5); // mean 20

	EXPECT_DOUBLE_EQ(37.0, smoothed.at("herat"));
	EXPECT_DOUBLE_EQ(10.0, smoothed.at("karokh"));
	EXPECT_DOUBLE_EQ(13.0, smoothed.at("adraskan"));
	EXPECT_DOUBLE_EQ(total(herat), total(smoothed));
}

TEST(EU5World_DevelopmentBalanceTests, smoothingLeavesLocationsWithoutAProvinceAlone)
{
	auto values = herat;
	values.emplace("island", 30.0);
	const auto smoothed = EU5::DevelopmentBalance::smooth(values, heratProvince, 0.0);

	EXPECT_DOUBLE_EQ(30.0, smoothed.at("island"));
	EXPECT_DOUBLE_EQ(20.0, smoothed.at("karokh")); // own share 0: the province mean
}

TEST(EU5World_DevelopmentBalanceTests, vanillaBasedMovesVanillaByTheDeviationFromTheAreaMean)
{
	const Values vanilla = {{"herat", 20.0}, {"karokh", 11.0}, {"adraskan", 12.0}};
	const auto based = EU5::DevelopmentBalance::vanillaBased(herat, vanilla, heratProvince, 0.5); // CK3 mean 20

	EXPECT_DOUBLE_EQ(37.0, based.at("herat"));	  // 20 + 0.5 x 34
	EXPECT_DOUBLE_EQ(1.0, based.at("karokh"));	  // 11 - 0.5 x 20
	EXPECT_DOUBLE_EQ(5.0, based.at("adraskan")); // 12 - 0.5 x 14
	// Factor 0: vanilla's map.
	EXPECT_DOUBLE_EQ(11.0, EU5::DevelopmentBalance::vanillaBased(herat, vanilla, heratProvince, 0.0).at("karokh"));
}

TEST(EU5World_DevelopmentBalanceTests, theFloorIsAShareOfVanilla)
{
	const Values vanilla = {{"herat", 20.0}, {"karokh", 11.0}};
	const auto floored = EU5::DevelopmentBalance::applyFloor(herat, vanilla, 0.6);

	EXPECT_DOUBLE_EQ(54.0, floored.at("herat"));
	EXPECT_DOUBLE_EQ(6.6, floored.at("karokh"));
	EXPECT_DOUBLE_EQ(6.0, floored.at("adraskan")); // no vanilla value: unchanged
}

TEST(EU5World_DevelopmentBalanceTests, theCapSharesTheExcessWithTheLowestOfTheArea)
{
	// Land value = value + other terms. Herat's land is 54 + 4 = 58: 10 above the cap of 48.
	const Values other = {{"herat", 4.0}, {"karokh", -2.0}};
	const auto capped = EU5::DevelopmentBalance::capAndShare(herat, other, heratProvince, 48.0);

	EXPECT_DOUBLE_EQ(44.0, capped.at("herat")); // 48 - 4
	// Land values were karokh -2, adraskan 6: the 10 raise karokh to 6 (8 used), then both by 1.
	EXPECT_DOUBLE_EQ(9.0, capped.at("karokh"));		// land 7
	EXPECT_DOUBLE_EQ(7.0, capped.at("adraskan")); // land 7
	EXPECT_DOUBLE_EQ(total(herat), total(capped));
}

TEST(EU5World_DevelopmentBalanceTests, theCapNeverLiftsAnyoneAboveIt)
{
	const Values values = {{"a", 100.0}, {"b", 40.0}, {"c", 45.0}};
	const EU5::DevelopmentBalance::Groups area = {{"a", "x"}, {"b", "x"}, {"c", "x"}};
	const auto capped = EU5::DevelopmentBalance::capAndShare(values, {}, area, 48.0);

	EXPECT_DOUBLE_EQ(48.0, capped.at("a"));
	EXPECT_DOUBLE_EQ(48.0, capped.at("b"));
	EXPECT_DOUBLE_EQ(48.0, capped.at("c")); // the area is full: the rest of the 52 is lost
}

TEST(EU5World_DevelopmentBalanceTests, theCapCutsLocationsWithoutAnArea)
{
	const Values values = {{"island", 60.0}, {"rock", 10.0}};
	const auto capped = EU5::DevelopmentBalance::capAndShare(values, {{"island", 3.0}}, {}, 48.0);

	EXPECT_DOUBLE_EQ(45.0, capped.at("island"));
	EXPECT_DOUBLE_EQ(10.0, capped.at("rock")); // nobody to share with
}
