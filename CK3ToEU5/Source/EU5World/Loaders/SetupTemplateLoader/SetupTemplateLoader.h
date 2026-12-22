#ifndef EU5_SETUP_TEMPLATE_LOADER_H
#define EU5_SETUP_TEMPLATE_LOADER_H
#include "ModLoader/ModFilesystem.h"
#include "Parser.h"
#include <map>
#include <optional>
#include <string>

/* The vanilla setup templates our countries include, from main_menu/setup/templates, one per file:
 * government = { centralization_vs_decentralization = 40 ... laws = { marriage_law = monogamous_marriage heir_religion_law = heir_same_religion ... } }
 * We only want to know what a template already says, so that what we write after the include moves from there and stays legal.
 */

namespace EU5
{
struct SetupTemplate
{
	std::optional<int> centralization;		  // centralization_vs_decentralization, -100 (centralized) to 100
	std::map<std::string, std::string> laws; // law -> policy
	// Fork (plan 9): government = { type = republic }, the government type a country including the template gets unless it names
	// its own. republics_theocracies = 4 counts vanilla's republics and theocracies with it.
	std::optional<std::string> governmentType;

	[[nodiscard]] std::optional<std::string> getLaw(const std::string& law) const;
};

class SetupTemplateLoader: commonItems::parser
{
  public:
	void loadSetupTemplates(const commonItems::ModFilesystem& modFS);
	void loadSetupTemplate(const std::string& name, std::istream& theStream);

	[[nodiscard]] const auto& getSetupTemplates() const { return setupTemplates; }
	[[nodiscard]] std::optional<SetupTemplate> getSetupTemplate(const std::string& name) const;

  private:
	void registerKeys();
	void clearAllRegisteredKeywords();

	parser governmentParser;

	std::map<std::string, SetupTemplate> setupTemplates;
	SetupTemplate currentTemplate;
};
} // namespace EU5

#endif // EU5_SETUP_TEMPLATE_LOADER_H
