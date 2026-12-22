#include "outDiplomacy.h"
#include "CommonFunctions.h"
#include "outFile.h"
#include "outSetup/outSetup.h"
#include <map>

namespace
{
void outList(std::ostream& output, const std::string& key, const std::vector<std::string>& items)
{
	if (items.empty())
		return;
	output << "\t\t" << key << " = {";
	for (const auto& item: items)
		output << " " << item;
	output << " }\n";
}

void outParticipants(std::ostream& output, const std::string& side, const std::vector<EU5::WarParticipant>& participants)
{
	for (const auto& participant: participants)
	{
		output << "\t\t" << side << " = { country = " << participant.tag << " request = {";
		if (!participant.caller.empty())
			output << " caller = " << participant.caller;
		output << " reason = " << participant.reason;
		if (!participant.which.empty())
			output << " which = " << participant.which;
		output << " } }\n";
	}
}
} // namespace

void OUT::outDiplomacy(std::ostream& output,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaRelations,
	 const std::vector<EU5::Agreement>& agreements)
{
	output << "diplomacy_manager = {\n";
	for (const auto& [type, block]: vanillaRelations)
		output << "\t" << block.toString(type) << "\n";
	for (const auto& agreement: agreements)
	{
		output << "\t" << agreement.type << " = { first = " << agreement.first << " second = " << agreement.second;
		if (!agreement.subjectType.empty())
			output << " subject_type = " << agreement.subjectType;
		if (!agreement.relation.empty())
			output << " type = " << agreement.relation;
		if (agreement.startDate)
			output << " start_date = " << *agreement.startDate;
		output << " }\n";
	}
	output << "}\n";
}

void OUT::outInternationalOrganization(std::ostream& output, const EU5::InternationalOrganization& organization)
{
	output << "\tadd_international_organization = {\n";
	output << "\t\ttype = " << organization.type << "\n";
	if (organization.creationDate)
		output << "\t\tcreation_date = " << *organization.creationDate << "\n";
	outList(output, "members", organization.members);
	if (!organization.leader.empty())
		output << "\t\tleader = " << organization.leader << "\n";
	outList(output, "regions", organization.regions);
	outList(output, "areas", organization.areas);
	outList(output, "locations", organization.locations);
	for (const auto& [role, tags]: organization.roles)
		outList(output, role, tags);
	outList(output, "laws", organization.laws);
	if (!organization.variables.empty())
	{
		output << "\t\tvariables = {\n";
		for (const auto& [variable, value]: organization.variables)
			output << "\t\t\t" << variable << " = " << value << "\n";
		output << "\t\t}\n";
	}
	output << "\t}\n";
}

void OUT::outInternationalOrganizations(std::ostream& output,
	 const std::vector<EU5::VanillaBlock>& vanillaOrganizations,
	 const std::vector<EU5::InternationalOrganization>& organizations)
{
	output << "international_organization_manager = {\n";
	for (const auto& block: vanillaOrganizations)
		output << "\t" << block.toString("add_international_organization") << "\n";
	for (const auto& organization: organizations)
		outInternationalOrganization(output, organization);
	output << "}\n";
}

void OUT::outVanillaManager(std::ostream& output, const std::string& managerName, const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaBlocks)
{
	output << managerName << " = {\n";
	for (const auto& [key, block]: vanillaBlocks)
		output << "\t" << block.toString(key) << "\n";
	output << "}\n";
}

void OUT::outArmies(std::ostream& output, const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaArmies, const std::vector<EU5::Army>& armies)
{
	output << "unit_manager = {\n";
	for (const auto& [key, block]: vanillaArmies)
		output << "\t" << block.toString(key) << "\n";
	for (const auto& army: armies)
	{
		output << "\tarmy = {\n";
		output << "\t\tcountry = " << army.tag << "\n";
		output << "\t\tlocation = " << army.location << "\n";
		output << "\t\tsub_units = {\n";
		for (auto subunit = 0; subunit < army.subunits; ++subunit)
			output << "\t\t\t" << army.unitType << " = { strength = 1 }\n";
		output << "\t\t}\n";
		output << "\t}\n";
	}
	output << "}\n";
}

void OUT::exportDiplomacy(const std::filesystem::path& outputName,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaRelations,
	 const std::vector<EU5::Agreement>& agreements,
	 const std::vector<EU5::VanillaBlock>& vanillaOrganizations,
	 const std::vector<EU5::InternationalOrganization>& organizations,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaColonies,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaArmies,
	 const std::vector<EU5::Army>& armies)
{
	const auto setupPath = std::filesystem::path("main_menu/setup") / setupFolderName;

	auto diplomacy = openOutputFile(outputName, setupPath / "12_diplomacy.txt");
	outDiplomacy(diplomacy, vanillaRelations, agreements);
	diplomacy.close();

	auto organizationOutput = openOutputFile(outputName, setupPath / "15_international_organizations.txt");
	outInternationalOrganizations(organizationOutput, vanillaOrganizations, organizations);
	organizationOutput.close();

	auto colonies = openOutputFile(outputName, setupPath / "23_colonies.txt");
	outVanillaManager(colonies, "colony_manager", vanillaColonies);
	colonies.close();

	auto armiesOutput = openOutputFile(outputName, setupPath / "27_armies.txt");
	outArmies(armiesOutput, vanillaArmies, armies);
	armiesOutput.close();
}

void OUT::outWar(std::ostream& output, const EU5::War& war, const int ordinal)
{
	// "1st Castile-Aragon War": NORMAL_WAR_NAME names it after the two leaders.
	const auto& attacker = war.attackers.front().tag;
	const auto& defender = war.defenders.front().tag;
	output << "\twar = {\n";
	output << "\t\twar_name = { name = \"NORMAL_WAR_NAME\" ordinal = " << ordinal << " first = { name = \"" << attacker << "\" } second = { name = \""
			 << defender << "\" } }\n";
	output << "\t\ttake_province = { type = conquer_province casus_belli = cb_conquer_province location = " << war.targetLocation << " }\n";
	output << "\t\tstart_date = " << war.startDate << "\n";
	output << "\t\taction = " << war.actionDate << "\n";
	outParticipants(output, "attacker", war.attackers);
	outParticipants(output, "defender", war.defenders);
	output << "\t}\n";
}

void OUT::outWars(std::ostream& output,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaWars,
	 const std::vector<EU5::War>& wars,
	 const std::vector<EU5::Truce>& truces)
{
	output << "war_manager = {\n";
	for (const auto& [key, block]: vanillaWars)
		output << "\t" << block.toString(key) << "\n";
	std::map<std::pair<std::string, std::string>, int> ordinals;
	for (const auto& war: wars)
		outWar(output, war, ++ordinals[{war.attackers.front().tag, war.defenders.front().tag}]);
	for (const auto& truce: truces)
		output << "\ttruce = { attacker = " << truce.first << " defender = " << truce.second << " start_date = " << truce.startDate
				 << " months = " << truce.months << " }\n";
	output << "}\n";
}

void OUT::exportWars(const std::filesystem::path& outputName,
	 const std::vector<std::pair<std::string, EU5::VanillaBlock>>& vanillaWars,
	 const std::vector<EU5::War>& wars,
	 const std::vector<EU5::Truce>& truces)
{
	auto output = openOutputFile(outputName, std::filesystem::path("main_menu/setup") / setupFolderName / "16_wars.txt");
	outWars(output, vanillaWars, wars, truces);
	output.close();
}
