#include "Configuration.h"
#include "ConverterVersion.h"
#include "GameVersion.h"
#include "gtest/gtest.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gmock/gmock-matchers.h>
#include <sstream>
#include <stdexcept>
#include <tuple>

TEST(ConfigurationTests, BrokenCK3PathThrowsException)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installationBROKE\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	const commonItems::ConverterVersion converterVersion;

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, converterVersion), std::runtime_error);
}

TEST(ConfigurationTests, BrokenEU5PathThrowsException)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installationBROKE\"\n";
	const commonItems::ConverterVersion converterVersion;

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, converterVersion), std::runtime_error);
}

TEST(ConfigurationTests, InstallationPathsCanBeUpdatedRetrieved)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n"; // updated with "/game/"
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("TestFiles/ck3installation/game", configuration.getCK3Path());
	EXPECT_EQ("TestFiles/eu5installation/game", configuration.getEU5Path());
}

TEST(ConfigurationTests, SaveAndDocumentsPathsCanBeRetrieved)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "CK3DocDirectory = \"TestFiles/ck3documents\"\n";
	configurationInput << "EU5DocDirectory = \"TestFiles/eu5documents\"\n";
	configurationInput << "SaveGame = \"C:\\autosave.ck3\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("TestFiles/ck3documents", configuration.getCK3DocPath());
	EXPECT_EQ("TestFiles/eu5documents", configuration.getEU5DocPath());
	EXPECT_EQ("C:\\autosave.ck3", configuration.getSaveGamePath());
}

TEST(ConfigurationTests, SaveGamePathWithCyrillicIsReadAsUTF8)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "SaveGame = \"C:\\Users\\\xD0\xA4\xD1\x91\xD0\xB4\xD0\xBE\xD1\x80\\autosave.ck3\"\n"; // Фёдор
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(std::filesystem::path(u8"C:\\Users\\\u0424\u0451\u0434\u043E\u0440\\autosave.ck3"), configuration.getSaveGamePath());
}

TEST(ConfigurationTests, OutputNameNormalizesSetsFromSavegameName)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "SaveGame = \"C:\\autosave.ck3\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

#ifdef _MSC_BUILD
	EXPECT_EQ("autosave", configuration.getOutputName());
#else
	EXPECT_EQ("C__autosave", configuration.getOutputName());
#endif
}

TEST(ConfigurationTests, OutputNameNormalizesItselfFromSavegameName)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "SaveGame = \"C:\\autosave - something.ck3\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

#ifdef _MSC_BUILD
	EXPECT_EQ("autosave___something", configuration.getOutputName());
#else
	EXPECT_EQ("C__autosave___something", configuration.getOutputName());
#endif
}

TEST(ConfigurationTests, OutputNameCanBeOverridden)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "SaveGame = \"C:\\autosave.ck3\"\n";
	configurationInput << "output_name = \"override\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("override", configuration.getOutputName());
}

TEST(ConfigurationTests, OutputNameCannotEscapeOutputFolder)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "output_name = \"..\"\n"; // We'd be deleting output/.. before writing into it.
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("converted", configuration.getOutputName());
}

