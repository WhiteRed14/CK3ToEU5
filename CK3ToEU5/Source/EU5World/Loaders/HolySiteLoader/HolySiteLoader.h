#ifndef EU5_HOLY_SITE_LOADER_H
#define EU5_HOLY_SITE_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include "VanillaSetupLoader/VanillaBlock.h"
#include <map>
#include <string>
#include <vector>

/* EU5's own holy sites, from in_game/common/holy_sites:
 * the_vatican = { location = rome type = christian_holy_site importance = 4 religions = { catholic bosnian_church } }
 * Optionally god = <god> and avatar = <avatar>, which Hindu gods and avatars need to be reachable. We keep each file's
 * definitions whole and in order, as a mod that changes one must write out the whole file under the same name.
 */

namespace EU5
{
struct VanillaHolySite
{
	std::string key;
	std::string location;
	std::string type;
	int importance = 1;
	std::vector<std::string> religions;
	bool hasGod = false; // a god or an avatar
	VanillaBlock block;
};

class HolySiteLoader: commonItems::parser
{
  public:
	void loadHolySites(const commonItems::ModFilesystem& modFS);
	void loadHolySites(std::istream& theStream, const std::string& fileName);

	[[nodiscard]] const auto& getHolySites() const { return holySites; } // file name -> its holy sites, in order

	[[nodiscard]] static std::vector<std::string> parseReligions(const std::string& raw); // "= { catholic bosnian_church }"

  private:
	void registerKeys(const std::string& fileName);

	std::map<std::string, std::vector<VanillaHolySite>> holySites;
};
} // namespace EU5

#endif // EU5_HOLY_SITE_LOADER_H
