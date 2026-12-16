#ifndef CK3_HOUSE_H
#define CK3_HOUSE_H
#include "Parser.h"
#include <map>
#include <optional>

/* dynasties={ dynasty_house={ 1={ name="dynn_Villeneuve" prefix="dynnp_de" dynasty=1 head_of_house=57471 coat_of_arms_id=3 } } }
 *
 * A cadet branch founded in game names the house it split from: parent_dynasty_house=1590. Cadets of history (house_piast_silesia)
 * name none.
 *
 * A house names itself in one of three ways:
 *   name="dynn_Orsini"			 - a localization key,
 *   key="house_hauteville"		 - a key into common/dynasty_houses, which then holds the name key,
 *   localized_name="Bobsons"	 - a name someone typed in, already text.
 * The prefix (dynnp_de -> "de ") is a localization key too. Both are localized before anyone reads a house's name.
 */

namespace CK3
{
class Dynasty;
class Character;
class CoatOfArms;
class House: commonItems::parser
{
  public:
	using commonItems::parser::foundScalar;
	House() = default;
	House(std::istream& theStream, long long theID);

	[[nodiscard]] auto getID() const { return ID; }
	[[nodiscard]] const auto& getKey() const { return key; }
	[[nodiscard]] const auto& getNameKey() const { return nameKey; }
	[[nodiscard]] const auto& getTypedName() const { return typedName; }
	[[nodiscard]] const auto& getPrefixKey() const { return prefixKey; }
	[[nodiscard]] const auto& getDynastyID() const { return dynastyID; }
	[[nodiscard]] const auto& getParentHouseID() const { return parentHouseID; }
	[[nodiscard]] const auto& getHeadID() const { return headID; }
	[[nodiscard]] const auto& getCoatID() const { return coatID; }

	// linked data
	[[nodiscard]] const auto& getDynasty() const { return dynasty; }
	[[nodiscard]] const auto& getHead() const { return head; }
	[[nodiscard]] const auto& getCoat() const { return coat; }
	[[nodiscard]] const auto& getLocalizedNames() const { return localizedNames; } // language -> "de Villeneuve"
	[[nodiscard]] std::string getLocalizedName(const std::string& language) const; // falls back to english, then to nothing.

	void setNameKey(const std::string& theKey) { nameKey = theKey; }
	void setPrefixKey(const std::string& theKey) { prefixKey = theKey; }
	void setDynasty(const std::shared_ptr<Dynasty>& theDynasty) { dynasty = theDynasty; }
	void setHead(const std::shared_ptr<Character>& theHead) { head = theHead; }
	void setCoat(const std::shared_ptr<CoatOfArms>& theCoat) { coat = theCoat; }
	void setLocalizedNames(const std::map<std::string, std::string>& theNames) { localizedNames = theNames; }
	void resetHeadID() { headID.reset(); }

  private:
	void registerKeys();

	long long ID = 0;
	std::string key;
	std::string nameKey;
	std::string typedName;
	std::string prefixKey;
	std::optional<long long> dynastyID;
	std::optional<long long> parentHouseID;
	std::optional<long long> headID;
	std::optional<long long> coatID;

	std::shared_ptr<Dynasty> dynasty;
	std::shared_ptr<Character> head;
	std::shared_ptr<CoatOfArms> coat;
	std::map<std::string, std::string> localizedNames;
};
} // namespace CK3

#endif // CK3_HOUSE_H