TEST(ConfigurationTests, OptionsDefaultToFronterDefaults)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(Configuration::STARTDATE::EU, configuration.configBlock.startDate);
	EXPECT_EQ(Configuration::DEJURE::Enabled, configuration.configBlock.dejure);
	EXPECT_EQ(Configuration::I_AM_HRE::HRE, configuration.configBlock.iAmHRE);
	EXPECT_EQ(Configuration::SHATTER_HRE_LEVEL::Duchy, configuration.configBlock.shatterHRELevel);
	EXPECT_EQ(Configuration::HRESUBJECTS::Members, configuration.configBlock.hreSubjects);
	EXPECT_EQ(Configuration::SHATTER_EMPIRES::None, configuration.configBlock.shatterEmpires);
	EXPECT_EQ(Configuration::SHATTER_LEVEL::Duchy, configuration.configBlock.shatterLevel);
	EXPECT_EQ(Configuration::CELESTIAL::Beijing, configuration.configBlock.celestial);
	EXPECT_EQ(Configuration::SPLITVASSALS::Mapper, configuration.configBlock.splitVassals);
	EXPECT_EQ(Configuration::DEVELOPMENT::Import, configuration.configBlock.development);
	EXPECT_EQ(Configuration::TOWNRANKS::Rules, configuration.configBlock.townRanks);
	EXPECT_EQ(Configuration::DISCOVEREDBY::Vanilla, configuration.configBlock.discoveredBy);
	EXPECT_EQ(Configuration::TRIBALCONFEDERATIONS::Keep, configuration.configBlock.tribalConfederations);
	EXPECT_EQ(Configuration::CULTURES::OneToOne, configuration.configBlock.cultures);
	EXPECT_EQ(Configuration::COUNTRYCULTURE::Ruler, configuration.configBlock.countryCulture);
	EXPECT_EQ(Configuration::COUNTRYRELIGION::Ruler, configuration.configBlock.countryReligion);
	EXPECT_EQ(Configuration::HOLYSITES::Off, configuration.configBlock.holySites);
	EXPECT_EQ(Configuration::HOLYSITECITIES::Eminent, configuration.configBlock.holySiteCities);
	EXPECT_EQ(Configuration::HOLYSITEBUILDINGS::Great, configuration.configBlock.holySiteBuildings);
	EXPECT_EQ(Configuration::GUELPHS::None, configuration.configBlock.guelphs);
	EXPECT_EQ(Configuration::GUELPHSSITUATION::Chance, configuration.configBlock.guelphsSituation);
}

TEST(ConfigurationTests, OptionsCanBeSet)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "start_date = \"2\"\n";
	configurationInput << "dejure = \"2\"\n";
	configurationInput << "i_am_hre = \"4\"\n";
	configurationInput << "shatter_hre_level = \"2\"\n";
	configurationInput << "hre_subjects = \"4\"\n";
	configurationInput << "guelphs_ghibellines = \"4\"\n";
	configurationInput << "guelphs_ghibellines_situation = \"2\"\n";
	configurationInput << "shatter_empires = \"3\"\n";
	configurationInput << "shatter_level = \"2\"\n";
	configurationInput << "celestial_emperor = \"4\"\n";
	configurationInput << "split_vassals = \"2\"\n";
	configurationInput << "development = \"2\"\n";
	configurationInput << "town_ranks = \"4\"\n";
	configurationInput << "discoveredBy = \"2\"\n";
	configurationInput << "tribalConfederations = \"2\"\n";
	configurationInput << "cultures = \"3\"\n";
	configurationInput << "country_culture = \"3\"\n";
	configurationInput << "country_religion = \"2\"\n";
	configurationInput << "holy_sites = \"3\"\n";
	configurationInput << "holy_site_cities = \"3\"\n";
	configurationInput << "holy_site_buildings = \"3\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(Configuration::STARTDATE::CK, configuration.configBlock.startDate);
	EXPECT_EQ(Configuration::DEJURE::Disabled, configuration.configBlock.dejure);
	EXPECT_EQ(Configuration::I_AM_HRE::Custom, configuration.configBlock.iAmHRE);
	EXPECT_EQ(Configuration::SHATTER_HRE_LEVEL::Kingdom, configuration.configBlock.shatterHRELevel);
	EXPECT_EQ(Configuration::HRESUBJECTS::DeJureHoles, configuration.configBlock.hreSubjects);
	EXPECT_EQ(Configuration::GUELPHS::Politics, configuration.configBlock.guelphs);
	EXPECT_EQ(Configuration::GUELPHSSITUATION::DayOne, configuration.configBlock.guelphsSituation);
	EXPECT_EQ(Configuration::SHATTER_EMPIRES::Custom, configuration.configBlock.shatterEmpires);
	EXPECT_EQ(Configuration::SHATTER_LEVEL::Kingdom, configuration.configBlock.shatterLevel);
	EXPECT_EQ(Configuration::CELESTIAL::Destroy, configuration.configBlock.celestial);
	EXPECT_EQ(Configuration::SPLITVASSALS::No, configuration.configBlock.splitVassals);
	EXPECT_EQ(Configuration::DEVELOPMENT::Vanilla, configuration.configBlock.development);
	EXPECT_EQ(Configuration::TOWNRANKS::Development, configuration.configBlock.townRanks);
	EXPECT_EQ(Configuration::DISCOVEREDBY::Dynamic, configuration.configBlock.discoveredBy);
	EXPECT_EQ(Configuration::TRIBALCONFEDERATIONS::Leave, configuration.configBlock.tribalConfederations);
	EXPECT_EQ(Configuration::CULTURES::Vanilla, configuration.configBlock.cultures);
	EXPECT_EQ(Configuration::COUNTRYCULTURE::RulerIfQuarter, configuration.configBlock.countryCulture);
	EXPECT_EQ(Configuration::COUNTRYRELIGION::Land, configuration.configBlock.countryReligion);
	EXPECT_EQ(Configuration::HOLYSITES::Replace, configuration.configBlock.holySites);
	EXPECT_EQ(Configuration::HOLYSITECITIES::EminentAndDeveloped, configuration.configBlock.holySiteCities);
	EXPECT_EQ(Configuration::HOLYSITEBUILDINGS::AllTemples, configuration.configBlock.holySiteBuildings);
}

