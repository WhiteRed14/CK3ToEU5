#ifndef CONFIGURATION_H
#define CONFIGURATION_H
#include "ConverterVersion.h"
#include "Parser.h"
#include <set>
#include <string>

class Configuration: commonItems::parser
{
  public:
	Configuration() = default;
	explicit Configuration(const commonItems::ConverterVersion& converterVersion);
	explicit Configuration(std::istream& theStream, const commonItems::ConverterVersion& converterVersion);

	enum class STARTDATE
	{
		EU = 1,	  // EU5's own start, 1337.4.1.
		CK = 2,	  // The date the CK3 save was made.
		Manual = 3 // Whatever start_date.txt says.
	};

	enum class DEJURE
	{
		Enabled = 1, // Countries claim their de jure land.
		Disabled = 2
	};

	enum class I_AM_HRE
	{
		HRE = 1,
		Byzantium = 2,
		Rome = 3,
		Custom = 4, // As i_am_hre.txt says.
		None = 5
	};

	// How far down the HRE is broken (TitleManager::shatterHRE). Counties and CountySubjects (fork) also break the duchies left
	// standing: the counties a duke's vassals hold under him go free, as members of the Empire (Counties) or as the duke's
	// subjects (CountySubjects, still members); the duke keeps his duchy and his own counties.
	enum class SHATTER_HRE_LEVEL
	{
		Duchy = 1,			 // Kingdoms broken, duchies and counties under the Empire are members (upstream default).
		Kingdom = 2,		 // Kingdoms stay whole.
		Counties = 3,		 // As Duchy, and every duchy's vassal counties go free.
		CountySubjects = 4 // As Duchy, and every duchy's vassal counties become the duke's subjects.
	};

	// Which countries besides the Empire's direct vassals become members of EU5's HRE. Only those vassals are flagged in CK3's
	// shattering (TitleManager::shatterHRE); vassals split off a member later, and crowns a member's ruler holds in personal union,
	// are left out unless a choice below brings them in. "Land of the Empire" is a county CK3's e_hre held de jure or de facto
	// when the save was made (CountyDetail::isDeJureHRE). CK3 tributaries never join: they are realms of their own.
	enum class HRESUBJECTS
	{
		Members = 1,	  // The Empire's direct vassals and the emperor only, as before.
		DeJure = 2,		  // Also vassals and personal-union crowns of members, at any depth, whose land is mostly the Empire's.
		AllSubjects = 3, // Also every vassal and personal-union crown of a member, at any depth, wherever its land is.
		DeJureHoles = 4  // DeJure, and any other country whose land is mostly the Empire's, in an EU5 area the Empire holds most of.
	};

	// Fork: who joins EU5's Guelph and Ghibelline factions (guelphs_io and ghibellines_io). Vanilla's go with the vanilla countries
	// CK3's Italy replaced, and EU5 can't found them again in game. Only countries EU5 lets join count: capital in italy_region,
	// Christian, not the HRE's emperor. The Pope's realm is always a Guelph (EU5 never lets PAP leave). DiplomacyManager::
	// importItalianFactions.
	enum class GUELPHS
	{
		None = 1,		 // Nobody: no factions, as before.
		VanillaLand = 2, // Each takes the faction of the vanilla 1337 countries whose locations it holds most of; neutral if neither.
		Empire = 3,		 // HRE members are Ghibellines, everyone else a Guelph.
		Politics = 4	 // A score from CK3 ties to the emperor and the Pope (configurables/guelphs_ghibellines.txt); neutral below it.
	};

	// Fork: whether the Guelph-Ghibelline struggle (the guelphs_and_ghibellines situation) is running on day one. Vanilla leaves it
	// commented out in its setup, and the situation starts at random in game.
	enum class GUELPHSSITUATION
	{
		Chance = 1, // As vanilla: 22_situations.txt is vanilla's.
		DayOne = 2	// Written active, with vanilla's (commented-out) starting values.
	};

	enum class SHATTER_EMPIRES
	{
		None = 1,
		All = 2,
		Custom = 3 // As shatter_empires.txt says.
	};

