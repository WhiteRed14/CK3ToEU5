#ifndef OUT_COUNTRIES_H
#define OUT_COUNTRIES_H
#include "CountryManager/EU5Country.h"
#include "CountrySetupLoader/CountrySetup.h"
#include "VanillaSetupLoader/VanillaCountry.h"
#include <filesystem>
#include <map>
#include <memory>
#include <ostream>

namespace OUT
{
// 10_countries.txt: who owns what, who rules, which templates set the rest.
void outCountrySetup(std::ostream& output, const EU5::Country& country);
// Countries CK3 took all the land of are still tags EU5 knows; they get vanilla's not-present treatment, or EU5 complains every day.
// Fork (plan 8, uncolonize_pops = 1): a pop country, type = pop with add_pops_from_locations, a template, its known areas and a tribal
// government with a random ruler, as vanilla writes its own (TAV).
void outPopCountrySetup(std::ostream& output, const EU5::Country& country);
// Fork (plan 2, japanese_clans = 3): a Japanese clan made from CK3, type = building with its capital, the japanese_clan template and
// reform, its ruler and rank, as vanilla writes its own (KOU).
void outBuildingCountrySetup(std::ostream& output, const EU5::Country& country);
void outCountriesSetup(std::ostream& output,
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& countries,
	 const std::string& currentAge,
	 const std::map<std::string, EU5::VanillaCountry>& absentCountries = {},
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& popCountries = {},
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& buildingCountries = {});

// in_game/setup/countries: color, culture and religion of every tag we convert into.
void outCountryDefinition(std::ostream& output, const EU5::Country& country);
// A vanilla country CK3 took all the land of is history now: is_historic, as EU5 asks of a country that doesn't exist at start.
void outHistoricDefinition(std::ostream& output, const std::string& tag, const EU5::CountrySetup& definition);

void exportCountries(const std::filesystem::path& outputName,
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& countries,
	 const std::string& currentAge,
	 const std::map<std::string, EU5::VanillaCountry>& absentCountries,
	 const std::map<std::string, EU5::CountrySetup>& countryDefinitions,
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& popCountries = {},
	 const std::map<std::string, std::shared_ptr<EU5::Country>>& buildingCountries = {});
} // namespace OUT

#endif // OUT_COUNTRIES_H