TEST(ConfigurationTests, BrokenOptionsWarnAndKeepDefaults)
{
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "start_date = \"7\"\n";		// out of range
	configurationInput << "i_am_hre = \"rome\"\n";		// not a number
	configurationInput << "shatter_empires = \"0\"\n"; // out of range
	const commonItems::ConverterVersion converterVersion;

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto configuration = Configuration(configurationInput, converterVersion);
	std::cout.rdbuf(stdOutBuf);

	EXPECT_EQ(Configuration::STARTDATE::EU, configuration.configBlock.startDate);
	EXPECT_EQ(Configuration::I_AM_HRE::HRE, configuration.configBlock.iAmHRE);
	EXPECT_EQ(Configuration::SHATTER_EMPIRES::None, configuration.configBlock.shatterEmpires);
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([WARNING] Start date option 7 is unknown, defaulting to EU5 start date.)"));
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([WARNING] HRE option rome is garbage, defaulting to e_hre.)"));
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([WARNING] Shatter empires option 0 is unknown, defaulting to none.)"));
}

TEST(ConfigurationTests, VassalsCanBeSplitDukesAndUpAndUnknownSplitsFallBackToTheMapper)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream dukesInput;
	dukesInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	dukesInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	dukesInput << "split_vassals = \"3\"\n";
	const auto dukes = Configuration(dukesInput, converterVersion);
	EXPECT_EQ(Configuration::SPLITVASSALS::DukesAndUp, dukes.configBlock.splitVassals);

	std::stringstream unknownInput;
	unknownInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	unknownInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	unknownInput << "split_vassals = \"7\"\n";
	const auto unknown = Configuration(unknownInput, converterVersion);
	EXPECT_EQ(Configuration::SPLITVASSALS::Mapper, unknown.configBlock.splitVassals);
}

TEST(ConfigurationTests, CountiesCanBeShatteredAndSplit)
{
	// The fork's choices: shattering down to counties (3, 4) and splitting counts (4-6).
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	input << "shatter_hre_level = \"4\"\n";
	input << "shatter_level = \"3\"\n";
	input << "split_vassals = \"5\"\n";
	const auto configuration = Configuration(input, converterVersion);
	EXPECT_EQ(Configuration::SHATTER_HRE_LEVEL::CountySubjects, configuration.configBlock.shatterHRELevel);
	EXPECT_EQ(Configuration::SHATTER_LEVEL::Counties, configuration.configBlock.shatterLevel);
	EXPECT_EQ(Configuration::SPLITVASSALS::CountsAndUpDeep, configuration.configBlock.splitVassals);

	std::stringstream input2;
	input2 << "CK3directory = \"TestFiles/ck3installation\"\n";
	input2 << "EU5directory = \"TestFiles/eu5installation\"\n";
	input2 << "shatter_hre_level = \"3\"\n";
	input2 << "shatter_level = \"5\"\n"; // out of range: duchies
	input2 << "split_vassals = \"6\"\n";
	const auto configuration2 = Configuration(input2, converterVersion);
	EXPECT_EQ(Configuration::SHATTER_HRE_LEVEL::Counties, configuration2.configBlock.shatterHRELevel);
	EXPECT_EQ(Configuration::SHATTER_LEVEL::Duchy, configuration2.configBlock.shatterLevel);
	EXPECT_EQ(Configuration::SPLITVASSALS::CountsWithLand, configuration2.configBlock.splitVassals);
}

