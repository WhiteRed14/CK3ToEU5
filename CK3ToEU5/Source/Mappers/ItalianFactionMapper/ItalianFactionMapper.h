#ifndef ITALIAN_FACTION_MAPPER_H
#define ITALIAN_FACTION_MAPPER_H
#include "Parser.h"
#include <filesystem>
#include <map>
#include <set>
#include <string>

/* configurables/guelphs_ghibellines.txt (fork), read only with the launcher's guelphs_ghibellines = 4 ("From CK3 politics").
 *
 * threshold = 2
 * weights = { hre_member = 1 emperors_subject = 2 popes_ally = -2 ... }
 *
 * Each Italian country EU5 lets join a faction gets a score: the sum of the weights of the ties it has (DiplomacyManager::
 * surveyItaly finds them). Positive leans Ghibelline (the emperor's side), negative Guelph (the Pope's). A country whose score is at
 * least threshold away from zero joins that side; the others stay neutral. A tie the file doesn't weigh counts 0.
 */
namespace mappers
{
class ItalianFactionMapper: commonItems::parser
{
  public:
	ItalianFactionMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] int getThreshold() const { return threshold < 1 ? 1 : threshold; } // at least 1: a score of 0 is always neutral
	[[nodiscard]] int getWeight(const std::string& tie) const;
	[[nodiscard]] int score(const std::set<std::string>& ties) const; // the sum of their weights
	[[nodiscard]] const auto& getWeights() const { return weights; }

  private:
	void registerKeys();

	int threshold = 2;
	std::map<std::string, int> weights; // tie -> weight, Ghibelline positive
};
} // namespace mappers

#endif // ITALIAN_FACTION_MAPPER_H
