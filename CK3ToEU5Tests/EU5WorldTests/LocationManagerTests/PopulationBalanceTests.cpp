#include "LocationManager/PopulationBalance.h"
#include "gtest/gtest.h"

namespace
{
using Values = EU5::PopulationBalance::Values;
// An area of three like Herat's: vanilla gives the countryside plenty, CK3 built in the city.
const Values sizes = {{"herat", 6.0}, {"karokh", 3.0}, {"adraskan", 3.0}};
const Values weights = {{"herat", 90.0}, {"karokh", 10.0}, {"adraskan", 20.0}}; // mean 40
const EU5::PopulationBalance::Groups area = {{"herat", "herat_area"}, {"karokh", "herat_area"}, {"adraskan", "herat_area"}};
} // namespace

TEST(EU5World_PopulationBalanceTests, sharingKeepsTheGroupTotal)
{
	const auto shared = EU5::PopulationBalance::share(sizes, weights, area, 0.25, 4.0);

	// Factors 2.25, 0.25, 0.5: 13.5, 0.75, 1.5 = 15.75, scaled back to 12.
	EXPECT_NEAR(13.5 * 12 / 15.75, shared.at("herat"), 1e-9);
	EXPECT_NEAR(0.75 * 12 / 15.75, shared.at("karokh"), 1e-9);
	EXPECT_NEAR(1.5 * 12 / 15.75, shared.at("adraskan"), 1e-9);
	EXPECT_NEAR(12.0, shared.at("herat") + shared.at("karokh") + shared.at("adraskan"), 1e-9);
}

TEST(EU5World_PopulationBalanceTests, sharingClampsTheFactors)
{
	const auto shared = EU5::PopulationBalance::share(sizes, weights, area, 0.5, 2.0);

	// Factors 2 (clamped from 2.25), 0.5 (from 0.25), 0.5: 12, 1.5, 1.5 = 15, scaled to 12.
	EXPECT_NEAR(9.6, shared.at("herat"), 1e-9);
	EXPECT_NEAR(1.2, shared.at("karokh"), 1e-9);
}

TEST(EU5World_PopulationBalanceTests, locationsWithoutAGroupOrWeightsStayPut)
{
	auto withIsland = sizes;
	withIsland.emplace("island", 7.0);
	const auto shared = EU5::PopulationBalance::share(withIsland, weights, area, 0.25, 4.0);
	EXPECT_DOUBLE_EQ(7.0, shared.at("island"));

	const auto unweighed = EU5::PopulationBalance::share(sizes, {}, area, 0.25, 4.0); // every weight 0: nothing to go by
	EXPECT_DOUBLE_EQ(6.0, unweighed.at("herat"));
}

TEST(EU5World_PopulationBalanceTests, rescalingChangesTheTotal)
{
	const auto rescaled = EU5::PopulationBalance::rescale(sizes, weights, area, 0.5, 2.0);

	EXPECT_DOUBLE_EQ(12.0, rescaled.at("herat"));	 // x 2 (2.25 clamped)
	EXPECT_DOUBLE_EQ(1.5, rescaled.at("karokh"));	 // x 0.5 (0.25 clamped)
	EXPECT_DOUBLE_EQ(1.5, rescaled.at("adraskan")); // x 0.5
}

TEST(EU5World_PopulationBalanceTests, theModelSharesTheTotalByWeight)
{
	const auto modelled = EU5::PopulationBalance::model(sizes, weights); // 12 over weights 120

	EXPECT_DOUBLE_EQ(9.0, modelled.at("herat"));
	EXPECT_DOUBLE_EQ(1.0, modelled.at("karokh"));
	EXPECT_DOUBLE_EQ(2.0, modelled.at("adraskan"));
}
