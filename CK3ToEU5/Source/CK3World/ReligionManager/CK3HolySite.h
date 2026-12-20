#ifndef CK3_HOLY_SITE_H
#define CK3_HOLY_SITE_H
#include "Parser.h"
#include <optional>
#include <vector>

/* religion={ holy_sites={ 0={ holy_site_type=jerusalem inventory={ ... } is_active=yes total_artifact_rarity=5 faiths={ 13 14 } barony=9139 } } }
 *
 * A holy site is a barony some faiths revere. The type is CK3's holy_site_types key: a fixed site (jerusalem, mount_tai) or, for
 * sites founded in game, a dynamic kind (site_of_ancestors) that says nothing of where it is. The barony (a title ID) does. Each
 * faith keeps its own list of the sites it reveres, and which of them are eminent. Relics enshrined there add up to the total
 * artifact rarity (1 common to 4 illustrious, per relic).
 */

namespace CK3
{
class HolySite: commonItems::parser
{
  public:
	using commonItems::parser::foundScalar;
	HolySite() = default;
	HolySite(std::istream& theStream, long long theID);

	[[nodiscard]] auto getID() const { return ID; }
	[[nodiscard]] const auto& getType() const { return type; }
	[[nodiscard]] const auto& getBaronyID() const { return baronyID; }
	[[nodiscard]] const auto& getFaithIDs() const { return faithIDs; }
	[[nodiscard]] auto getRelicRarity() const { return relicRarity; }

  private:
	void registerKeys();

	long long ID = 0;
	std::string type;
	std::optional<long long> baronyID;
	std::vector<long long> faithIDs;
	int relicRarity = 0;
};
} // namespace CK3

#endif // CK3_HOLY_SITE_H