TEST(ConfigurationTests, MandateAndMiddleKingdomChoicesCanBeSet)
{
	// The fork's celestial_emperor choices 5-7 and middle_kingdom_members 1-4.
	const commonItems::ConverterVersion converterVersion;
	std::stringstream defaults;
	defaults << "CK3directory = \"TestFiles/ck3installation\"\n";
	defaults << "EU5directory = \"TestFiles/eu5installation\"\n";
	EXPECT_EQ(Configuration::MIDDLEKINGDOM::Subjects, Configuration(defaults, converterVersion).configBlock.middleKingdom);

	const std::vector<std::tuple<std::string, std::string, Configuration::CELESTIAL, Configuration::MIDDLEKINGDOM>> choices = {
		 {"5", "2", Configuration::CELESTIAL::CycleCore, Configuration::MIDDLEKINGDOM::China},
		 {"6", "3", Configuration::CELESTIAL::MostLocations, Configuration::MIDDLEKINGDOM::EU5Rules},
		 {"7", "4", Configuration::CELESTIAL::MostDevelopment, Configuration::MIDDLEKINGDOM::ChinaTributaries},
		 {"8", "5", Configuration::CELESTIAL::Beijing, Configuration::MIDDLEKINGDOM::Subjects}}; // out of range: defaults
	for (const auto& [celestial, members, expectedCelestial, expectedMembers]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "celestial_emperor = \"" << celestial << "\"\n";
		input << "middle_kingdom_members = \"" << members << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(expectedCelestial, configuration.configBlock.celestial) << celestial;
		EXPECT_EQ(expectedMembers, configuration.configBlock.middleKingdom) << members;
	}
}

TEST(ConfigurationTests, DiscoveryCanFollowTiesAndRange)
{
	// The fork's discoveredBy choices 3-6; 7 is unknown and falls back to vanilla.
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::pair<std::string, Configuration::DISCOVEREDBY>> choices = {{"3", Configuration::DISCOVEREDBY::Connected},
		 {"4", Configuration::DISCOVEREDBY::ConnectedLeaders},
		 {"5", Configuration::DISCOVEREDBY::Range},
		 {"6", Configuration::DISCOVEREDBY::ConnectedRange},
		 {"7", Configuration::DISCOVEREDBY::Vanilla}};
	for (const auto& [value, expected]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "discoveredBy = \"" << value << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(expected, configuration.configBlock.discoveredBy) << "discoveredBy = " << value;
	}
}

namespace
{
// EU5 1.4 (both the minimum and the maximum), as configurables/version.txt has it.
commonItems::ConverterVersion EU5Only14()
{
	std::stringstream versionInput;
	versionInput << "minTarget = \"1.4\"\n";
	versionInput << "maxTarget = \"1.4\"\n";
	commonItems::ConverterVersion converterVersion;
	converterVersion.loadVersion(versionInput);
	return converterVersion;
}

// Writes a documents folder whose continue_game.json is an hour younger or older than the test installation's eu5.exe.
void writeContinueGame(const std::filesystem::path& folder, const std::string& version, const std::chrono::hours& ageAgainstExe)
{
	std::filesystem::create_directories(folder);
	const auto continueGame = folder / "continue_game.json";
	std::ofstream(continueGame) << "{\n\t\"rawGameVersion\":\t\"" << version << "\"\n}\n";
	std::filesystem::last_write_time(continueGame, std::filesystem::last_write_time("TestFiles/eu5installation/binaries/eu5.exe") + ageAgainstExe);
}
} // namespace

