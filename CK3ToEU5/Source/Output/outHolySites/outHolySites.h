#ifndef OUT_HOLY_SITES_H
#define OUT_HOLY_SITES_H
#include "HolySiteLoader/HolySiteLoader.h"
#include "HolySiteManager/HolySiteManager.h"
#include <filesystem>
#include <map>
#include <ostream>
#include <vector>

/* in_game/common/holy_sites: ours in ck3toeu5_holy_sites.txt, next to EU5's. With Replace, also those of EU5's files that lose
 * religions to ours, under their own names, so that they stand in for EU5's.
 */

namespace OUT
{
void outHolySite(std::ostream& output, const EU5::HolySite& holySite);

void exportHolySites(const std::filesystem::path& outputName,
	 const std::vector<EU5::HolySite>& holySites,
	 const std::map<std::string, std::vector<EU5::VanillaHolySite>>& changedVanillaFiles);
} // namespace OUT

#endif // OUT_HOLY_SITES_H
