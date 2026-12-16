#ifndef CK3_DYNASTY_MANAGER_H
#define CK3_DYNASTY_MANAGER_H
#include "CK3Dynasty.h"
#include "CK3House.h"
#include "Parser.h"
#include <map>

/* dynasties={ dynasty_house={ ...houses... } dynasties={ ...dynasties... } }
 * Characters belong to houses, houses belong to dynasties. Houses carry the names, so they get the localization treatment.
 */

namespace CK3
{
class CharacterManager;
class CoatOfArmsManager;
class LocalizationLoader;
class HouseNameLoader;
class DynastyManager: commonItems::parser
{
  public:
	DynastyManager() = default;

	void loadDynasties(std::istream& theStream);

	void linkDynasties() const;
	void linkHeads(const CharacterManager& characterManager) const;
	void linkCoats(const CoatOfArmsManager& coatManager) const;
	void localizeHouses(const LocalizationLoader& localizationLoader, const HouseNameLoader& houseNameLoader) const;

	[[nodiscard]] const auto& getDynasties() const { return dynasties; }
	[[nodiscard]] const auto& getHouses() const { return houses; }
	[[nodiscard]] std::shared_ptr<Dynasty> getDynasty(long long theID) const;
	[[nodiscard]] std::shared_ptr<House> getHouse(long long theID) const;

  private:
	void registerKeys();
	void linkMainHouses() const;
	[[nodiscard]] static std::string makeReadable(const std::string& key);

	parser housesParser;
	parser dynastiesParser;

	std::map<long long, std::shared_ptr<Dynasty>> dynasties;
	std::map<long long, std::shared_ptr<House>> houses;
};
} // namespace CK3

#endif // CK3_DYNASTY_MANAGER_H