	// How far down other empires are broken (TitleManager::shatterEmpires): the same four depths as SHATTER_HRE_LEVEL.
	enum class SHATTER_LEVEL
	{
		Duchy = 1,			 // Kingdoms broken, duchies and counties under the empire go free (upstream default).
		Kingdom = 2,		 // Kingdoms stay whole.
		Counties = 3,		 // As Duchy, and every duchy's vassal counties go free.
		CountySubjects = 4 // As Duchy, and every duchy's vassal counties become the duke's subjects.
	};

	enum class CELESTIAL
	{
		Beijing = 1, // Without h_china, the Middle Kingdom goes to whoever holds Beijing,
		Nanjing = 2, // or Nanjing,
		Canton = 3,	 // or Canton,
		Destroy = 4, // or nobody at all.
		// Fork (plan 6): or the strongest, measured on the converted countries (DiplomacyManager::pickMandateHolder):
		CycleCore = 5,			// the independent country with the most locations in the CK3 dynastic cycle's core counties,
		MostLocations = 6,	// the independent country with its capital in EU5's China and the most locations,
		MostDevelopment = 7	// the same, by the sum of its locations' development.
	};

	// Fork (plan 6): who is in the Middle Kingdom besides its leader (DiplomacyManager::pickMiddleKingdomJoiners).
	enum class MIDDLEKINGDOM
	{
		Subjects = 1,			 // The emperor's own subjects only, as before.
		China = 2,				 // Also every independent country with its capital in EU5's north, south, east or west China.
		EU5Rules = 3,			 // Also every independent country EU5's can_join_trigger accepts (Asia, Chinese culture, Asian faiths).
		ChinaTributaries = 4 // As China, and those countries become the emperor's tributaries.
	};

	// Which CK3 vassals become EU5 subjects rather than part of their liege's country (the CK3::World constructor, after the personal
	// unions). The fork's choices 4-6 go through TitleManager::splitCountsAndUp, which also gathers all titles one person holds
	// under the same liege into one subject (DukesAndUp, as upstream, makes each title a subject of its own).
	enum class SPLITVASSALS
	{
		Mapper = 1,					// The big ones, by vassal_splitoff.txt.
		No = 2,						// None; every realm is one country.
		DukesAndUp = 3,			// Every duke and above directly under an independent ruler.
		CountsAndUp = 4,			// Every count and above directly under an independent ruler.
		CountsAndUpDeep = 5,		// As CountsAndUp, and so on down: a duke's counts become the duke's subjects, at any depth.
		CountsWithLand = 6		// As CountsAndUp, but a count only with count_min_counties counties (vassal_splitoff.txt).
	};

	enum class DEVELOPMENT
	{
		Import = 1, // CK3 holdings, buildings and county size say how developed a place is.
		Vanilla = 2 // EU5 says it.
	};

	// Fork (plan 10): the lay of the land's terms in EU5's development formula (vegetation, climate, topography, coast, rivers,
	// lake shores). Values in configurables/dev_terrain.txt. Read only with development = Import.
	enum class TERRAINDEV
	{
		Vanilla = 1,		 // Vanilla's terms, as before.
		Everywhere = 2,	 // Ours replace vanilla's in the global formula: the whole world, CK3's map or not. No lake shores.
		ConvertedOnly = 3 // Ours for converted locations only, folded into each one's own term; rivers and lake shores from the map.
	};

	// Fork (plan 10): evening out CK3's patchwork development. Values in configurables/dev_balance.txt.
	enum class DEVBALANCE
	{
		AsNow = 1,				// Each location keeps CK3's weighed value.
		Smooth = 2,				// Blended with its EU5 province's mean (own_share); province totals kept.
		VanillaBased = 3,		// Vanilla's value, moved by part of CK3's deviation from the EU5 area's mean (deviation_factor).
		SmoothFloorCap = 4,	// Smooth, then at least floor x vanilla's, then capped, the excess shared out within the area.
		VanillaBasedCap = 5	// VanillaBased, then capped the same way.
	};