TEST(ConfigurationTests, EU5VersionIsReadFromContinueGameSavedAfterTheUpdate)
{
	writeContinueGame("TestFiles/eu5documentsFresh", "1.4.10", std::chrono::hours(1));
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "EU5DocDirectory = \"TestFiles/eu5documentsFresh\"\n";
	const auto configuration = Configuration(configurationInput, EU5Only14());

	EXPECT_EQ(GameVersion("1.4.10"), configuration.getEU5Version());
}

TEST(ConfigurationTests, TooOldEU5VersionFromContinueGameSavedAfterTheUpdateThrowsException)
{
	writeContinueGame("TestFiles/eu5documentsFreshOld", "1.3.1", std::chrono::hours(1));
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "EU5DocDirectory = \"TestFiles/eu5documentsFreshOld\"\n";

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, EU5Only14()), std::runtime_error);
}

TEST(ConfigurationTests, ContinueGameSavedBeforeTheUpdateIsIgnoredWithWarning)
{
	// The player updated EU5 to 1.4 but last saved under 1.3.1.
	writeContinueGame("TestFiles/eu5documentsStale", "1.3.1", -std::chrono::hours(1));
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "EU5DocDirectory = \"TestFiles/eu5documentsStale\"\n";

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto configuration = Configuration(configurationInput, EU5Only14());
	std::cout.rdbuf(stdOutBuf);

	EXPECT_FALSE(configuration.getEU5Version());
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([WARNING] continue_game.json is older than the EU5 executable and doesn't know the current version.)"));
}

TEST(ConfigurationTests, ContinueGameSavedBeforeTheUpdateThrowsExceptionWhenAlreadyBeyondMaximum)
{
	// The player last saved under 1.5.0, so whatever they updated to is no older than that.
	writeContinueGame("TestFiles/eu5documentsStaleNew", "1.5.0", -std::chrono::hours(1));
	std::stringstream configurationInput;
	configurationInput << "CK3directory = \"TestFiles/ck3installation\"\n";
	configurationInput << "EU5directory = \"TestFiles/eu5installation\"\n";
	configurationInput << "EU5DocDirectory = \"TestFiles/eu5documentsStaleNew\"\n";

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, EU5Only14()), std::runtime_error);
}

TEST(ConfigurationTests, DevelopmentOptionsDefaultToAsBefore)
{
	// Fork (plan 10): without the keys, nothing about development changes.
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::TERRAINDEV::Vanilla, configuration.configBlock.terrainDevelopment);
	EXPECT_EQ(Configuration::DEVBALANCE::AsNow, configuration.configBlock.developmentBalance);
	EXPECT_EQ(Configuration::DEVTHRESHOLDS::Weighed, configuration.configBlock.developmentThresholds);
	EXPECT_TRUE(configuration.configBlock.developmentInputs.empty());
}

TEST(ConfigurationTests, DevelopmentOptionsCanBeSet)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	input << "terrain_development = \"3\"\n";
	input << "development_balance = \"4\"\n";
	input << "development_thresholds = \"2\"\n";
	input << "development_inputs = { \"size\" \"buildings\" \"gold\" }\n"; // as Fronter writes ticked boxes; gold is unknown
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::TERRAINDEV::ConvertedOnly, configuration.configBlock.terrainDevelopment);
	EXPECT_EQ(Configuration::DEVBALANCE::SmoothFloorCap, configuration.configBlock.developmentBalance);
	EXPECT_EQ(Configuration::DEVTHRESHOLDS::Written, configuration.configBlock.developmentThresholds);
	EXPECT_THAT(configuration.configBlock.developmentInputs, testing::ElementsAre("buildings", "size"));
}

