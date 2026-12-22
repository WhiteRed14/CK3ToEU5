#include "RepublicSplit/RepublicSplit.h"
#include "SetupTemplateLoader/SetupTemplateLoader.h"
#include "VanillaSetupLoader/VanillaCountry.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>
using EU5::RepublicSplit::BaronyCandidate;
using EU5::RepublicSplit::BaronyRules;
using testing::ElementsAre;

namespace
{
std::vector<BaronyCandidate> someBaronies()
{
	// barony, kind, liege, development, building levels, own location
	return {{"b_lubeck", "republic", "k_saxony", 40.0, 12, true},
		 {"b_hamburg", "republic", "k_saxony", 45.0, 10, true},
		 {"b_bremen", "republic", "k_saxony", 35.0, 9, true},
		 {"b_stade", "republic", "k_saxony", 31.0, 8, true},
		 {"b_cologne", "theocracy", "k_lotharingia", 50.0, 15, true},
		 {"b_trier", "theocracy", "k_lotharingia", 30.0, 3, true},
		 {"b_aachen", "republic", "k_lotharingia", 38.0, 11, false}};
}
} // namespace

TEST(EU5World_RepublicSplitTests, thresholdsPickTheBestDevelopedFirst)
{
	BaronyRules rules;
	rules.minDevelopment = 33.0;
	rules.minBuildings = 9;

	EXPECT_THAT(EU5::RepublicSplit::pickBaronies(someBaronies(), rules), ElementsAre("b_cologne", "b_hamburg", "b_lubeck", "b_aachen", "b_bremen"));
}

TEST(EU5World_RepublicSplitTests, perLiegeCapAndOwnLocationLimitThem)
{
	BaronyRules rules;
	rules.minDevelopment = 30.0;
	rules.minBuildings = 0;
	rules.perLiegeMax = 2;
	rules.ownLocationOnly = true;

	// Saxony gives its two best; Aachen shares its location, so Lotharingia gives Cologne and Trier.
	EXPECT_THAT(EU5::RepublicSplit::pickBaronies(someBaronies(), rules), ElementsAre("b_cologne", "b_hamburg", "b_lubeck", "b_trier"));
}

TEST(EU5World_RepublicSplitTests, aQuotaPerKindReplacesTheThresholds)
{
	BaronyRules rules;
	rules.quota = std::map<std::string, int>{{"republic", 2}}; // no theocracy wanted

	EXPECT_THAT(EU5::RepublicSplit::pickBaronies(someBaronies(), rules), ElementsAre("b_hamburg", "b_lubeck"));
}

TEST(EU5World_RepublicSplitTests, tiesGoByNameSoEveryRunAgrees)
{
	BaronyRules rules;
	const std::vector<BaronyCandidate> candidates = {{"b_zwolle", "republic", "x", 20.0, 5, true}, {"b_arnhem", "republic", "y", 20.0, 5, true}};

	EXPECT_THAT(EU5::RepublicSplit::pickBaronies(candidates, rules), ElementsAre("b_arnhem", "b_zwolle"));
}

TEST(EU5World_RepublicSplitTests, aVanillaCountrysGovernmentIsItsOwnOrItsTemplates)
{
	EU5::SetupTemplateLoader templates;
	std::stringstream freeCity("government = { type = republic heir_selection = oligarchic_elective parliament = { parliament_type = estate_parliament } }");
	templates.loadSetupTemplate("catholic_free_city", freeCity);
	std::stringstream monarchy("government = { centralization_vs_decentralization = 20 }");
	templates.loadSetupTemplate("catholic_monarchy", monarchy);

	std::stringstream lubeck;
	lubeck << "capital = lubeck\n";
	lubeck << "include = \"catholic_free_city\"\n";
	lubeck << "government = { ruler = random }\n";
	EXPECT_EQ("republic", EU5::RepublicSplit::vanillaGovernmentType(EU5::VanillaCountry(lubeck), templates));

	std::stringstream cologne;
	cologne << "include = \"catholic_free_city\"\n";
	cologne << "government = { type = theocracy ruler = random }\n"; // its own type wins
	EXPECT_EQ("theocracy", EU5::RepublicSplit::vanillaGovernmentType(EU5::VanillaCountry(cologne), templates));

	std::stringstream sweden;
	sweden << "include = \"catholic_monarchy\"\n";
	sweden << "government = { parliament = { parliament_type = estate_parliament } }\n"; // parliament_type is no type
	EXPECT_FALSE(EU5::RepublicSplit::vanillaGovernmentType(EU5::VanillaCountry(sweden), templates));
}
