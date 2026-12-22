#include "outLocations.h"
#include "CommonFunctions.h"
#include "outFile.h"
#include "outSetup/outSetup.h"
#include <iomanip>
#include <ranges>

void OUT::outPops(std::ostream& output,
	 const std::map<std::string, EU5::VanillaBlock>& vanillaPops,
	 const std::map<std::string, std::shared_ptr<EU5::Location>>& locations)
{
	output << "locations = {\n";
	for (const auto& [location, block]: vanillaPops)
		output << block.toString(location) << "\n";
	const auto oldFlags = output.flags();
	const auto oldPrecision = output.precision();
	output << std::fixed << std::setprecision(3);
	for (const auto& [name, location]: locations)
	{
		if (location->getPops().empty())
			continue;
		output << name << " = {\n";
		for (const auto& pop: location->getPops())
			output << "\tdefine_pop = { type = " << pop.type << " size = " << pop.size << " culture = " << pop.culture << " religion = " << pop.religion << " }\n";
		output << "}\n";
	}
	output << "}\n";
	output.flags(oldFlags);
	output.precision(oldPrecision);
}

void OUT::outCitiesAndBuildings(std::ostream& output,
	 const std::map<std::string, EU5::VanillaBlock>& vanillaLocationSetups,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaBuildings,
	 const std::map<std::string, std::shared_ptr<EU5::Location>>& locations)
{
	output << "locations = {\n";
	for (const auto& [location, block]: vanillaLocationSetups)
		output << "\t" << block.toString(location) << "\n";
	for (const auto& [name, location]: locations)
	{
		// Rural settlements are what EU5 assumes anyway.
		if ((location->getRank().empty() || location->getRank() == "rural_settlement") && location->getTownSetup().empty())
			continue;
		output << "\t" << name << " = {";
		if (!location->getRank().empty())
			output << " rank = " << location->getRank();
		if (!location->getTownSetup().empty())
			output << " town_setup = " << location->getTownSetup();
		output << " }\n";
	}
	output << "}\n\n";

	output << "building_manager = {\n";
	for (const auto& [type, block]: vanillaBuildings)
		output << "\t" << block.toString(type) << "\n";
	for (const auto& [name, location]: locations)
		for (const auto& building: location->getBuildings())
		{
			// The owner's, unless a building country owns it (fork, plan 2: the Hansa's kontor, a clan's yakata, also on unowned land).
			const auto& tag = building.tag.empty() ? location->getOwner() : building.tag;
			if (tag.empty())
				continue;
			output << "\t" << building.type << " = { tag = " << tag << " level = " << building.level << " location = " << name << " }\n";
		}
	output << "}\n";
}

void OUT::outDevelopment(std::ostream& output, const std::vector<std::pair<std::string, std::string>>& developmentItems)
{
	output << "development = {\n";
	output << "# Vanilla's formula for the lay of the land, CK3's development for the places CK3 knew. All added together.\n";
	for (const auto& [key, value]: developmentItems)
		output << "\t" << key << " = " << value << "\n";
	output << "}\n";
}

void OUT::outReligion(std::ostream& output,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaBuildings,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaReligions)
{
	output << "building_manager = {\n";
	for (const auto& [type, block]: vanillaBuildings)
		output << "\t" << block.toString(type) << "\n";
	output << "}\n";
	output << "religion_manager = {\n";
	for (const auto& [religion, block]: vanillaReligions)
		output << "\t" << block.toString(religion) << "\n";
	output << "}\n";
}

void OUT::exportLocations(const std::filesystem::path& outputName,
	 const std::map<std::string, EU5::VanillaBlock>& vanillaPops,
	 const std::map<std::string, EU5::VanillaBlock>& vanillaLocationSetups,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaBuildings,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaReligiousBuildings,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaReligions,
	 const std::map<std::string, std::shared_ptr<EU5::Location>>& locations,
	 const std::optional<std::vector<std::pair<std::string, std::string>>>& developmentItems)
{
	const auto setupPath = std::filesystem::path("main_menu/setup") / setupFolderName;

	auto pops = openOutputFile(outputName, setupPath / "06_pops.txt");
	outPops(pops, vanillaPops, locations);
	pops.close();

	auto cities = openOutputFile(outputName, setupPath / "07_cities_and_buildings.txt");
	outCitiesAndBuildings(cities, vanillaLocationSetups, vanillaBuildings, locations);
	cities.close();

	auto religion = openOutputFile(outputName, setupPath / "13_religion.txt");
	outReligion(religion, vanillaReligiousBuildings, vanillaReligions);
	religion.close();

	if (developmentItems)
	{
		auto development = openOutputFile(outputName, setupPath / "14_development.txt");
		outDevelopment(development, *developmentItems);
		development.close();
	}
}