TEST(ConfigurationTests, DevelopmentChoicesAreReadAndUnknownOnesFallBack)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::tuple<std::string, Configuration::TERRAINDEV, Configuration::DEVBALANCE, Configuration::DEVTHRESHOLDS>> choices = {
		 {"1", Configuration::TERRAINDEV::Vanilla, Configuration::DEVBALANCE::AsNow, Configuration::DEVTHRESHOLDS::Weighed},
		 {"2", Configuration::TERRAINDEV::Everywhere, Configuration::DEVBALANCE::Smooth, Configuration::DEVTHRESHOLDS::Written},
		 {"3", Configuration::TERRAINDEV::ConvertedOnly, Configuration::DEVBALANCE::VanillaBased, Configuration::DEVTHRESHOLDS::Weighed},
		 {"5", Configuration::TERRAINDEV::Vanilla, Configuration::DEVBALANCE::VanillaBasedCap, Configuration::DEVTHRESHOLDS::Weighed},
		 {"6", Configuration::TERRAINDEV::Vanilla, Configuration::DEVBALANCE::AsNow, Configuration::DEVTHRESHOLDS::Weighed},
		 {"x", Configuration::TERRAINDEV::Vanilla, Configuration::DEVBALANCE::AsNow, Configuration::DEVTHRESHOLDS::Weighed}};
	for (const auto& [value, terrain, balance, thresholds]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "terrain_development = \"" << value << "\"\n";
		input << "development_balance = \"" << value << "\"\n";
		input << "development_thresholds = \"" << value << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(terrain, configuration.configBlock.terrainDevelopment) << value;
		EXPECT_EQ(balance, configuration.configBlock.developmentBalance) << value;
		EXPECT_EQ(thresholds, configuration.configBlock.developmentThresholds) << value;
	}
}

TEST(ConfigurationTests, MegalopolisChoicesAreRead)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::pair<std::string, Configuration::MEGALOPOLIS>> choices = {{"1", Configuration::MEGALOPOLIS::None},
		 {"2", Configuration::MEGALOPOLIS::VanillaCapitals},
		 {"3", Configuration::MEGALOPOLIS::VanillaAlways},
		 {"4", Configuration::MEGALOPOLIS::MostDeveloped},
		 {"5", Configuration::MEGALOPOLIS::Thresholds},
		 {"6", Configuration::MEGALOPOLIS::ImperialSeats},
		 {"7", Configuration::MEGALOPOLIS::None},
		 {"many", Configuration::MEGALOPOLIS::None}};
	for (const auto& [value, expected]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "megalopolises = \"" << value << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(expected, configuration.configBlock.megalopolises) << "megalopolises = " << value;
	}
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	EXPECT_EQ(Configuration::MEGALOPOLIS::None, Configuration(input, converterVersion).configBlock.megalopolises);
}

TEST(ConfigurationTests, PopulationOptionsDefaultToVanillaWithEveryFactor)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::POPULATION::Vanilla, configuration.configBlock.population);
	EXPECT_EQ(Configuration::POPTYPES::Keep, configuration.configBlock.popTypes);
	EXPECT_THAT(configuration.configBlock.populationFactors, testing::ElementsAre("development", "rank", "terrain", "water"));
}

TEST(ConfigurationTests, PopulationOptionsCanBeSet)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::tuple<std::string, Configuration::POPULATION, Configuration::POPTYPES>> choices = {
		 {"2", Configuration::POPULATION::AreaShares, Configuration::POPTYPES::RankMixWithSizes},
		 {"3", Configuration::POPULATION::RegionShares, Configuration::POPTYPES::RankMix},
		 {"4", Configuration::POPULATION::Rescale, Configuration::POPTYPES::Keep},
		 {"5", Configuration::POPULATION::Model, Configuration::POPTYPES::Keep},
		 {"6", Configuration::POPULATION::Vanilla, Configuration::POPTYPES::Keep}};
	for (const auto& [value, population, popTypes]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "population = \"" << value << "\"\n";
		input << "pop_types = \"" << value << "\"\n";
		input << "population_factors = { \"rank\" \"water\" \"luck\" }\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(population, configuration.configBlock.population) << value;
		EXPECT_EQ(popTypes, configuration.configBlock.popTypes) << value;
		EXPECT_THAT(configuration.configBlock.populationFactors, testing::ElementsAre("rank", "water"));
	}

	std::stringstream none;
	none << "CK3directory = \"TestFiles/ck3installation\"\n";
	none << "EU5directory = \"TestFiles/eu5installation\"\n";
	none << "population_factors = { }\n"; // every box unticked
	EXPECT_TRUE(Configuration(none, converterVersion).configBlock.populationFactors.empty());
}