	// Fork (plan 10): which development the town ranks, holy cities and the Mandate (celestial_emperor 7) look at.
	enum class DEVTHRESHOLDS
	{
		Weighed = 1, // CK3's weighed value (with development_inputs), as before: balancing and terrain don't move them.
		Written = 2	 // The location's own development as the converter writes it: balanced, with terrain choice 3's difference.
	};

	// Fork (plan 1): the converted locations' population sizes (EU5::PopulationBalance, configurables/population_weights.txt).
	// Weights: CK3 development x rank x terrain x water, as population_factors ticks them.
	enum class POPULATION
	{
		Vanilla = 1,		// Vanilla's 1337 sizes, as before; only culture and faith change.
		AreaShares = 2,	// Each EU5 area keeps vanilla's total; people move toward the heavier locations.
		RegionShares = 3, // The same per EU5 region: people also move between areas.
		Rescale = 4,		// Vanilla's size x the weight against its region's mean, clamped. Totals change.
		Model = 5			// The converted land's total shared out by weight alone.
	};

	// Fork (plan 1): pop types of a converted location whose rank differs from vanilla's (LocationManager::mixPopTypes).
	enum class POPTYPES
	{
		Keep = 1,				  // Vanilla's types, as before.
		RankMixWithSizes = 2, // The rank's mix, only when population isn't Vanilla.
		RankMix = 3			  // The rank's mix, always.
	};

	// Fork (plan 5): which locations become megalopolises, EU5's rank above city (LocationManager::pickMegalopolises). Vanilla has four:
	// Constantinople, Cairo, Dadu, Hangzhou. Only towns' and cities' ranks are handed out first (importTowns); this comes after.
	enum class MEGALOPOLIS
	{
		None = 1,			  // None, as before: vanilla's four become cities at most.
		VanillaCapitals = 2, // Vanilla's, where the conversion made them a city and an independent country's capital.
		VanillaAlways = 3,	  // Vanilla's four, whatever the conversion made of them and whoever holds them.
		MostDeveloped = 4,	  // As many as vanilla had in the converted land, for the most developed independent city capitals.
		Thresholds = 5,		  // Independent city capitals with enough development and land (configurables/megalopolis.txt).
		ImperialSeats = 6	  // The capital of every independent empire-rank country, if it is a city.
	};

	// Fork (plan 9): CK3's republics (mayors, merchant republics) and theocracies (bishops, prince-bishops) under a liege become countries of
	// their own (EU5World::splitRepublicsTheocracies, configurables/republics_theocracies.txt). Only the kinds, scope and ties below.
	enum class REPUBLICS
	{
		None = 1,			  // None, as before: they stay in their liege's country.
		CountsAndUp = 2,	  // Those who hold a county or more.
		LeadingBaronies = 3, // Those, and baronies held by mayors or bishops above the configurable's development and building thresholds.
		VanillaCount = 4	  // Those, and the best such baronies until the scope has as many republics and theocracies as vanilla's.
	};

	// Fork (plan 9): where republics and theocracies split off.
	enum class REPUBLICSCOPE
	{
		CK3HRE = 1,				// Inside CK3's Holy Roman Empire: their realm (or its overlord) is an HRE member or the emperor.
		VanillaHREItaly = 2, // On vanilla's 1337 HRE land or in italy_region, by their capital location.
		Europe = 3,				// On EU5's Europe continent.
		Everywhere = 4			// Anywhere.
	};

	// Fork (plan 9): what a split republic or theocracy is to its old liege.
	enum class REPUBLICTIES
	{
		HREMembers = 1,  // In CK3's HRE a free member of the Empire (free city, prince-bishopric); elsewhere its liege's subject.
		Subjects = 2,	  // Always its old liege's subject (a vassal); in the HRE it joins only through hre_subjects.
		Independent = 3 // Free: in CK3's HRE a member of the Empire, elsewhere fully independent.
	};

