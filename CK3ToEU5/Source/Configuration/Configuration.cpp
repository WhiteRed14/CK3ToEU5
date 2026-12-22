#include "Configuration.h"
#include "CommonFunctions.h"
#include "CommonRegexes.h"
#include "ConverterVersion.h"
#include "GameVersion.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include "ParserHelpers.h"
#include <filesystem>
#include <istream>
#include <stdexcept>
#include <string>

Configuration::Configuration(const commonItems::ConverterVersion& converterVersion)
{
	Log(LogLevel::Info) << "Reading configuration file";
	registerKeys();
	parseFile("configuration.txt");
	clearRegisteredKeywords();
	setOutputName();
	verifyCK3Path();
	verifyCK3Version(converterVersion);
	verifyEU5Path();
	verifyEU5Version(converterVersion);
	Log(LogLevel::Progress) << "3 %";
}

Configuration::Configuration(std::istream& theStream, const commonItems::ConverterVersion& converterVersion)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	setOutputName();
	verifyCK3Path();
	verifyCK3Version(converterVersion);
	verifyEU5Path();
	verifyEU5Version(converterVersion);
}

void Configuration::registerKeys()
{
	// ------ config stuff

	registerKeyword("SaveGame", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		SaveGamePath = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "CK3 savegame path: " << path;
	});
	registerKeyword("CK3directory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		CK3Path = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "CK3 path: " << path;
	});
	registerKeyword("CK3DocDirectory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		CK3DocPath = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "CK3 documents path: " << path;
	});
	registerKeyword("EU5directory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		EU5Path = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "EU5 path: " << path;
	});
	registerKeyword("EU5DocDirectory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		EU5DocPath = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "EU5 documents path: " << path;
	});

	// ------- options

	registerKeyword("start_date", [this](std::istream& theStream) {
		const auto startDateString = commonItems::getString(theStream);
		try
		{
			const auto startDate = std::stoi(startDateString);
			if (startDate >= static_cast<int>(STARTDATE::EU) && startDate <= static_cast<int>(STARTDATE::Manual))
				configBlock.startDate = static_cast<STARTDATE>(startDate);
			else
				Log(LogLevel::Warning) << "Start date option " << startDateString << " is unknown, defaulting to EU5 start date.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Start date option " << startDateString << " is garbage, defaulting to EU5 start date.";
		}
		Log(LogLevel::Info) << "Start date: " << static_cast<int>(configBlock.startDate);
	});
	registerKeyword("dejure", [this](std::istream& theStream) {
		const auto dejureString = commonItems::getString(theStream);
		try
		{
			const auto dejure = std::stoi(dejureString);
			if (dejure >= static_cast<int>(DEJURE::Enabled) && dejure <= static_cast<int>(DEJURE::Disabled))
				configBlock.dejure = static_cast<DEJURE>(dejure);
			else
				Log(LogLevel::Warning) << "De jure claims option " << dejureString << " is unknown, defaulting to claims.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "De jure claims option " << dejureString << " is garbage, defaulting to claims.";
		}
		Log(LogLevel::Info) << "De jure claims: " << static_cast<int>(configBlock.dejure);
	});
	registerKeyword("i_am_hre", [this](std::istream& theStream) {
		const auto iAmHREString = commonItems::getString(theStream);
		try
		{
			const auto iAmHRE = std::stoi(iAmHREString);
			if (iAmHRE >= static_cast<int>(I_AM_HRE::HRE) && iAmHRE <= static_cast<int>(I_AM_HRE::None))
				configBlock.iAmHRE = static_cast<I_AM_HRE>(iAmHRE);
			else
				Log(LogLevel::Warning) << "HRE option " << iAmHREString << " is unknown, defaulting to e_hre.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "HRE option " << iAmHREString << " is garbage, defaulting to e_hre.";
		}
		Log(LogLevel::Info) << "HRE: " << static_cast<int>(configBlock.iAmHRE);
	});
	// shatter_hre_level 1-4: 3 and 4 (fork) break the HRE down to counties, as free members or as their duke's subjects.
	registerKeyword("shatter_hre_level", [this](std::istream& theStream) {
		const auto shatterHRELevelString = commonItems::getString(theStream);
		try
		{
			const auto shatterHRELevel = std::stoi(shatterHRELevelString);
			if (shatterHRELevel >= static_cast<int>(SHATTER_HRE_LEVEL::Duchy) && shatterHRELevel <= static_cast<int>(SHATTER_HRE_LEVEL::CountySubjects))
				configBlock.shatterHRELevel = static_cast<SHATTER_HRE_LEVEL>(shatterHRELevel);
			else
				Log(LogLevel::Warning) << "Shatter HRE level option " << shatterHRELevelString << " is unknown, defaulting to duchies.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Shatter HRE level option " << shatterHRELevelString << " is garbage, defaulting to duchies.";
		}
		Log(LogLevel::Info) << "Shatter HRE level: " << static_cast<int>(configBlock.shatterHRELevel);
	});
	// Which subjects of the Empire's members join it: 1 none (the direct vassals only), 2 those mostly on the Empire's land, 3 all
	// of them, 4 as 2 and any other country mostly on the Empire's land inside it. See HRESUBJECTS.
	registerKeyword("hre_subjects", [this](std::istream& theStream) {
		const auto hreSubjectsString = commonItems::getString(theStream);
		try
		{
			const auto hreSubjects = std::stoi(hreSubjectsString);
			if (hreSubjects >= static_cast<int>(HRESUBJECTS::Members) && hreSubjects <= static_cast<int>(HRESUBJECTS::DeJureHoles))
				configBlock.hreSubjects = static_cast<HRESUBJECTS>(hreSubjects);
			else
				Log(LogLevel::Warning) << "HRE subjects option " << hreSubjectsString << " is unknown, defaulting to the direct vassals only.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "HRE subjects option " << hreSubjectsString << " is garbage, defaulting to the direct vassals only.";
		}
		Log(LogLevel::Info) << "HRE subjects: " << static_cast<int>(configBlock.hreSubjects);
	});
	// Fork: guelphs_ghibellines 1-4 and guelphs_ghibellines_situation 1-2, see GUELPHS and GUELPHSSITUATION.
	registerKeyword("guelphs_ghibellines", [this](std::istream& theStream) {
		const auto guelphsString = commonItems::getString(theStream);
		try
		{
			const auto guelphs = std::stoi(guelphsString);
			if (guelphs >= static_cast<int>(GUELPHS::None) && guelphs <= static_cast<int>(GUELPHS::Politics))
				configBlock.guelphs = static_cast<GUELPHS>(guelphs);
			else
				Log(LogLevel::Warning) << "Guelphs and Ghibellines option " << guelphsString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Guelphs and Ghibellines option " << guelphsString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "Guelphs and Ghibellines: " << static_cast<int>(configBlock.guelphs);
	});
	registerKeyword("guelphs_ghibellines_situation", [this](std::istream& theStream) {
		const auto situationString = commonItems::getString(theStream);
		try
		{
			const auto situation = std::stoi(situationString);
			if (situation >= static_cast<int>(GUELPHSSITUATION::Chance) && situation <= static_cast<int>(GUELPHSSITUATION::DayOne))
				configBlock.guelphsSituation = static_cast<GUELPHSSITUATION>(situation);
			else
				Log(LogLevel::Warning) << "Guelph-Ghibelline situation option " << situationString << " is unknown, defaulting to chance.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Guelph-Ghibelline situation option " << situationString << " is garbage, defaulting to chance.";
		}
		Log(LogLevel::Info) << "Guelph-Ghibelline situation: " << static_cast<int>(configBlock.guelphsSituation);
	});
	registerKeyword("shatter_empires", [this](std::istream& theStream) {
		const auto shatterEmpiresString = commonItems::getString(theStream);
		try
		{
			const auto shatterEmpires = std::stoi(shatterEmpiresString);
			if (shatterEmpires >= static_cast<int>(SHATTER_EMPIRES::None) && shatterEmpires <= static_cast<int>(SHATTER_EMPIRES::Custom))
				configBlock.shatterEmpires = static_cast<SHATTER_EMPIRES>(shatterEmpires);
			else
				Log(LogLevel::Warning) << "Shatter empires option " << shatterEmpiresString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Shatter empires option " << shatterEmpiresString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "Shatter empires: " << static_cast<int>(configBlock.shatterEmpires);
	});
	// shatter_level 1-4: as shatter_hre_level, for other empires.
	registerKeyword("shatter_level", [this](std::istream& theStream) {
		const auto shatterLevelString = commonItems::getString(theStream);
		try
		{
			const auto shatterLevel = std::stoi(shatterLevelString);
			if (shatterLevel >= static_cast<int>(SHATTER_LEVEL::Duchy) && shatterLevel <= static_cast<int>(SHATTER_LEVEL::CountySubjects))
				configBlock.shatterLevel = static_cast<SHATTER_LEVEL>(shatterLevel);
			else
				Log(LogLevel::Warning) << "Shatter level option " << shatterLevelString << " is unknown, defaulting to duchies.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Shatter level option " << shatterLevelString << " is garbage, defaulting to duchies.";
		}
		Log(LogLevel::Info) << "Shatter level: " << static_cast<int>(configBlock.shatterLevel);
	});
	registerKeyword("celestial_emperor", [this](std::istream& theStream) {
		const auto celestialString = commonItems::getString(theStream);
		try
		{
			const auto celestial = std::stoi(celestialString);
			if (celestial >= static_cast<int>(CELESTIAL::Beijing) && celestial <= static_cast<int>(CELESTIAL::MostDevelopment))
				configBlock.celestial = static_cast<CELESTIAL>(celestial);
			else
				Log(LogLevel::Warning) << "Celestial emperor option " << celestialString << " is unknown, defaulting to Beijing.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Celestial emperor option " << celestialString << " is garbage, defaulting to Beijing.";
		}
		Log(LogLevel::Info) << "Celestial emperor: " << static_cast<int>(configBlock.celestial);
	});
	// Fork: middle_kingdom_members 1-4, see MIDDLEKINGDOM.
	registerKeyword("middle_kingdom_members", [this](std::istream& theStream) {
		const auto membersString = commonItems::getString(theStream);
		try
		{
			const auto members = std::stoi(membersString);
			if (members >= static_cast<int>(MIDDLEKINGDOM::Subjects) && members <= static_cast<int>(MIDDLEKINGDOM::ChinaTributaries))
				configBlock.middleKingdom = static_cast<MIDDLEKINGDOM>(members);
			else
				Log(LogLevel::Warning) << "Middle Kingdom members option " << membersString << " is unknown, defaulting to the emperor's subjects.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Middle Kingdom members option " << membersString << " is garbage, defaulting to the emperor's subjects.";
		}
		Log(LogLevel::Info) << "Middle Kingdom members: " << static_cast<int>(configBlock.middleKingdom);
	});
	// split_vassals 1-6: 4-6 (fork) split counts too (TitleManager::splitCountsAndUp).
	registerKeyword("split_vassals", [this](std::istream& theStream) {
		const auto splitVassalsString = commonItems::getString(theStream);
		try
		{
			const auto splitVassals = std::stoi(splitVassalsString);
			if (splitVassals >= static_cast<int>(SPLITVASSALS::Mapper) && splitVassals <= static_cast<int>(SPLITVASSALS::CountsWithLand))
				configBlock.splitVassals = static_cast<SPLITVASSALS>(splitVassals);
			else
				Log(LogLevel::Warning) << "Split vassals option " << splitVassalsString << " is unknown, defaulting to splitting.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Split vassals option " << splitVassalsString << " is garbage, defaulting to splitting.";
		}
		Log(LogLevel::Info) << "Split vassals: " << static_cast<int>(configBlock.splitVassals);
	});
	registerKeyword("development", [this](std::istream& theStream) {
		const auto developmentString = commonItems::getString(theStream);
		try
		{
			const auto development = std::stoi(developmentString);
			if (development >= static_cast<int>(DEVELOPMENT::Import) && development <= static_cast<int>(DEVELOPMENT::Vanilla))
				configBlock.development = static_cast<DEVELOPMENT>(development);
			else
				Log(LogLevel::Warning) << "Development option " << developmentString << " is unknown, defaulting to import.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Development option " << developmentString << " is garbage, defaulting to import.";
		}
		Log(LogLevel::Info) << "Development: " << static_cast<int>(configBlock.development);
	});
	// Fork (plan 10): terrain_development 1-3, development_balance 1-5, development_thresholds 1-2, development_inputs { ... }.
	registerKeyword("terrain_development", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(TERRAINDEV::Vanilla) && value <= static_cast<int>(TERRAINDEV::ConvertedOnly))
				configBlock.terrainDevelopment = static_cast<TERRAINDEV>(value);
			else
				Log(LogLevel::Warning) << "terrain_development option " << valueString << " is unknown, defaulting to vanilla's terms.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "terrain_development option " << valueString << " is garbage, defaulting to vanilla's terms.";
		}
		Log(LogLevel::Info) << "terrain_development: " << static_cast<int>(configBlock.terrainDevelopment);
	});
	registerKeyword("development_balance", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(DEVBALANCE::AsNow) && value <= static_cast<int>(DEVBALANCE::VanillaBasedCap))
				configBlock.developmentBalance = static_cast<DEVBALANCE>(value);
			else
				Log(LogLevel::Warning) << "development_balance option " << valueString << " is unknown, defaulting to as now.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "development_balance option " << valueString << " is garbage, defaulting to as now.";
		}
		Log(LogLevel::Info) << "development_balance: " << static_cast<int>(configBlock.developmentBalance);
	});
	registerKeyword("development_thresholds", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(DEVTHRESHOLDS::Weighed) && value <= static_cast<int>(DEVTHRESHOLDS::Written))
				configBlock.developmentThresholds = static_cast<DEVTHRESHOLDS>(value);
			else
				Log(LogLevel::Warning) << "development_thresholds option " << valueString << " is unknown, defaulting to the weighed value.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "development_thresholds option " << valueString << " is garbage, defaulting to the weighed value.";
		}
		Log(LogLevel::Info) << "development_thresholds: " << static_cast<int>(configBlock.developmentThresholds);
	});
	registerKeyword("development_inputs", [this](std::istream& theStream) {
		static const std::set<std::string> known = {"size", "empty_baronies", "buildings"};
		for (const auto& input: commonItems::getStrings(theStream))
			if (known.contains(input))
				configBlock.developmentInputs.emplace(input);
			else
				Log(LogLevel::Warning) << "development_inputs has an unknown input " << input << ". Ignoring it.";
		std::string inputs;
		for (const auto& input: configBlock.developmentInputs)
			inputs += " " + input;
		Log(LogLevel::Info) << "development_inputs:" << (inputs.empty() ? " none" : inputs);
	});
	// Fork (plan 1): population 1-5, pop_types 1-3, population_factors { ... }.
	registerKeyword("population", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(POPULATION::Vanilla) && value <= static_cast<int>(POPULATION::Model))
				configBlock.population = static_cast<POPULATION>(value);
			else
				Log(LogLevel::Warning) << "population option " << valueString << " is unknown, defaulting to vanilla's.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "population option " << valueString << " is garbage, defaulting to vanilla's.";
		}
		Log(LogLevel::Info) << "population: " << static_cast<int>(configBlock.population);
	});
	registerKeyword("pop_types", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(POPTYPES::Keep) && value <= static_cast<int>(POPTYPES::RankMix))
				configBlock.popTypes = static_cast<POPTYPES>(value);
			else
				Log(LogLevel::Warning) << "pop_types option " << valueString << " is unknown, defaulting to vanilla's types.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "pop_types option " << valueString << " is garbage, defaulting to vanilla's types.";
		}
		Log(LogLevel::Info) << "pop_types: " << static_cast<int>(configBlock.popTypes);
	});
	registerKeyword("population_factors", [this](std::istream& theStream) {
		static const std::set<std::string> known = {"development", "rank", "terrain", "water"};
		configBlock.populationFactors.clear(); // the key lists every ticked box; an empty list means none
		for (const auto& factor: commonItems::getStrings(theStream))
			if (known.contains(factor))
				configBlock.populationFactors.emplace(factor);
			else
				Log(LogLevel::Warning) << "population_factors has an unknown factor " << factor << ". Ignoring it.";
		std::string factors;
		for (const auto& factor: configBlock.populationFactors)
			factors += " " + factor;
		Log(LogLevel::Info) << "population_factors:" << (factors.empty() ? " none" : factors);
	});
	// Fork (plan 2): banks_hansa 1-3, banks_hansa_sites 1-3, japanese_clans 1-3.
	registerKeyword("banks_hansa", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(BANKSHANSA::None) && value <= static_cast<int>(BANKSHANSA::FromCK3))
				configBlock.banksHansa = static_cast<BANKSHANSA>(value);
			else
				Log(LogLevel::Warning) << "banks_hansa option " << valueString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "banks_hansa option " << valueString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "banks_hansa: " << static_cast<int>(configBlock.banksHansa);
	});
	registerKeyword("banks_hansa_sites", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(BANKSHANSASITES::AllVanilla) && value <= static_cast<int>(BANKSHANSASITES::NearestTown))
				configBlock.banksHansaSites = static_cast<BANKSHANSASITES>(value);
			else
				Log(LogLevel::Warning) << "banks_hansa_sites option " << valueString << " is unknown, defaulting to towns and cities only.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "banks_hansa_sites option " << valueString << " is garbage, defaulting to towns and cities only.";
		}
		Log(LogLevel::Info) << "banks_hansa_sites: " << static_cast<int>(configBlock.banksHansaSites);
	});
	registerKeyword("japanese_clans", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(JAPANESECLANS::None) && value <= static_cast<int>(JAPANESECLANS::FromCK3))
				configBlock.japaneseClans = static_cast<JAPANESECLANS>(value);
			else
				Log(LogLevel::Warning) << "japanese_clans option " << valueString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "japanese_clans option " << valueString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "japanese_clans: " << static_cast<int>(configBlock.japaneseClans);
	});
	// Fork (plan 8): uncolonize 1-5, uncolonize_governments 1-2, uncolonize_pops 1-2.
	registerKeyword("uncolonize", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(UNCOLONIZE::None) && value <= static_cast<int>(UNCOLONIZE::VanillaEmpty))
				configBlock.uncolonize = static_cast<UNCOLONIZE>(value);
			else
				Log(LogLevel::Warning) << "uncolonize option " << valueString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "uncolonize option " << valueString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "uncolonize: " << static_cast<int>(configBlock.uncolonize);
	});
	registerKeyword("uncolonize_governments", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(UNCOLONIZEGOVERNMENTS::TribesAndHordes) && value <= static_cast<int>(UNCOLONIZEGOVERNMENTS::AnyForVanillaEmpty))
				configBlock.uncolonizeGovernments = static_cast<UNCOLONIZEGOVERNMENTS>(value);
			else
				Log(LogLevel::Warning) << "uncolonize_governments option " << valueString << " is unknown, defaulting to tribes and hordes.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "uncolonize_governments option " << valueString << " is garbage, defaulting to tribes and hordes.";
		}
		Log(LogLevel::Info) << "uncolonize_governments: " << static_cast<int>(configBlock.uncolonizeGovernments);
	});
	registerKeyword("uncolonize_pops", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(UNCOLONIZEPOPS::PopCountries) && value <= static_cast<int>(UNCOLONIZEPOPS::Unowned))
				configBlock.uncolonizePops = static_cast<UNCOLONIZEPOPS>(value);
			else
				Log(LogLevel::Warning) << "uncolonize_pops option " << valueString << " is unknown, defaulting to pop countries.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "uncolonize_pops option " << valueString << " is garbage, defaulting to pop countries.";
		}
		Log(LogLevel::Info) << "uncolonize_pops: " << static_cast<int>(configBlock.uncolonizePops);
	});
	// Fork (plan 9): republics_theocracies 1-4, its scope 1-4 and ties 1-3, and the tick boxes for kinds and barony limits.
	registerKeyword("republics_theocracies", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(REPUBLICS::None) && value <= static_cast<int>(REPUBLICS::VanillaCount))
				configBlock.republicsTheocracies = static_cast<REPUBLICS>(value);
			else
				Log(LogLevel::Warning) << "republics_theocracies option " << valueString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "republics_theocracies option " << valueString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "republics_theocracies: " << static_cast<int>(configBlock.republicsTheocracies);
	});
	registerKeyword("republics_theocracies_scope", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(REPUBLICSCOPE::CK3HRE) && value <= static_cast<int>(REPUBLICSCOPE::Everywhere))
				configBlock.republicsScope = static_cast<REPUBLICSCOPE>(value);
			else
				Log(LogLevel::Warning) << "republics_theocracies_scope option " << valueString << " is unknown, defaulting to CK3's HRE.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "republics_theocracies_scope option " << valueString << " is garbage, defaulting to CK3's HRE.";
		}
		Log(LogLevel::Info) << "republics_theocracies_scope: " << static_cast<int>(configBlock.republicsScope);
	});
	registerKeyword("republics_theocracies_ties", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(REPUBLICTIES::HREMembers) && value <= static_cast<int>(REPUBLICTIES::Independent))
				configBlock.republicsTies = static_cast<REPUBLICTIES>(value);
			else
				Log(LogLevel::Warning) << "republics_theocracies_ties option " << valueString << " is unknown, defaulting to HRE members, else subjects.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "republics_theocracies_ties option " << valueString << " is garbage, defaulting to HRE members, else subjects.";
		}
		Log(LogLevel::Info) << "republics_theocracies_ties: " << static_cast<int>(configBlock.republicsTies);
	});
	registerKeyword("republics_theocracies_kinds", [this](std::istream& theStream) {
		static const std::set<std::string> known = {"republics", "theocracies"};
		configBlock.republicsKinds.clear(); // the key lists every ticked box; an empty list means none
		for (const auto& box: commonItems::getStrings(theStream))
			if (known.contains(box))
				configBlock.republicsKinds.emplace(box);
			else
				Log(LogLevel::Warning) << "republics_theocracies_kinds has an unknown kind " << box << ". Ignoring it.";
		std::string boxes;
		for (const auto& box: configBlock.republicsKinds)
			boxes += " " + box;
		Log(LogLevel::Info) << "republics_theocracies_kinds:" << (boxes.empty() ? " none" : boxes);
	});
	registerKeyword("republic_baronies_limits", [this](std::istream& theStream) {
		static const std::set<std::string> known = {"per_liege", "own_location"};
		configBlock.republicBaronyLimits.clear(); // the key lists every ticked box; an empty list means none
		for (const auto& box: commonItems::getStrings(theStream))
			if (known.contains(box))
				configBlock.republicBaronyLimits.emplace(box);
			else
				Log(LogLevel::Warning) << "republic_baronies_limits has an unknown limit " << box << ". Ignoring it.";
		std::string boxes;
		for (const auto& box: configBlock.republicBaronyLimits)
			boxes += " " + box;
		Log(LogLevel::Info) << "republic_baronies_limits:" << (boxes.empty() ? " none" : boxes);
	});
	// Fork (plan 5): megalopolises 1-6, see MEGALOPOLIS.
	registerKeyword("megalopolises", [this](std::istream& theStream) {
		const auto valueString = commonItems::getString(theStream);
		try
		{
			const auto value = std::stoi(valueString);
			if (value >= static_cast<int>(MEGALOPOLIS::None) && value <= static_cast<int>(MEGALOPOLIS::ImperialSeats))
				configBlock.megalopolises = static_cast<MEGALOPOLIS>(value);
			else
				Log(LogLevel::Warning) << "megalopolises option " << valueString << " is unknown, defaulting to none.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "megalopolises option " << valueString << " is garbage, defaulting to none.";
		}
		Log(LogLevel::Info) << "megalopolises: " << static_cast<int>(configBlock.megalopolises);
	});
	registerKeyword("town_ranks", [this](std::istream& theStream) {
		const auto townRanksString = commonItems::getString(theStream);
		try
		{
			const auto townRanks = std::stoi(townRanksString);
			if (townRanks >= static_cast<int>(TOWNRANKS::Rules) && townRanks <= static_cast<int>(TOWNRANKS::Development))
				configBlock.townRanks = static_cast<TOWNRANKS>(townRanks);
			else
				Log(LogLevel::Warning) << "Town ranks option " << townRanksString << " is unknown, defaulting to the rules.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Town ranks option " << townRanksString << " is garbage, defaulting to the rules.";
		}
		Log(LogLevel::Info) << "Town ranks: " << static_cast<int>(configBlock.townRanks);
	});
	registerKeyword("discoveredBy", [this](std::istream& theStream) {
		const auto discoveredByString = commonItems::getString(theStream);
		try
		{
			const auto discoveredBy = std::stoi(discoveredByString);
			if (discoveredBy >= static_cast<int>(DISCOVEREDBY::Vanilla) && discoveredBy <= static_cast<int>(DISCOVEREDBY::ConnectedRange))
				configBlock.discoveredBy = static_cast<DISCOVEREDBY>(discoveredBy);
			else
				Log(LogLevel::Warning) << "Discovered by option " << discoveredByString << " is unknown, defaulting to vanilla.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Discovered by option " << discoveredByString << " is garbage, defaulting to vanilla.";
		}
		Log(LogLevel::Info) << "Discovered by: " << static_cast<int>(configBlock.discoveredBy);
	});
	registerKeyword("tribalConfederations", [this](std::istream& theStream) {
		const auto tribalConfederationsString = commonItems::getString(theStream);
		try
		{
			const auto tribalConfederations = std::stoi(tribalConfederationsString);
			if (tribalConfederations >= static_cast<int>(TRIBALCONFEDERATIONS::Keep) && tribalConfederations <= static_cast<int>(TRIBALCONFEDERATIONS::Leave))
				configBlock.tribalConfederations = static_cast<TRIBALCONFEDERATIONS>(tribalConfederations);
			else
				Log(LogLevel::Warning) << "Tribal confederations option " << tribalConfederationsString << " is unknown, defaulting to merging.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Tribal confederations option " << tribalConfederationsString << " is garbage, defaulting to merging.";
		}
		Log(LogLevel::Info) << "Tribal confederations: " << static_cast<int>(configBlock.tribalConfederations);
	});
	registerKeyword("cultures", [this](std::istream& theStream) {
		const auto culturesString = commonItems::getString(theStream);
		try
		{
			const auto cultures = std::stoi(culturesString);
			if (cultures >= static_cast<int>(CULTURES::OneToOne) && cultures <= static_cast<int>(CULTURES::Vanilla))
				configBlock.cultures = static_cast<CULTURES>(cultures);
			else
				Log(LogLevel::Warning) << "Cultures option " << culturesString << " is unknown, defaulting to one to one.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Cultures option " << culturesString << " is garbage, defaulting to one to one.";
		}
		Log(LogLevel::Info) << "Cultures: " << static_cast<int>(configBlock.cultures);
	});
	registerKeyword("country_culture", [this](std::istream& theStream) {
		const auto countryCultureString = commonItems::getString(theStream);
		try
		{
			const auto countryCulture = std::stoi(countryCultureString);
			if (countryCulture >= static_cast<int>(COUNTRYCULTURE::Ruler) && countryCulture <= static_cast<int>(COUNTRYCULTURE::RulerIfQuarter))
				configBlock.countryCulture = static_cast<COUNTRYCULTURE>(countryCulture);
			else
				Log(LogLevel::Warning) << "Country culture option " << countryCultureString << " is unknown, defaulting to the ruler's.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Country culture option " << countryCultureString << " is garbage, defaulting to the ruler's.";
		}
		Log(LogLevel::Info) << "Country culture: " << static_cast<int>(configBlock.countryCulture);
	});
	registerKeyword("country_religion", [this](std::istream& theStream) {
		const auto countryReligionString = commonItems::getString(theStream);
		try
		{
			const auto countryReligion = std::stoi(countryReligionString);
			if (countryReligion >= static_cast<int>(COUNTRYRELIGION::Ruler) && countryReligion <= static_cast<int>(COUNTRYRELIGION::RulerIfQuarter))
				configBlock.countryReligion = static_cast<COUNTRYRELIGION>(countryReligion);
			else
				Log(LogLevel::Warning) << "Country religion option " << countryReligionString << " is unknown, defaulting to the ruler's.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Country religion option " << countryReligionString << " is garbage, defaulting to the ruler's.";
		}
		Log(LogLevel::Info) << "Country religion: " << static_cast<int>(configBlock.countryReligion);
	});
	registerKeyword("holy_sites", [this](std::istream& theStream) {
		const auto holySitesString = commonItems::getString(theStream);
		try
		{
			const auto holySites = std::stoi(holySitesString);
			if (holySites >= static_cast<int>(HOLYSITES::Off) && holySites <= static_cast<int>(HOLYSITES::Replace))
				configBlock.holySites = static_cast<HOLYSITES>(holySites);
			else
				Log(LogLevel::Warning) << "Holy sites option " << holySitesString << " is unknown, defaulting to EU5's own.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Holy sites option " << holySitesString << " is garbage, defaulting to EU5's own.";
		}
		Log(LogLevel::Info) << "Holy sites: " << static_cast<int>(configBlock.holySites);
	});
	registerKeyword("holy_site_cities", [this](std::istream& theStream) {
		const auto holySiteCitiesString = commonItems::getString(theStream);
		try
		{
			const auto holySiteCities = std::stoi(holySiteCitiesString);
			if (holySiteCities >= static_cast<int>(HOLYSITECITIES::None) && holySiteCities <= static_cast<int>(HOLYSITECITIES::EminentAndDeveloped))
				configBlock.holySiteCities = static_cast<HOLYSITECITIES>(holySiteCities);
			else
				Log(LogLevel::Warning) << "Holy site cities option " << holySiteCitiesString << " is unknown, defaulting to eminent holy sites.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Holy site cities option " << holySiteCitiesString << " is garbage, defaulting to eminent holy sites.";
		}
		Log(LogLevel::Info) << "Holy site cities: " << static_cast<int>(configBlock.holySiteCities);
	});
	registerKeyword("holy_site_buildings", [this](std::istream& theStream) {
		const auto holySiteBuildingsString = commonItems::getString(theStream);
		try
		{
			const auto holySiteBuildings = std::stoi(holySiteBuildingsString);
			if (holySiteBuildings >= static_cast<int>(HOLYSITEBUILDINGS::None) && holySiteBuildings <= static_cast<int>(HOLYSITEBUILDINGS::AllTemples))
				configBlock.holySiteBuildings = static_cast<HOLYSITEBUILDINGS>(holySiteBuildings);
			else
				Log(LogLevel::Warning) << "Holy site buildings option " << holySiteBuildingsString << " is unknown, defaulting to great buildings.";
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Holy site buildings option " << holySiteBuildingsString << " is garbage, defaulting to great buildings.";
		}
		Log(LogLevel::Info) << "Holy site buildings: " << static_cast<int>(configBlock.holySiteBuildings);
	});
	registerKeyword("output_name", [this](std::istream& theStream) {
		const auto nameString = commonItems::getString(theStream);
		outputName = std::filesystem::u8path(nameString);
		Log(LogLevel::Info) << "Output Name: " << nameString;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void Configuration::verifyCK3Path()
{
	if (!commonItems::DoesFolderExist(CK3Path))
		throw std::runtime_error("CK3 path " + CK3Path.string() + " does not exist!");
	if (!commonItems::DoesFileExist(CK3Path / "binaries/ck3.exe") && !commonItems::DoesFileExist(CK3Path / "CK3game") &&
		 !commonItems::DoesFileExist(CK3Path / "binaries/ck3"))
		throw std::runtime_error(CK3Path.string() + " does not contain Crusader Kings 3!");
	if (!commonItems::DoesFileExist(CK3Path / "game/map_data/positions.txt"))
		throw std::runtime_error(CK3Path.string() + " does not appear to be a valid CK3 install!");
	Log(LogLevel::Info) << "\tCK3 install path is " << CK3Path.string();
	CK3Path = CK3Path / "game"; // We're adding "/game/" since all we ever need from now on is in that subdirectory. Mods mirror it.
}

void Configuration::verifyEU5Path()
{
	if (!commonItems::DoesFolderExist(EU5Path))
		throw std::runtime_error("EU5 path " + EU5Path.string() + " does not exist!");
	if (!commonItems::DoesFileExist(EU5Path / "binaries/eu5.exe") && !commonItems::DoesFileExist(EU5Path / "binaries/eu5"))
		throw std::runtime_error(EU5Path.string() + " does not contain Europa Universalis 5!");
	if (!commonItems::DoesFileExist(EU5Path / "game/in_game/map_data/definitions.txt"))
		throw std::runtime_error(EU5Path.string() + " does not appear to be a valid EU5 install!");
	Log(LogLevel::Info) << "\tEU5 install path is " << EU5Path.string();
	EU5Path = EU5Path / "game"; // Same as above, all we need is in the game subdirectory.
}

void Configuration::setOutputName()
{
	if (outputName.empty())
	{
		outputName = SaveGamePath.stem();
	}

	outputName = outputName.filename();
	const auto& u8Name = outputName.u8string();
	auto outputNameString = std::string(u8Name.begin(), u8Name.end());
	outputNameString = replaceCharacter(outputNameString, '-');
	outputNameString = replaceCharacter(outputNameString, ' ');
	outputName = commonItems::normalizeUTF8Path(outputNameString);

	// The output name ends up a folder we delete before writing into. It had better not be a way out of output/.
	if (outputName.empty() || outputName == "." || outputName == "..")
		outputName = "converted";

	Log(LogLevel::Info) << "Using output name " << outputName.string();
}

void Configuration::verifyCK3Version(const commonItems::ConverterVersion& converterVersion)
{
	CK3Version = GameVersion::extractVersionFromLauncher(CK3Path / "../launcher/launcher-settings.json");
	if (!CK3Version)
	{
		Log(LogLevel::Error) << "CK3 version could not be determined, proceeding blind!";
		return;
	}

	Log(LogLevel::Info) << "CK3 version: " << CK3Version->toShortString();

	if (converterVersion.getMinSource() > *CK3Version)
	{
		Log(LogLevel::Error) << "CK3 version is v" << CK3Version->toShortString() << ", converter requires minimum v"
									<< converterVersion.getMinSource().toShortString() << "!";
		throw std::runtime_error("Converter vs CK3 installation mismatch!");
	}
	if (!converterVersion.getMaxSource().isLargerishThan(*CK3Version))
	{
		Log(LogLevel::Error) << "CK3 version is v" << CK3Version->toShortString() << ", converter requires maximum v"
									<< converterVersion.getMaxSource().toShortString() << "!";
		throw std::runtime_error("Converter vs CK3 installation mismatch!");
	}
}

bool Configuration::predatesEU5Executable(const std::filesystem::path& file) const
{
	std::error_code errorCode;
	const auto fileTime = std::filesystem::last_write_time(file, errorCode);
	if (errorCode)
		return false;

	// EU5Path already points to game/, the executable sits next to it.
	for (const auto& executable: {EU5Path / "../binaries/eu5.exe", EU5Path / "../binaries/eu5"})
		if (const auto executableTime = std::filesystem::last_write_time(executable, errorCode); !errorCode)
			return fileTime < executableTime;
	return false;
}

void Configuration::verifyEU5Version(const commonItems::ConverterVersion& converterVersion)
{
	// EU5 installations don't say which version they are. The game does note its version down in the documents folder, in
	// continue_game.json, every time it saves. After an update that note still holds the old version until the player saves again, and
	// since the version is compiled into the exe, a note older than the exe is such a leftover. Updates only go forward, so the leftover still
	// tells us the least the installation can be - if even that is beyond what we support, we stop. Otherwise we're proceeding blind.
	if (const auto continueGame = EU5DocPath / "continue_game.json"; commonItems::DoesFileExist(continueGame))
	{
		EU5Version = GameVersion::extractVersionByStringFromLauncher("rawGameVersion", continueGame);
		if (EU5Version && predatesEU5Executable(continueGame))
		{
			if (!converterVersion.getMaxTarget().isLargerishThan(*EU5Version))
			{
				Log(LogLevel::Error) << "EU5 version is at least v" << EU5Version->toShortString() << ", converter requires maximum v"
											<< converterVersion.getMaxTarget().toShortString() << "!";
				throw std::runtime_error("Converter vs EU5 installation mismatch!");
			}
			Log(LogLevel::Warning) << "continue_game.json is older than the EU5 executable and doesn't know the current version.";
			EU5Version.reset();
		}
	}
	if (!EU5Version)
	{
		Log(LogLevel::Warning) << "EU5 installation doesn't tell its version, proceeding blind!";
		return;
	}

	Log(LogLevel::Info) << "EU5 version: " << EU5Version->toShortString();

	if (converterVersion.getMinTarget() > *EU5Version)
	{
		Log(LogLevel::Error) << "EU5 version is v" << EU5Version->toShortString() << ", converter requires minimum v"
									<< converterVersion.getMinTarget().toShortString() << "!";
		throw std::runtime_error("Converter vs EU5 installation mismatch!");
	}
	if (!converterVersion.getMaxTarget().isLargerishThan(*EU5Version))
	{
		Log(LogLevel::Error) << "EU5 version is v" << EU5Version->toShortString() << ", converter requires maximum v"
									<< converterVersion.getMaxTarget().toShortString() << "!";
		throw std::runtime_error("Converter vs EU5 installation mismatch!");
	}
}
