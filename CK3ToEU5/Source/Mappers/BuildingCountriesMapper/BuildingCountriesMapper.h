#ifndef BUILDING_COUNTRIES_MAPPER_H
#define BUILDING_COUNTRIES_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <set>
#include <string>

/* Fork (plan 2, launcher options banks_hansa and japanese_clans): configurables/building_countries.txt. Which vanilla building
 * countries are the Hansa and the banks, where the from-CK3 choice puts their buildings (regions, the hosts' religion groups, the
 * banks' seat regions), and which CK3 governments make Japanese clans with how many shoen and yamashiro. See the file's header and
 * EU5World::convertBuildingCountries.
 */

namespace mappers
{
class BuildingCountriesMapper: commonItems::parser
{
  public:
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] const auto& getHansaTags() const { return hansaTags; }
	[[nodiscard]] const auto& getBankTags() const { return bankTags; }
	[[nodiscard]] const auto& getHansaRegions() const { return hansaRegions; }
	[[nodiscard]] const auto& getBankSeatRegions() const { return bankSeatRegions; }
	[[nodiscard]] const auto& getReligionGroups() const { return religionGroups; }
	[[nodiscard]] const auto& getClanGovernments() const { return clanGovernments; }
	[[nodiscard]] auto getClanShoen() const { return clanShoen; }
	[[nodiscard]] auto getClanYamashiro() const { return clanYamashiro; }

  private:
	void registerKeys();

	// The shipped file's values, in case it goes missing.
	std::set<std::string> hansaTags = {"HSA"};
	std::set<std::string> bankTags = {"PRZ", "BRD", "ACC"};
	std::set<std::string> hansaRegions = {"north_german_region", "baltic_region", "scandinavian_region"};
	std::set<std::string> bankSeatRegions = {"italy_region"};
	std::set<std::string> religionGroups = {"christian"};
	std::set<std::string> clanGovernments = {"japan_feudal_government", "japan_administrative_government"};
	int clanShoen = 2;
	int clanYamashiro = 2;
};
} // namespace mappers

#endif // BUILDING_COUNTRIES_MAPPER_H
