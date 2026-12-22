#ifndef EU5_LOCATION_H
#define EU5_LOCATION_H
#include <optional>
#include <string>
#include <vector>

/* An EU5 location as we will set it up: who owns it, how big a place it is, who lives there and what's built.
 * Pop sizes are in thousands, as EU5 counts them (define_pop size = 18.9 is 18,900 people).
 */

namespace EU5
{
struct Pop
{
	std::string type; // nobles, clergy, burghers, peasants, laborers, soldiers, tribesmen, slaves
	double size = 0.0;
	std::string culture;
	std::string religion;
	bool operator==(const Pop& rhs) const = default;
};

struct Building
{
	std::string type;
	int level = 1;
	std::string tag; // fork (plan 2): a building country's (HSA, a clan); empty for the location's owner's
	bool operator==(const Building& rhs) const = default;
};

class Location
{
  public:
	Location() = default;
	explicit Location(std::string theName): name(std::move(theName)) {}

	[[nodiscard]] const auto& getName() const { return name; }
	[[nodiscard]] const auto& getOwner() const { return owner; }
	[[nodiscard]] const auto& getRank() const { return rank; }
	[[nodiscard]] const auto& getTownSetup() const { return townSetup; }
	[[nodiscard]] const auto& getPops() const { return pops; }
	[[nodiscard]] const auto& getBuildings() const { return buildings; }
	[[nodiscard]] const auto& getDevelopment() const { return development; }
	[[nodiscard]] const auto& getSourceProvinces() const { return sourceProvinces; }
	[[nodiscard]] const auto& getSourceCulture() const { return sourceCulture; }
	[[nodiscard]] double getPopulation() const;

	void setOwner(const std::string& theOwner) { owner = theOwner; }
	void setRank(const std::string& theRank) { rank = theRank; }
	void setTownSetup(const std::string& theSetup) { townSetup = theSetup; }
	void setPops(const std::vector<Pop>& thePops) { pops = thePops; }
	void addPop(const Pop& thePop) { pops.emplace_back(thePop); }
	void addBuilding(const Building& theBuilding) { buildings.emplace_back(theBuilding); }
	void setDevelopment(double theDevelopment) { development = theDevelopment; }
	void setSourceProvinces(const std::vector<long long>& theProvinces) { sourceProvinces = theProvinces; }
	void setSourceCulture(long long theCultureID) { sourceCulture = theCultureID; }

  private:
	std::string name;
	std::string owner; // tag, empty for nobody's
	std::string rank;	 // rural_settlement, town, city, megalopolis. Empty is rural_settlement.
	std::string townSetup;
	std::vector<Pop> pops;
	std::vector<Building> buildings;
	std::optional<double> development;
	std::vector<long long> sourceProvinces; // CK3 baronies this location came from
	std::optional<long long> sourceCulture; // The CK3 culture its pops took theirs from; none where they kept vanilla's.
};
} // namespace EU5

#endif // EU5_LOCATION_H
