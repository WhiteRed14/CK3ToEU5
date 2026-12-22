#ifndef CK3_WORLD_H
#define CK3_WORLD_H
#include "ArtifactManager/ArtifactManager.h"
#include "CK3LocalizationLoader/CK3LocalizationLoader.h"
#include "CK3NamedColorLoader/CK3NamedColorLoader.h"
#include "CK3TraitLoader/CK3TraitLoader.h"
#include "CharacterManager/CK3CharacterManager.h"
#include "CoatOfArmsManager/CK3CoatOfArmsManager.h"
#include "ConfederationManager/ConfederationManager.h"
#include "Configuration.h"
#include "ConverterVersion.h"
#include "CountyManager/CountyManager.h"
#include "CultureManager/CK3CultureManager.h"
#include "Date.h"
#include "DynastyManager/CK3DynastyManager.h"
#include "GameVersion.h"
#include "HouseNameLoader/HouseNameLoader.h"
#include "LandedTitlesLoader/LandedTitlesLoader.h"
#include "MilitaryManager/MilitaryManager.h"
#include "ModLoader/ModFilesystem.h"
#include "ModLoader/ModLoader.h"
#include "NameListLoader/NameListLoader.h"
#include "Parser.h"
#include "ProvinceManager/CK3ProvinceManager.h"
#include "ReligionManager/CK3ReligionManager.h"
#include "TitleManager/TitleManager.h"
#include "SituationManager/SituationManager.h"
#include "VariableManager/CK3VariableManager.h"

/* The CK3 side. Reads the save and CK3's own files (with the save's mods), weaves everything together, and then shapes the
 * realms the way the configuration asks: HRE and empires shattered or not, big vassals split off or not. What comes out is a set
 * of independent titles, each with all the counties it holds, and everything one may want to know about them.
 */

namespace CK3
{
class World: commonItems::parser
{
  public:
	World(const std::shared_ptr<Configuration>& theConfiguration, const commonItems::ConverterVersion& converterVersion);

	[[nodiscard]] const auto& getConversionDate() const { return conversionDate; } // the save's date.
	[[nodiscard]] const auto& getBookmarkDate() const { return bookmarkDate; }
	[[nodiscard]] const auto& getCK3Version() const { return CK3Version; }
	[[nodiscard]] const auto& getMods() const { return mods; }
	[[nodiscard]] const auto& getModFS() const { return modFS; }
	[[nodiscard]] const auto& getPlayerID() const { return playerID; }
	[[nodiscard]] const auto& getPlayerTitle() const { return playerTitle; }
	[[nodiscard]] auto doesIslamExist() const { return islamExists; }

	[[nodiscard]] const auto& getIndependentTitles() const { return titleManager.getIndependentTitles(); } // name -> title
	[[nodiscard]] const auto& getHRETitle() const { return titleManager.getHRETitle(); }						 // nullptr if none.
	[[nodiscard]] const auto& getCelestialTitle() const { return titleManager.getCelestialTitle(); }		 // nullptr if none.

	[[nodiscard]] const auto& getTitleManager() const { return titleManager; }
	[[nodiscard]] const auto& getCharacterManager() const { return characterManager; }
	[[nodiscard]] const auto& getDynastyManager() const { return dynastyManager; }
	[[nodiscard]] const auto& getCultureManager() const { return cultureManager; }
	[[nodiscard]] const auto& getReligionManager() const { return religionManager; }
	[[nodiscard]] const auto& getProvinceManager() const { return provinceManager; }
	[[nodiscard]] const auto& getCountyManager() const { return countyManager; }
	[[nodiscard]] const auto& getCoatOfArmsManager() const { return coatOfArmsManager; }
	[[nodiscard]] const auto& getConfederationManager() const { return confederationManager; }
	[[nodiscard]] const auto& getVariableManager() const { return variableManager; }
	[[nodiscard]] const auto& getSituationManager() const { return situationManager; } // fork: the dynastic cycle's core
	[[nodiscard]] const auto& getMilitaryManager() const { return militaryManager; }
	[[nodiscard]] const auto& getArtifactManager() const { return artifactManager; }

	[[nodiscard]] const auto& getLocalizationLoader() const { return localizationLoader; }
	[[nodiscard]] const auto& getLandedTitlesLoader() const { return landedTitlesLoader; }
	[[nodiscard]] const auto& getNamedColorLoader() const { return namedColorLoader; }
	[[nodiscard]] const auto& getTraitLoader() const { return traitLoader; }
	[[nodiscard]] const auto& getHouseNameLoader() const { return houseNameLoader; }
	[[nodiscard]] const auto& getNameListLoader() const { return nameListLoader; }

  private:
	struct saveData
	{
		bool parsedMeta = false;
		std::string metadata;
		std::string gamestate;
	} saveGame;

	void registerMetaKeys(const std::shared_ptr<Configuration>& theConfiguration, const commonItems::ConverterVersion& converterVersion);
	void registerKeys();
	static void verifySave(const std::filesystem::path& saveGamePath);
	void processSave(const std::filesystem::path& saveGamePath);
	void loadCK3Files(const Configuration& theConfiguration);
	void crosslinkDatabases();
	void checkForIslam();
	[[nodiscard]] std::optional<std::string> getHRETitleName(const Configuration& theConfiguration) const;

	parser metaPreParser;
	parser metaParser;

	date conversionDate;
	date bookmarkDate;
	std::optional<GameVersion> CK3Version;
	Mods mods;
	commonItems::ModFilesystem modFS;
	std::optional<long long> playerID;
	std::optional<std::string> playerTitle;
	std::vector<std::string> traitsLookup;
	bool islamExists = false;

	NamedColorLoader namedColorLoader;
	LandedTitlesLoader landedTitlesLoader;
	TraitLoader traitLoader;
	HouseNameLoader houseNameLoader;
	NameListLoader nameListLoader;
	LocalizationLoader localizationLoader;

	TitleManager titleManager;
	CharacterManager characterManager;
	DynastyManager dynastyManager;
	CultureManager cultureManager;
	ReligionManager religionManager;
	ProvinceManager provinceManager;
	CountyManager countyManager;
	CoatOfArmsManager coatOfArmsManager;
	ConfederationManager confederationManager;
	VariableManager variableManager;
	SituationManager situationManager; // fork (plan 6)
	MilitaryManager militaryManager;
	ArtifactManager artifactManager;
};
} // namespace CK3

#endif // CK3_WORLD_H