	// Fork (plan 8): converted land that becomes unowned, open to colonization as in EU5 (EU5World::uncolonize,
	// configurables/uncolonize.txt). Only realms of the governments uncolonize_governments allows.
	enum class UNCOLONIZE
	{
		None = 1,					 // None, as before: every location CK3's realms hold gets its owner.
		Outskirts = 2,				 // Locations below the development threshold outside the realm's capital area.
		WholeRealms = 3,			 // Small realms with little development lose all their land; their rulers aren't converted.
		OutskirtsAndRealms = 4, // Both.
		VanillaEmpty = 5			 // Locations vanilla's 1337 setup leaves unowned.
	};

	// Fork (plan 8): whose land uncolonize takes.
	enum class UNCOLONIZEGOVERNMENTS
	{
		TribesAndHordes = 1, // Realms of the configurable's governments (EU5 tribes and steppe hordes).
		AnyForVanillaEmpty = 2 // The same for choices 2-4; with choice 5 any realm's land vanilla leaves unowned.
	};

	// Fork (plan 8): who the people of uncolonized land belong to.
	enum class UNCOLONIZEPOPS
	{
		PopCountries = 1, // A landless pop country per culture and region (type = pop, add_pops_from_locations), as vanilla's natives.
		Unowned = 2		 // Nobody: the pops stay in their locations with no country of their own.
	};

	// Fork (plan 2): vanilla's banks and the Hanseatic League, building countries that own buildings in others' towns instead of land
	// (EU5World::convertBuildingCountries, configurables/building_countries.txt). Upstream drops them when CK3 takes their capital.
	enum class BANKSHANSA
	{
		None = 1,	 // As before: dropped (written as not present).
		Vanilla = 2, // Kept with vanilla's rulers and buildings, at the sites banks_hansa_sites allows.
		FromCK3 = 3	 // Kept, with their buildings in the conversion's most developed fitting towns and cities.
	};

	// Fork (plan 2): where a kept bank or Hansa building stands (banks_hansa = 2).
	enum class BANKSHANSASITES
	{
		AllVanilla = 1,  // At every vanilla site, whatever the conversion made of the place.
		TownsOnly = 2,	  // Only at vanilla sites that are still towns or cities (the default: vanilla drops its kontors in villages).
		NearestTown = 3 // A site that isn't a town moves to the most developed town of its area without such a building.
	};

	// Fork (plan 2): Japanese clans, building countries owning yakata, shoen and yamashiro in Japan's locations.
	enum class JAPANESECLANS
	{
		None = 1,	 // As before: dropped.
		Vanilla = 2, // Vanilla's clans and imperial courts kept, with their buildings, in the shogunate and shinto organizations.
		FromCK3 = 3	 // CK3's vassals of Japanese governments become clans with buildings in their own lands.
	};

	// Which locations become EU5's towns and cities. EU5's own count of them in the converted land is the cap in every case, and a
	// realm's capital is at least a town.
	enum class TOWNRANKS
	{
		Rules = 1,							  // location_rank_map.txt says who may be one; then capitals, wanted rank, prosperity, buildings.
		RulesByDevelopment = 2,			  // location_rank_map.txt says who may be one; the most developed go first.
		RulesByDevelopmentBigCastles = 3, // The same, and location_rank_map_big_castles.txt lets the biggest castles be cities.
		Development = 4					  // Anyone may be one: the most developed are the cities, the next the towns.
	};

	enum class DISCOVEREDBY
	{
		Vanilla = 1, // What vanilla knew, inherited by whoever took the capital.
		Dynamic = 2, // Everyone in CK3's scope knows all of it.
		// Fork (plan 7). Each of these is Vanilla plus more, for converted countries; DiscoveryManager.h says what exactly.
		Connected = 3,			  // Plus the lands of everyone it deals with: overlord, subjects, allies, wars, HRE/Middle Kingdom, family.
		ConnectedLeaders = 4,  // The same ties, but in a group only the leader learns all members' lands.
		Range = 5,				  // Plus every area within N steps of its own, N by rank (configurables/discovery_range.txt).
		ConnectedRange = 6	  // Connected and Range together.
	};

	enum class TRIBALCONFEDERATIONS
	{
		Keep = 1, // Their tribes form an EU5 tribal confederation.
		Leave = 2 // Their members go their own ways.
	};

