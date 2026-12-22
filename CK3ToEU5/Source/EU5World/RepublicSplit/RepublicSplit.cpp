#include "RepublicSplit.h"
#include "SetupTemplateLoader/SetupTemplateLoader.h"
#include "VanillaSetupLoader/VanillaCountry.h"
#include <algorithm>
#include <cctype>
#include <regex>

std::vector<std::string> EU5::RepublicSplit::pickBaronies(std::vector<BaronyCandidate> candidates, const BaronyRules& rules)
{
	// Best developed first; ties by name, so that the save's order doesn't matter.
	std::ranges::sort(candidates, [](const BaronyCandidate& a, const BaronyCandidate& b) {
		if (a.development != b.development)
			return a.development > b.development;
		return a.barony < b.barony;
	});
	std::vector<std::string> picked;
	std::map<std::string, int> perLiege;
	std::map<std::string, int> perKind;
	for (const auto& candidate: candidates)
	{
		if (rules.ownLocationOnly && !candidate.ownLocation)
			continue;
		if (rules.minDevelopment && candidate.development < *rules.minDevelopment)
			continue;
		if (rules.minBuildings && candidate.buildings < *rules.minBuildings)
			continue;
		if (rules.perLiegeMax && perLiege[candidate.liege] >= *rules.perLiegeMax)
			continue;
		if (rules.quota)
		{
			const auto& wanted = rules.quota->find(candidate.kind);
			if (wanted == rules.quota->end() || perKind[candidate.kind] >= wanted->second)
				continue;
		}
		picked.emplace_back(candidate.barony);
		++perLiege[candidate.liege];
		++perKind[candidate.kind];
	}
	return picked;
}

std::optional<std::string> EU5::RepublicSplit::vanillaGovernmentType(const VanillaCountry& country, const SetupTemplateLoader& templates)
{
	// government = { ... type = republic ... }: "type" as a word of its own, so parliament_type doesn't count.
	static const std::regex typeRegex(R"((?:^|[\s{])type\s*=\s*([A-Za-z_]+))");
	std::vector<std::string> includes;
	for (const auto& [key, raw]: country.getItems())
	{
		if (key == "government")
		{
			if (std::smatch match; std::regex_search(raw, match, typeRegex))
				return match[1].str();
		}
		else if (key == "include")
		{
			// raw is = "catholic_free_city": the name without the = and the quotes.
			auto name = raw;
			std::erase_if(name, [](const char c) {
				return c == '=' || c == '"' || std::isspace(static_cast<unsigned char>(c));
			});
			if (!name.empty())
				includes.emplace_back(name);
		}
	}
	for (const auto& name: includes)
		if (const auto& setupTemplate = templates.getSetupTemplate(name); setupTemplate && setupTemplate->governmentType)
			return setupTemplate->governmentType;
	return std::nullopt;
}