TEST(ConfigurationTests, BuildingCountryOptionsDefaultToNone)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::BANKSHANSA::None, configuration.configBlock.banksHansa);
	EXPECT_EQ(Configuration::BANKSHANSASITES::TownsOnly, configuration.configBlock.banksHansaSites);
	EXPECT_EQ(Configuration::JAPANESECLANS::None, configuration.configBlock.japaneseClans);
}

TEST(ConfigurationTests, BuildingCountryOptionsCanBeSet)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::tuple<std::string, Configuration::BANKSHANSA, Configuration::BANKSHANSASITES, Configuration::JAPANESECLANS>> choices = {
		 {"1", Configuration::BANKSHANSA::None, Configuration::BANKSHANSASITES::AllVanilla, Configuration::JAPANESECLANS::None},
		 {"2", Configuration::BANKSHANSA::Vanilla, Configuration::BANKSHANSASITES::TownsOnly, Configuration::JAPANESECLANS::Vanilla},
		 {"3", Configuration::BANKSHANSA::FromCK3, Configuration::BANKSHANSASITES::NearestTown, Configuration::JAPANESECLANS::FromCK3},
		 {"4", Configuration::BANKSHANSA::None, Configuration::BANKSHANSASITES::TownsOnly, Configuration::JAPANESECLANS::None}};
	for (const auto& [value, banks, sites, clans]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "banks_hansa = \"" << value << "\"\n";
		input << "banks_hansa_sites = \"" << value << "\"\n";
		input << "japanese_clans = \"" << value << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(banks, configuration.configBlock.banksHansa) << value;
		EXPECT_EQ(sites, configuration.configBlock.banksHansaSites) << value;
		EXPECT_EQ(clans, configuration.configBlock.japaneseClans) << value;
	}
}

TEST(ConfigurationTests, UncolonizeOptionsDefaultToNoneTribesAndPopCountries)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::UNCOLONIZE::None, configuration.configBlock.uncolonize);
	EXPECT_EQ(Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, configuration.configBlock.uncolonizeGovernments);
	EXPECT_EQ(Configuration::UNCOLONIZEPOPS::PopCountries, configuration.configBlock.uncolonizePops);
}

TEST(ConfigurationTests, UncolonizeOptionsCanBeSet)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::tuple<std::string, Configuration::UNCOLONIZE, Configuration::UNCOLONIZEGOVERNMENTS, Configuration::UNCOLONIZEPOPS>> choices = {
		 {"1", Configuration::UNCOLONIZE::None, Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, Configuration::UNCOLONIZEPOPS::PopCountries},
		 {"2", Configuration::UNCOLONIZE::Outskirts, Configuration::UNCOLONIZEGOVERNMENTS::AnyForVanillaEmpty, Configuration::UNCOLONIZEPOPS::Unowned},
		 {"3", Configuration::UNCOLONIZE::WholeRealms, Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, Configuration::UNCOLONIZEPOPS::PopCountries},
		 {"4", Configuration::UNCOLONIZE::OutskirtsAndRealms, Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, Configuration::UNCOLONIZEPOPS::PopCountries},
		 {"5", Configuration::UNCOLONIZE::VanillaEmpty, Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, Configuration::UNCOLONIZEPOPS::PopCountries},
		 {"6", Configuration::UNCOLONIZE::None, Configuration::UNCOLONIZEGOVERNMENTS::TribesAndHordes, Configuration::UNCOLONIZEPOPS::PopCountries}};
	for (const auto& [value, uncolonize, governments, pops]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "uncolonize = \"" << value << "\"\n";
		input << "uncolonize_governments = \"" << value << "\"\n";
		input << "uncolonize_pops = \"" << value << "\"\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(uncolonize, configuration.configBlock.uncolonize) << value;
		EXPECT_EQ(governments, configuration.configBlock.uncolonizeGovernments) << value;
		EXPECT_EQ(pops, configuration.configBlock.uncolonizePops) << value;
	}
}

