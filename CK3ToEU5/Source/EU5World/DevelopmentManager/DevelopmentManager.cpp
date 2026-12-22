#include "DevelopmentManager.h"
#include "Log.h"
#include <algorithm>
#include <cmath>
#include <ranges>
#include <sstream>

void EU5::DevelopmentManager::loadVanillaFormula(const VanillaBlock& formula)
{
	vanillaTerms.clear();
	vanillaValues.clear();
	locationTerms.clear();

	for (const auto& [key, raw]: formula.getItems())
	{
		const auto& value = formula.getValue(key);
		if (!value)
		{
			Log(LogLevel::Warning) << "Development term " << key << " is not a simple value. Dropping it.";
			continue;
		}
		try
		{
			vanillaValues[key] = std::stod(*value);
			vanillaTerms.emplace_back(key, *value);
		}
		catch (const std::exception&)
		{
			Log(LogLevel::Warning) << "Development term " << key << " = " << *value << " is not a number. Dropping it.";
		}
	}
}

double EU5::DevelopmentManager::getTerm(const std::string& key) const
{
	if (const auto& value = vanillaValues.find(key); value != vanillaValues.end())
		return value->second;
	return 0.0;
}

double EU5::DevelopmentManager::getParentsDevelopment(const std::string& location, const RegionManager& regionManager) const
{
	const auto& locationParents = regionManager.getLocationParents();
	const auto& parents = locationParents.find(location);
	if (parents == locationParents.end())
		return 0.0;
	return getTerm(parents->second.region) + getTerm(parents->second.area) + getTerm(parents->second.province);
}

double EU5::DevelopmentManager::getGeographicDevelopment(const std::string& location, const RegionManager& regionManager) const
{
	if (const auto& ours = locationTerms.find(location); ours != locationTerms.end())
		return getParentsDevelopment(location, regionManager) + ours->second;
	return getParentsDevelopment(location, regionManager) + getTerm(location);
}

void EU5::DevelopmentManager::setGeographicDevelopment(const std::string& location, const double geographicDevelopment, const RegionManager& regionManager)
{
	if (!regionManager.locationIsValid(location))
	{
		Log(LogLevel::Warning) << "Cannot set development for " << location << ", it is not on EU5's map.";
		return;
	}
	locationTerms[location] = geographicDevelopment - getParentsDevelopment(location, regionManager);
}

std::vector<std::pair<std::string, std::string>> EU5::DevelopmentManager::getFormula() const
{
	std::vector<std::pair<std::string, std::string>> formula;
	for (const auto& [key, value]: vanillaTerms)
		if (!locationTerms.contains(key))
			formula.emplace_back(key, value);

	for (const auto& [location, term]: locationTerms)
	{
		const auto rounded = std::round(term * 100.0) / 100.0;
		if (rounded == 0.0)
			continue;
		std::stringstream text; // 9.5, not 9.500000
		text << rounded;
		formula.emplace_back(location, text.str());
	}
	return formula;
}

namespace
{
const std::vector<std::string> landTraits = {"vegetation", "climate", "topography"};
}

double EU5::DevelopmentManager::getLandTerms(const std::map<std::string, std::string>& traits,
	 const bool coastal,
	 const double harborSuitability,
	 const int riverSize) const
{
	double land = getTerm("base");
	for (const auto& trait: landTraits)
		if (const auto& value = traits.find(trait); value != traits.end())
			land += getTerm(value->second);
	if (coastal)
		land += getTerm("coastal") * harborSuitability;
	land += getTerm("river") * riverSize;
	return land;
}

void EU5::DevelopmentManager::overrideLandTerms(const mappers::DevTerrainMapper& terrainMapper)
{
	const auto setTerm = [this](const std::string& key, const double value) {
		std::stringstream text;
		text << std::round(value * 100.0) / 100.0;
		vanillaValues[key] = value;
		if (const auto& term = std::ranges::find(vanillaTerms, key, &std::pair<std::string, std::string>::first); term != vanillaTerms.end())
			term->second = text.str();
		else
			vanillaTerms.emplace_back(key, text.str());
	};
	auto changed = 0;
	for (const auto& values: terrainMapper.getTraitValues() | std::views::values)
		for (const auto& [key, value]: values)
		{
			setTerm(key, value);
			++changed;
		}
	setTerm("coastal", terrainMapper.getCoastal());
	setTerm("river", terrainMapper.getRiverValue(1));
	Log(LogLevel::Info) << "<> " << changed + 2 << " terms of the development formula are the converter's.";
}

double EU5::DevelopmentManager::getTerrainDifference(const mappers::DevTerrainMapper& terrainMapper,
	 const std::map<std::string, std::string>& traits,
	 const bool coastal,
	 const double harborSuitability,
	 const int riverSize,
	 const bool lakeShore) const
{
	double difference = 0.0;
	for (const auto& trait: landTraits)
		if (const auto& value = traits.find(trait); value != traits.end())
			if (const auto& ours = terrainMapper.getTraitValue(trait, value->second))
				difference += *ours - getTerm(value->second);
	if (coastal)
		difference += (terrainMapper.isCoastalTimesHarbor() ? terrainMapper.getCoastal() * harborSuitability : terrainMapper.getCoastal()) -
						  getTerm("coastal") * harborSuitability;
	if (riverSize > 0)
		difference += terrainMapper.getRiverValue(riverSize) - getTerm("river") * riverSize;
	if (lakeShore)
		difference += terrainMapper.getLakeShore();
	return difference;
}
