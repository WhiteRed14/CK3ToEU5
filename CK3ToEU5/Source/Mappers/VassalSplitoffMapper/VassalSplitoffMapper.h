#ifndef VASSAL_SPLITOFF_MAPPER_H
#define VASSAL_SPLITOFF_MAPPER_H
#include "Parser.h"
#include <filesystem>

// configurables/vassal_splitoff.txt: sensitivity = 100. Higher sensitivity splits off smaller vassals (split_vassals = 1).
// count_min_counties = 2 (fork, split_vassals = 6): how many counties a count must hold under his liege to become a subject.
namespace mappers
{
class VassalSplitoffMapper: commonItems::parser
{
  public:
	VassalSplitoffMapper() = default;
	void loadMappingRules(const std::filesystem::path& filePath);
	void loadMappingRules(std::istream& theStream);

	[[nodiscard]] double getFactor() const; // multiplies the land share a vassal needs to go its own way.
	[[nodiscard]] int getCountMinCounties() const; // at least 1; 2 if the file doesn't say.

  private:
	void registerKeys();

	int sensitivity = 100;
	int countMinCounties = 2;
};
} // namespace mappers

#endif // VASSAL_SPLITOFF_MAPPER_H