TEST(ConfigurationTests, RepublicsOptionsDefaultToNoneWithEveryBoxTicked)
{
	const commonItems::ConverterVersion converterVersion;
	std::stringstream input;
	input << "CK3directory = \"TestFiles/ck3installation\"\n";
	input << "EU5directory = \"TestFiles/eu5installation\"\n";
	const auto configuration = Configuration(input, converterVersion);

	EXPECT_EQ(Configuration::REPUBLICS::None, configuration.configBlock.republicsTheocracies);
	EXPECT_EQ(Configuration::REPUBLICSCOPE::CK3HRE, configuration.configBlock.republicsScope);
	EXPECT_EQ(Configuration::REPUBLICTIES::HREMembers, configuration.configBlock.republicsTies);
	EXPECT_THAT(configuration.configBlock.republicsKinds, testing::ElementsAre("republics", "theocracies"));
	EXPECT_THAT(configuration.configBlock.republicBaronyLimits, testing::ElementsAre("own_location", "per_liege"));
}

TEST(ConfigurationTests, RepublicsOptionsCanBeSet)
{
	const commonItems::ConverterVersion converterVersion;
	const std::vector<std::tuple<std::string, Configuration::REPUBLICS, Configuration::REPUBLICSCOPE, Configuration::REPUBLICTIES>> choices = {
		 {"2", Configuration::REPUBLICS::CountsAndUp, Configuration::REPUBLICSCOPE::VanillaHREItaly, Configuration::REPUBLICTIES::Subjects},
		 {"3", Configuration::REPUBLICS::LeadingBaronies, Configuration::REPUBLICSCOPE::Europe, Configuration::REPUBLICTIES::Independent},
		 {"4", Configuration::REPUBLICS::VanillaCount, Configuration::REPUBLICSCOPE::Everywhere, Configuration::REPUBLICTIES::HREMembers},
		 {"5", Configuration::REPUBLICS::None, Configuration::REPUBLICSCOPE::CK3HRE, Configuration::REPUBLICTIES::HREMembers}};
	for (const auto& [value, republics, scope, ties]: choices)
	{
		std::stringstream input;
		input << "CK3directory = \"TestFiles/ck3installation\"\n";
		input << "EU5directory = \"TestFiles/eu5installation\"\n";
		input << "republics_theocracies = \"" << value << "\"\n";
		input << "republics_theocracies_scope = \"" << value << "\"\n";
		input << "republics_theocracies_ties = \"" << value << "\"\n";
		input << "republics_theocracies_kinds = { \"theocracies\" \"monarchies\" }\n";
		input << "republic_baronies_limits = { \"per_liege\" }\n";
		const auto configuration = Configuration(input, converterVersion);
		EXPECT_EQ(republics, configuration.configBlock.republicsTheocracies) << value;
		EXPECT_EQ(scope, configuration.configBlock.republicsScope) << value;
		EXPECT_EQ(ties, configuration.configBlock.republicsTies) << value;
		EXPECT_THAT(configuration.configBlock.republicsKinds, testing::ElementsAre("theocracies"));
		EXPECT_THAT(configuration.configBlock.republicBaronyLimits, testing::ElementsAre("per_liege"));
	}

	std::stringstream none;
	none << "CK3directory = \"TestFiles/ck3installation\"\n";
	none << "EU5directory = \"TestFiles/eu5installation\"\n";
	none << "republic_baronies_limits = { }\n"; // every box unticked
	EXPECT_TRUE(Configuration(none, converterVersion).configBlock.republicBaronyLimits.empty());
}
