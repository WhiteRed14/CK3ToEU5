#include "outSetup.h"
#include "CommonFunctions.h"
#include "outFile.h"
#include <map>
#include <ranges>

namespace
{
// Whatever goes into a file nothing of vanilla's survives in. Each manager must still be there, empty.
const std::map<std::string, std::string> emptyManagers{{"04_religious_orders", "religious_order_manager = {\n}\n"}};
} // namespace

void OUT::outBookmark(std::ostream& output, const date& startDate)
{
	// Our file has vanilla's name, so vanilla's bookmarks are gone. They'd start a world whose countries we've changed under them.
	output << commonItems::utf8BOM;
	output << "bookmark_" << setupFolderName << " = {\n";
	output << "\tstart_date = " << startDate << "\n";
	output << "\tend_date = 1836.12.31\n";
	output << "\tsetup_folder = \"setup/" << setupFolderName << "\"\n";
	output << "}\n";
}

void OUT::outScenarios(std::ostream& output, const std::string& playerTag)
{
	// Vanilla's scenarios want vanilla's France and Castile. The only scenario we can vouch for is the player's own.
	output << commonItems::utf8BOM;
	if (playerTag.empty())
		return;
	output << playerTag << "_scenario = {\n";
	output << "\tcountry = " << playerTag << "\n";
	output << "\tflag = " << playerTag << "\n";
	output << "\tplayer_playstyle = MILITARY\n";
	output << "\tplayer_proficiency = NOVICE\n";
	output << "\tbookmark = bookmark_" << setupFolderName << "\n";
	output << "}\n";
}

void OUT::outIncludeFile(std::ostream& output, const std::string& fileStem)
{
	output << "# Nothing of CK3 in here. Vanilla's, as it is.\n";
	output << "include = \"setup/1337/" << fileStem << "\"\n";
}

void OUT::outEmptyFile(std::ostream& output, const std::string& fileStem)
{
	output << "# Nothing of vanilla's in here: religious orders come with their religions, and we don't carry those over yet.\n";
	if (const auto& managerItr = emptyManagers.find(fileStem); managerItr != emptyManagers.end())
		output << managerItr->second;
}

void OUT::outActiveGuelphsSituation(std::ostream& output)
{
	// Vanilla 1337's 22_situations.txt as it stands (EU5 1.4), with the Guelph-Ghibelline block uncommented: active, and both sides'
	// progress at vanilla's starting value. An include of vanilla's file can't be amended, so the rest is copied here and must follow
	// vanilla if it changes. Set up this way the situation's on_start (introduction events, the voters list) may never run; the
	// launcher calls this experimental.
	output << "# Vanilla's situations, with the Guelph-Ghibelline struggle running from the start (guelphs_ghibellines_situation = 2).\n";
	output << "situation_manager={\n";
	output << "\trise_of_the_ottomans={\n";
	output << "\t}\n";
	output << "\tguelphs_and_ghibellines={\n";
	output << "\t\tstatus=active\n";
	output << "\t\tvariables={\n";
	for (const auto& flag: {"guelphs_progress", "ghibellines_progress"})
	{
		output << "\t\t\tdata={ {\n";
		output << "\t\t\t\tflag=\"" << flag << "\"\n";
		output << "\t\t\t\ttick=0\n";
		output << "\t\t\t\tdata={\n";
		output << "\t\t\t\t\ttype=value\n";
		output << "\t\t\t\t\tidentity=100000\n";
		output << "\t\t\t\t}\n";
		output << "\t\t\t} }\n";
	}
	output << "\t\t}\n";
	output << "\t}\n";
	output << "}\n";
}

void OUT::exportBookmark(const std::filesystem::path& outputName, const date& startDate, const std::string& playerTag)
{
	auto bookmarks = openOutputFile(outputName, "main_menu/common/bookmarks/00_bookmarks.txt");
	outBookmark(bookmarks, startDate);
	bookmarks.close();

	auto scenarios = openOutputFile(outputName, "main_menu/common/scenarios/00_scenarios.txt");
	outScenarios(scenarios, playerTag);
	scenarios.close();
}

void OUT::exportPassThroughSetupFiles(const std::filesystem::path& outputName, const bool vanillaDevelopment, const bool guelphsDayOne)
{
	const auto setupPath = std::filesystem::path("main_menu/setup") / setupFolderName;
	for (const auto& fileStem: {"02_core", "03_markets", "08_institutions", "09_roads", "19_diseases", "21_locations", "22_situations", "24_town_rights"})
	{
		auto output = openOutputFile(outputName, setupPath / (std::string(fileStem) + ".txt"));
		if (guelphsDayOne && std::string(fileStem) == "22_situations")
			outActiveGuelphsSituation(output);
		else
			outIncludeFile(output, fileStem);
		output.close();
	}
	if (vanillaDevelopment)
	{
		auto output = openOutputFile(outputName, setupPath / "14_development.txt");
		outIncludeFile(output, "14_development");
		output.close();
	}
	for (const auto& fileStem: emptyManagers | std::views::keys)
	{
		auto output = openOutputFile(outputName, setupPath / (fileStem + ".txt"));
		outEmptyFile(output, fileStem);
		output.close();
	}
}
