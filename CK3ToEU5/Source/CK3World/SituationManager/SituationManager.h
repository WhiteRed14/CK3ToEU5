#ifndef CK3_SITUATION_MANAGER_H
#define CK3_SITUATION_MANAGER_H
#include "Parser.h"
#include <map>
#include <set>
#include <string>

/* Fork (plan 6, celestial_emperor = 5): CK3's situations, as far as the Mandate of Heaven needs them.
 *
 * situation_manager={ database={ 0={ type=dynastic_cycle start_date=-221.1.1 sub_region_refs={ 0 } history={ ... } ... } } }
 * lists the running situations by ID (the dynastic cycle of China, the steppe seasons...).
 * situation_sub_region_manager={ database={ 0={ situation=0 data={ key="core" ... } titles={ 14623 14629 ... } phase={ ... } } } }
 * lists their sub-regions: which situation each belongs to and, for the dynastic cycle, the county titles of its "core", the
 * lands the cycle is about (China proper in the 1172 test save: 385 counties such as c_henan).
 *
 * We keep the IDs, and once the titles are loaded linkTitles turns them into county names. The EU5 side counts who holds most
 * of them (EU5World::convertDiplomacy). Read whatever the celestial_emperor choice: it's small and costs nothing.
 */

namespace CK3
{
class TitleManager;
class SituationManager
{
  public:
	void loadSituations(std::istream& theStream);	// situation_manager
	void loadSubRegions(std::istream& theStream);	// situation_sub_region_manager
	void linkTitles(const TitleManager& titleManager); // after the titles are loaded

	[[nodiscard]] const auto& getSituationTypes() const { return situationTypes; } // ID -> dynastic_cycle
	[[nodiscard]] std::set<long long> getDynasticCycleTitleIDs() const;					// every title of every dynastic cycle sub-region
	[[nodiscard]] const auto& getDynasticCycleCounties() const { return dynasticCycleCounties; } // c_henan..., after linkTitles

  private:
	struct SubRegion
	{
		long long situation = -1;
		std::string key; // core
		std::set<long long> titles;
	};

	std::map<long long, std::string> situationTypes;
	std::map<long long, SubRegion> subRegions;
	std::set<std::string> dynasticCycleCounties;
};
} // namespace CK3

#endif // CK3_SITUATION_MANAGER_H
