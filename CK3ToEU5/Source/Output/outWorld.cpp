#include "outWorld.h"
#include "CommonFunctions.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include "outCharacters/outCharacters.h"
#include "outCoatsOfArms/outCoatsOfArms.h"
#include "outCountries/outCountries.h"
#include "outCultures/outCultures.h"
#include "outDiplomacy/outDiplomacy.h"
#include "outHolySites/outHolySites.h"
#include "outFile.h"
#include "outLocalizations/outLocalizations.h"
#include "outLocations/outLocations.h"
#include "outMetadataFile/outMetadataFile.h"
#include "outSetup/outSetup.h"
#include "outVanilla/outVanilla.h"
#include <filesystem>
#include <stdexcept>

void OUT::exportWorld(const Configuration& configuration, const EU5::World& world, const commonItems::ConverterVersion& converterVersion)
{
	const auto& outputName = configuration.getOutputName();
	const auto& vanilla = world.getVanillaSetup();

	Log(LogLevel::Info) << "---> Le Dump <---";
	std::filesystem::create_directories("output");
	Log(LogLevel::Progress) << "80 %";

	// Delete old conversion
	if (commonItems::DoesFolderExist("output" / outputName))
	{
		Log(LogLevel::Info) << "<< Deleting existing mod folder.";
		if (std::filesystem::remove_all("output" / outputName) == static_cast<std::uintmax_t>(-1))
			throw std::runtime_error("Could not delete existing output/" + outputName.string() + "! Please delete it manually and retry.");
	}
	Log(LogLevel::Progress) << "81 %";

	Log(LogLevel::Info) << "<< Copying Mod Template from blankMod/output to output/" << outputName.string();
	try
	{
		std::filesystem::copy("blankMod/output", "output" / outputName, std::filesystem::copy_options::recursive);
	}
	catch (...)
	{
		throw std::runtime_error("Error copying mod template! Is the output/ folder writable?");
	}
	Log(LogLevel::Progress) << "83 %";

	Log(LogLevel::Info) << "<- Crafting .metadata File";
	exportMetadataFile(outputName, converterVersion.getMaxTarget().toShortString());
	exportVersion(outputName, converterVersion);
	Log(LogLevel::Progress) << "84 %";

	Log(LogLevel::Info) << "<- Writing Bookmark";
	exportBookmark(outputName, world.getStartDate(), world.getPlayerTag());
	const auto& developmentManager = world.getDevelopmentManager();
	exportPassThroughSetupFiles(outputName,
		 developmentManager.isVanilla(),
		 configuration.configBlock.guelphsSituation == Configuration::GUELPHSSITUATION::DayOne);
	Log(LogLevel::Progress) << "86 %";

	Log(LogLevel::Info) << "<- Writing Countries";
	exportCountries(outputName, world.getCountries(), world.getCurrentAge(), vanilla.getAbsentCountries(), world.getCountryDefinitions(), world.getPopCountries(), world.getBuildingCountries());
	Log(LogLevel::Progress) << "89 %";

	Log(LogLevel::Info) << "<- Writing Coats of Arms";
	exportCoatsOfArms(outputName, world.getCountries(), world.getCoatTexturesToCopy());
	Log(LogLevel::Info) << "<- Writing Cultures";
	exportCultures(outputName, world.getNewCultures());
	exportLanguages(outputName, world.getLanguageBlocks(), world.getLanguageFiles(), world.getNewDialects());
	Log(LogLevel::Info) << "<- Writing Religions";
	exportReligions(outputName, world.getNewReligions(), world.getReligionIcons());
	exportHolySites(outputName, world.getHolySites(), world.getChangedVanillaHolySites());
	Log(LogLevel::Info) << "<- Writing Characters and Dynasties";
	exportCharacters(outputName, vanilla.getCharacters(), world.getCharacters(), world.getDynasties());
	Log(LogLevel::Progress) << "92 %";

	Log(LogLevel::Info) << "<- Writing Pops, Towns and Buildings";
	exportLocations(outputName,
		 vanilla.getPops(),
		 vanilla.getLocationSetups(),
		 vanilla.getBuildings(),
		 vanilla.getReligiousBuildings(),
		 vanilla.getReligions(),
		 world.getLocations(),
		 developmentManager.isVanilla() ? std::nullopt : std::make_optional(developmentManager.getFormula()));
	Log(LogLevel::Progress) << "95 %";

	Log(LogLevel::Info) << "<- Writing Diplomacy";
	exportDiplomacy(outputName,
		 vanilla.getDiplomacy(),
		 world.getAgreements(),
		 vanilla.getInternationalOrganizations(),
		 world.getInternationalOrganizations(),
		 vanilla.getColonies(),
		 vanilla.getArmies(),
		 world.getArmies());
	exportWars(outputName, vanilla.getWars(), world.getWars(), world.getTruces());
	Log(LogLevel::Info) << "<- Writing What Vanilla Keeps";
	exportVanillaSurvivors(outputName, vanilla, world.getOpinions(), world.getRivalries(), world.getWorksOfArt());
	Log(LogLevel::Progress) << "97 %";

	Log(LogLevel::Info) << "<- Writing Localizations";
	exportLocalizations(outputName, world.getLocalizations());
	Log(LogLevel::Progress) << "99 %";
}

void OUT::exportVersion(const std::filesystem::path& outputName, const commonItems::ConverterVersion& converterVersion)
{
	auto output = openOutputFile(outputName, "ck3toeu5_version.txt");
	output << converterVersion;
	output.close();
}