	enum class CULTURES
	{
		OneToOne = 1, // culture_map.txt: a CK3 culture is the same EU5 culture everywhere.
		Regional = 2, // culture_map_regional.txt: split by area as EU5's 1337 setup has it.
		Vanilla = 3	  // Pops keep vanilla's cultures and religions.
	};

	// Whose culture is a country's primary culture.
	enum class COUNTRYCULTURE
	{
		Ruler = 1,			 // The ruler's.
		Land = 2,			 // That of most of the country's people.
		RulerIfQuarter = 3 // The ruler's if at least a quarter of the country's people share it; otherwise most people's.
	};

	// Whose faith is a country's religion.
	enum class COUNTRYRELIGION
	{
		Ruler = 1,			 // The ruler's.
		Land = 2,			 // That of most of the country's people.
		RulerIfQuarter = 3 // The ruler's if at least a quarter of the country's people share it; otherwise most people's.
	};

	// What becomes of CK3's holy sites. configurables/holy_sites.txt says how they are converted.
	enum class HOLYSITES
	{
		Off = 1,		// EU5 keeps its own, and CK3's are left behind.
		Add = 2,		// EU5 keeps its own, and CK3's are added where EU5 has none for that religion in that location.
		Replace = 3 // CK3's replace EU5's for every religion CK3 gives holy sites to. Others keep theirs.
	};

	// Which converted holy sites also become "city" holy sites of their religions, as Varanasi is both a temple and a holy city.
	// Only with HOLYSITES on. The thresholds are in configurables/holy_sites.txt.
	enum class HOLYSITECITIES
	{
		None = 1,
		Eminent = 2,				 // Eminent holy sites in a converted city with enough development.
		EminentAndDeveloped = 3 // Those, and ordinary ones in a converted city with a lot of development.
	};

	// Which CK3 buildings make lesser holy sites (importance 1-2, as EU5's own cathedrals) of their county's faith. Only with
	// HOLYSITES on. Which buildings, how important and for which religions: configurables/holy_sites.txt.
	enum class HOLYSITEBUILDINGS
	{
		None = 1,
		Great = 2,		  // Grand cathedrals and the famous religious buildings: Notre-Dame, the Friday Mosque, Angkor Wat.
		AllTemples = 3 // Those, and every temple holding built up to the top.
	};

