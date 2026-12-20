#ifndef CK3_FAITH_H
#define CK3_FAITH_H
#include "Color.h"
#include "Parser.h"
#include <optional>
#include <set>
#include <vector>

/* faiths={ database={ 14={ faith_type=catholic religion=8 main_rite=0 tag="catholic" name="Catholicism" religious_head=6 ... } } }
 *
 * Since CK3 1.20 a faith is no longer what people follow. Characters and counties follow rites, and rites belong to faiths
 * (catholic holds roman_rite, insular_celtic, ...). The faith keeps what's common to all its rites: the religion it belongs to,
 * the religious head (a title ID), and whether it was ever reformed. Custom faiths and their names live here too.
 */

namespace CK3
{
class Religion;
class Rite;
class Title;
class Faith: commonItems::parser
{
  public:
	using commonItems::parser::foundScalar;
	Faith() = default;
	Faith(std::istream& theStream, long long theID, const commonItems::Color::Factory& colorFactory);

	[[nodiscard]] auto getID() const { return ID; }
	[[nodiscard]] const auto& getName() const { return tag; } // catholic
	[[nodiscard]] const auto& getTemplate() const { return faithTemplate; }
	[[nodiscard]] const auto& getCustomName() const { return customName; } // Catholicism - localized by the game, or typed by the player.
	[[nodiscard]] const auto& getCustomAdjective() const { return customAdjective; }
	[[nodiscard]] const auto& getAdherent() const { return adherent; }
	[[nodiscard]] const auto& getAdherentPlural() const { return adherentPlural; }
	[[nodiscard]] const auto& getDescription() const { return description; }
	[[nodiscard]] const auto& getIcon() const { return icon; }
	[[nodiscard]] const auto& getColor() const { return color; }
	[[nodiscard]] const auto& getDoctrines() const { return doctrines; } // tenets first, then doctrines, in save order.
	[[nodiscard]] const auto& getReligionID() const { return religionID; }
	[[nodiscard]] const auto& getMainRiteID() const { return mainRiteID; }
	[[nodiscard]] const auto& getReligiousHeadID() const { return religiousHeadID; } // a title.
	[[nodiscard]] auto isReformed() const { return reformed; }
	[[nodiscard]] const auto& getHolySiteIDs() const { return holySiteIDs; }			 // all it reveres, eminent ones too.
	[[nodiscard]] const auto& getEminentHolySiteIDs() const { return eminentHolySiteIDs; } // those whose blessings reach every follower.

	// linked data
	[[nodiscard]] const auto& getReligion() const { return religion; }
	[[nodiscard]] const auto& getMainRite() const { return mainRite; }
	[[nodiscard]] const auto& getReligiousHead() const { return religiousHead; }
	[[nodiscard]] const auto& getReligiousHeadName() const { return religiousHeadName; } // k_papal_state

	void setReligion(const std::shared_ptr<Religion>& theReligion) { religion = theReligion; }
	void setMainRite(const std::shared_ptr<Rite>& theRite) { mainRite = theRite; }
	void setReligiousHead(const std::shared_ptr<Title>& theTitle, const std::string& theName)
	{
		religiousHead = theTitle;
		religiousHeadName = theName;
	}

  private:
	void registerKeys(const commonItems::Color::Factory& colorFactory);

	long long ID = 0;
	std::string tag;
	std::string faithTemplate;
	std::string customName;
	std::string customAdjective;
	std::string adherent;
	std::string adherentPlural;
	std::string description;
	std::string icon;
	std::optional<commonItems::Color> color;
	std::vector<std::string> doctrines; // A vector to keep the order. Tenets come first, and they should go out first, always.
	std::optional<long long> religionID;
	std::optional<long long> mainRiteID;
	std::optional<long long> religiousHeadID;
	bool reformed = false;
	std::set<long long> holySiteIDs;
	std::set<long long> eminentHolySiteIDs;

	std::shared_ptr<Religion> religion;
	std::shared_ptr<Rite> mainRite;
	std::shared_ptr<Title> religiousHead;
	std::string religiousHeadName;
};
} // namespace CK3

#endif // CK3_FAITH_H
