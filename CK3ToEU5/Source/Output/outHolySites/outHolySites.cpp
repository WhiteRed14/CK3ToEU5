#include "outHolySites.h"
#include "CommonFunctions.h"
#include "outFile.h"

void OUT::outHolySite(std::ostream& output, const EU5::HolySite& holySite)
{
	output << holySite.key << " = {\n";
	output << "\tlocation = " << holySite.location << "\n";
	output << "\ttype = " << holySite.type << "\n";
	output << "\timportance = " << holySite.importance << "\n";
	output << "\treligions = {";
	for (const auto& religion: holySite.religions)
		output << " " << religion;
	output << " }\n";
	output << "}\n";
}

void OUT::exportHolySites(const std::filesystem::path& outputName,
	 const std::vector<EU5::HolySite>& holySites,
	 const std::map<std::string, std::vector<EU5::VanillaHolySite>>& changedVanillaFiles)
{
	const std::filesystem::path folder("in_game/common/holy_sites");
	if (!holySites.empty())
	{
		auto output = openOutputFile(outputName, folder / "ck3toeu5_holy_sites.txt");
		output << commonItems::utf8BOM;
		for (const auto& holySite: holySites)
			outHolySite(output, holySite);
		output.close();
	}
	for (const auto& [fileName, sites]: changedVanillaFiles)
	{
		auto output = openOutputFile(outputName, folder / fileName);
		output << commonItems::utf8BOM;
		output << "# EU5's own, without the religions CK3 gave holy sites to.\n";
		for (const auto& site: sites)
			output << site.block.toString(site.key) << "\n";
		output.close();
	}
}