	struct ConfigBlock
	{
		STARTDATE startDate = STARTDATE::EU;
		DEJURE dejure = DEJURE::Enabled;
		I_AM_HRE iAmHRE = I_AM_HRE::HRE;
		SHATTER_HRE_LEVEL shatterHRELevel = SHATTER_HRE_LEVEL::Duchy;
		HRESUBJECTS hreSubjects = HRESUBJECTS::Members;
		GUELPHS guelphs = GUELPHS::None;
		GUELPHSSITUATION guelphsSituation = GUELPHSSITUATION::Chance;
		SHATTER_EMPIRES shatterEmpires = SHATTER_EMPIRES::None;
		SHATTER_LEVEL shatterLevel = SHATTER_LEVEL::Duchy;
		CELESTIAL celestial = CELESTIAL::Beijing;
		MIDDLEKINGDOM middleKingdom = MIDDLEKINGDOM::Subjects;
		SPLITVASSALS splitVassals = SPLITVASSALS::Mapper;
		DEVELOPMENT development = DEVELOPMENT::Import;
		TOWNRANKS townRanks = TOWNRANKS::Rules;
		MEGALOPOLIS megalopolises = MEGALOPOLIS::None;
		POPULATION population = POPULATION::Vanilla;
		POPTYPES popTypes = POPTYPES::Keep;
		// Fork (plan 9): republics_theocracies, its scope and ties, and two sets of tick boxes. The boxes default to all ticked, as the
		// launcher ticks them; they are read only when republics_theocracies isn't 1 (baronies_limits only with 3 and 4).
		UNCOLONIZE uncolonize = UNCOLONIZE::None; // fork (plan 8)
		UNCOLONIZEGOVERNMENTS uncolonizeGovernments = UNCOLONIZEGOVERNMENTS::TribesAndHordes;
		UNCOLONIZEPOPS uncolonizePops = UNCOLONIZEPOPS::PopCountries;
		BANKSHANSA banksHansa = BANKSHANSA::None; // fork (plan 2)
		BANKSHANSASITES banksHansaSites = BANKSHANSASITES::TownsOnly; // vanilla comments out its own kontors in villages
		JAPANESECLANS japaneseClans = JAPANESECLANS::None;
		REPUBLICS republicsTheocracies = REPUBLICS::None;
		REPUBLICSCOPE republicsScope = REPUBLICSCOPE::CK3HRE;
		REPUBLICTIES republicsTies = REPUBLICTIES::HREMembers;
		std::set<std::string> republicsKinds = {"republics", "theocracies"};		 // republics_theocracies_kinds
		std::set<std::string> republicBaronyLimits = {"per_liege", "own_location"}; // republic_baronies_limits
		// Fork (plan 1), population_factors: ticked boxes, any of "development", "rank", "terrain", "water". All four unless the
		// key says otherwise, as the launcher ticks them; read only by population 2-5.
		std::set<std::string> populationFactors = {"development", "rank", "terrain", "water"};
		TERRAINDEV terrainDevelopment = TERRAINDEV::Vanilla;
		DEVBALANCE developmentBalance = DEVBALANCE::AsNow;
		DEVTHRESHOLDS developmentThresholds = DEVTHRESHOLDS::Weighed;
		// Fork (plan 10), development_inputs: a set of ticked boxes, any of "size", "empty_baronies", "buildings". Each changes one input
		// of the weighed development (DevWeightsMapper, configurables/dev_weights.txt). None: today's formula.
		std::set<std::string> developmentInputs;
		DISCOVEREDBY discoveredBy = DISCOVEREDBY::Vanilla;
		TRIBALCONFEDERATIONS tribalConfederations = TRIBALCONFEDERATIONS::Keep;
		CULTURES cultures = CULTURES::OneToOne;
		COUNTRYCULTURE countryCulture = COUNTRYCULTURE::Ruler;
		COUNTRYRELIGION countryReligion = COUNTRYRELIGION::Ruler;
		HOLYSITES holySites = HOLYSITES::Off;
		HOLYSITECITIES holySiteCities = HOLYSITECITIES::Eminent;
		HOLYSITEBUILDINGS holySiteBuildings = HOLYSITEBUILDINGS::Great;
	} configBlock;

	void setOutputName(const std::filesystem::path& name) { outputName = name; }

	[[nodiscard]] const auto& getSaveGamePath() const { return SaveGamePath; }
	[[nodiscard]] const auto& getCK3Path() const { return CK3Path; }
	[[nodiscard]] const auto& getCK3DocPath() const { return CK3DocPath; }
	[[nodiscard]] const auto& getEU5Path() const { return EU5Path; }
	[[nodiscard]] const auto& getEU5DocPath() const { return EU5DocPath; }
	[[nodiscard]] const auto& getOutputName() const { return outputName; }
	[[nodiscard]] const auto& getCK3Version() const { return CK3Version; }
	[[nodiscard]] const auto& getEU5Version() const { return EU5Version; }

  private:
	void registerKeys();
	void verifyCK3Path();
	void verifyEU5Path();
	void setOutputName();
	void verifyCK3Version(const commonItems::ConverterVersion& converterVersion);
	void verifyEU5Version(const commonItems::ConverterVersion& converterVersion);
	[[nodiscard]] bool predatesEU5Executable(const std::filesystem::path& file) const;

	// options from configuration.txt
	std::filesystem::path SaveGamePath;
	std::filesystem::path CK3Path;
	std::filesystem::path CK3DocPath;
	std::filesystem::path EU5Path;
	std::filesystem::path EU5DocPath;
	std::filesystem::path outputName;
	std::optional<GameVersion> CK3Version;
	std::optional<GameVersion> EU5Version;
};

#endif // CONFIGURATION_H
