#include "BuildingCountries/BuildingCountries.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <ranges>

namespace
{
using EU5::BuildingCountries::PlacedBuilding;
using EU5::BuildingCountries::Site;

// Two areas: in area_a a city, a town and a village; in area_b a lone village.
std::map<std::string, Site> sites()
{
	return {{"lubeck", {"lubeck", "area_a", 40.0, true, true}},
		 {"wismar", {"wismar", "area_a", 30.0, true, true}},
		 {"village", {"village", "area_a", 5.0, false, true}},
		 {"lonely", {"lonely", "area_b", 2.0, false, true}}};
}

std::vector<PlacedBuilding> kontors()
{
	return {{"hanseatic_kontor", 2, "HSA", "lubeck"}, {"hanseatic_kontor", 1, "HSA", "village"}, {"hanseatic_kontor", 1, "HSA", "lonely"}};
}
} // namespace

TEST(EU5World_BuildingCountriesTests, allVanillaSitesKeepEveryBuilding)
{
	EXPECT_EQ(kontors(), EU5::BuildingCountries::placeVanillaBuildings(kontors(), Configuration::BANKSHANSASITES::AllVanilla, sites()));
}

TEST(EU5World_BuildingCountriesTests, townsOnlyDropsTheVillages)
{
	EXPECT_THAT(EU5::BuildingCountries::placeVanillaBuildings(kontors(), Configuration::BANKSHANSASITES::TownsOnly, sites()),
		 testing::ElementsAre(PlacedBuilding{"hanseatic_kontor", 2, "HSA", "lubeck"}));
}

TEST(EU5World_BuildingCountriesTests, nearestTownMovesToTheBestFreeTownOfTheArea)
{
	// lubeck has a kontor already, so the village's goes to wismar; area_b has no town, so lonely's goes.
	EXPECT_THAT(EU5::BuildingCountries::placeVanillaBuildings(kontors(), Configuration::BANKSHANSASITES::NearestTown, sites()),
		 testing::ElementsAre(PlacedBuilding{"hanseatic_kontor", 2, "HSA", "lubeck"}, PlacedBuilding{"hanseatic_kontor", 1, "HSA", "wismar"}));
}

TEST(EU5World_BuildingCountriesTests, sitesAreTheMostDevelopedFittingTowns)
{
	auto list = std::vector<Site>{};
	for (const auto& site: sites() | std::views::values)
		list.emplace_back(site);
	list.emplace_back(Site{"pagan_city", "area_c", 90.0, true, false}); // doesn't fit (its owner's religion)
	EXPECT_THAT(EU5::BuildingCountries::pickSites(list, 5, {}), testing::ElementsAre("lubeck", "wismar"));
	EXPECT_THAT(EU5::BuildingCountries::pickSites(list, 1, {}), testing::ElementsAre("lubeck"));
	EXPECT_THAT(EU5::BuildingCountries::pickSites(list, 5, {"lubeck"}), testing::ElementsAre("wismar"));
}

TEST(EU5World_BuildingCountriesTests, theBiggestBuildingGoesToTheBestSite)
{
	const std::vector<PlacedBuilding> vanilla{{"hanseatic_kontor", 1, "HSA", "x"},
		 {"hanseatic_kontor", 3, "HSA", "y"},
		 {"hanseatic_kontor", 2, "HSA", "z"},
		 {"hanseatic_town_hall", 1, "HSA", "x"}};
	EXPECT_THAT(EU5::BuildingCountries::spreadBuildings("HSA", vanilla, {"lubeck", "wismar"}),
		 testing::ElementsAre(PlacedBuilding{"hanseatic_kontor", 3, "HSA", "lubeck"},
			  PlacedBuilding{"hanseatic_kontor", 2, "HSA", "wismar"},
			  PlacedBuilding{"hanseatic_town_hall", 1, "HSA", "lubeck"}));
}

TEST(EU5World_BuildingCountriesTests, aCapitalInAVillageMovesToItsBestTown)
{
	EXPECT_EQ("lubeck", EU5::BuildingCountries::pickCapital("lubeck", {"wismar"}, sites()));
	EXPECT_EQ("wismar", EU5::BuildingCountries::pickCapital("village", {"lonely", "wismar"}, sites()));
	EXPECT_EQ("village", EU5::BuildingCountries::pickCapital("village", {"lonely"}, sites()));
	EXPECT_EQ("prato", EU5::BuildingCountries::pickCapital("prato", {"wismar"}, sites())); // not converted: stays
}

TEST(EU5World_BuildingCountriesTests, aClanHasItsYakataAtHomeThenShoenThenYamashiro)
{
	std::vector<Site> land;
	for (const auto& site: sites() | std::views::values)
		land.emplace_back(site);
	EXPECT_THAT(EU5::BuildingCountries::planClanBuildings("Y00", "village", land, 1, 1),
		 testing::ElementsAre(PlacedBuilding{"yakata", 1, "Y00", "village"},
			  PlacedBuilding{"shoen", 1, "Y00", "lubeck"},
			  PlacedBuilding{"yamashiro", 1, "Y00", "wismar"}));
	EXPECT_THAT(EU5::BuildingCountries::planClanBuildings("Y00", "village", land, 0, 0), testing::ElementsAre(PlacedBuilding{"yakata", 1, "Y00", "village"}));
}
