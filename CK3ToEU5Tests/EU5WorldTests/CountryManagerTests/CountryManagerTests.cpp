#include "CharacterManager/CK3Character.h"
#include "Color.h"
#include "CountryManager/CountryManager.h"
#include "CultureManager/CK3Culture.h"
#include "DynastyManager/CK3Dynasty.h"
#include "DynastyManager/CK3House.h"
#include "LandedTitlesLoader/LandedTitle.h"
#include "LocationManager/LocationManager.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Rite.h"
#include "TitleManager/Title.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(EU5World_CountryManagerTests, capitalStaysWhereTheRealmWantedIt)
{
	EXPECT_EQ("paris", EU5::CountryManager::pickCapital("paris", {"orleans", "paris"}));
}

TEST(EU5World_CountryManagerTests, aLostCapitalMovesToWhatTheRealmOwns)
{
	EXPECT_EQ("orleans", EU5::CountryManager::pickCapital("paris", {"orleans", "tours"}));
	EXPECT_EQ("orleans", EU5::CountryManager::pickCapital("", {"orleans", "tours"}));
}

TEST(EU5World_CountryManagerTests, noLandNoCapital)
{
	EXPECT_TRUE(EU5::CountryManager::pickCapital("paris", {}).empty());
}

TEST(EU5World_CountryManagerTests, genderLawDecidesTheHeirSelection)
{
	std::stringstream input;
	input << "link = { eu5 = salic_law ck3 = single_heir_succession_law gender = male_only_law }\n";
	input << "link = { eu5 = cognatic_primogeniture ck3 = single_heir_succession_law }\n";
	input << "link = { eu5 = partition_inheritance ck3 = partition_succession_law }\n";
	mappers::SuccessionMapper mapper;
	mapper.loadMappingRules(input);

	EXPECT_EQ("salic_law", EU5::CountryManager::pickHeirSelection({"male_only_law", "single_heir_succession_law", "crown_authority_2"}, mapper));
	EXPECT_EQ("cognatic_primogeniture", EU5::CountryManager::pickHeirSelection({"equal_law", "single_heir_succession_law"}, mapper));
	EXPECT_EQ("partition_inheritance", EU5::CountryManager::pickHeirSelection({"male_preference_law", "partition_succession_law"}, mapper));
	EXPECT_FALSE(EU5::CountryManager::pickHeirSelection({"crown_authority_2"}, mapper));
}

namespace
{
EU5::RegionManager prepareIberia()
{
	EU5::RegionManager regionManager;
	std::stringstream input;
	input << "europe = { western_europe = { iberia_region = { castille_area = { toledo_province = { toledo madrid } } ";
	input << "portugal_area = { lisboa_province = { lisboa } } } } }\n";
	regionManager.loadRegions(input);
	return regionManager;
}

EU5::DefaultMapParser preparePorts()
{
	EU5::DefaultMapParser parser;
	std::stringstream input;
	input << "LandProvince;SeaZone;x;y;\n";
	input << "lisboa;tagus_estuary;1;2;x\n";
	parser.loadPorts(input);
	return parser;
}

EU5::Country prepareKingdom(const std::set<std::string>& locations, const std::string& capital, const std::string& religion)
{
	EU5::Country country("CAS");
	country.setLocations(locations);
	country.getDetails().governmentType = "monarchy";
	country.getDetails().capital = capital;
	country.getDetails().religion = religion;
	return country;
}
} // namespace

TEST(EU5World_CountryManagerTests, theTemplateProfileTellsGovernmentReligionWhereaboutsAndCoast)
{
	const auto country = prepareKingdom({"toledo", "lisboa"}, "toledo", "catholic");

	const auto& profile = EU5::CountryManager::getTemplateProfile(country, {{"catholic", "christian"}}, prepareIberia(), preparePorts());

	EXPECT_EQ("monarchy", profile.government);
	EXPECT_EQ("catholic", profile.religion);
	EXPECT_EQ("christian", profile.religionGroup);
	EXPECT_THAT(profile.geography, testing::UnorderedElementsAre("toledo", "toledo_province", "castille_area", "iberia_region", "western_europe", "europe"));
	EXPECT_TRUE(profile.coastal); // Lisboa has a port, though the capital doesn't.
}

TEST(EU5World_CountryManagerTests, aRealmWithoutPortsIsLandlockedAndAnUnknownReligionHasNoGroup)
{
	const auto country = prepareKingdom({"toledo", "madrid"}, "toledo", "ck3_mystery_faith");

	const auto& profile = EU5::CountryManager::getTemplateProfile(country, {{"catholic", "christian"}}, prepareIberia(), preparePorts());

	EXPECT_FALSE(profile.coastal);
	EXPECT_TRUE(profile.religionGroup.empty());
}

TEST(EU5World_CountryManagerTests, aCatholicKingdomInIberiaTakesTheIberianTemplateForItsCoast)
{
	std::stringstream rules;
	rules << "link = { template = iberian_monarchy religion = catholic geography = iberia_region coastal = yes }\n";
	rules << "link = { template = iberian_monarchy_no_coast religion = catholic geography = iberia_region }\n";
	mappers::CountryTemplateMapper templateMapper;
	templateMapper.loadMappingRules(rules);
	const std::map<std::string, std::string> religionGroups{{"catholic", "christian"}};
	const auto regions = prepareIberia();
	const auto ports = preparePorts();

	const auto portugal = prepareKingdom({"lisboa"}, "lisboa", "catholic");
	const auto castile = prepareKingdom({"toledo", "madrid"}, "toledo", "catholic");

	EXPECT_EQ("iberian_monarchy", templateMapper.getTemplate(EU5::CountryManager::getTemplateProfile(portugal, religionGroups, regions, ports)));
	EXPECT_EQ("iberian_monarchy_no_coast", templateMapper.getTemplate(EU5::CountryManager::getTemplateProfile(castile, religionGroups, regions, ports)));
}

TEST(EU5World_CountryManagerTests, aCountryFollowsTheSchoolOfItsCapitalOrOfMostOfItsFaith)
{
	// Vanilla's Granada is Maliki in Granada; Ottoman land is Hanafi, more of it than Granada's; Delhi is Hindu.
	const std::map<std::string, std::pair<std::string, std::string>> vanillaSchools{{"granada", {"sunni", "maliki_school"}},
		 {"bursa", {"sunni", "hanafi_school"}},
		 {"iznik", {"sunni", "hanafi_school"}},
		 {"delhi", {"hindu", "yoga_school"}}};

	EXPECT_EQ("maliki_school", EU5::CountryManager::pickReligiousSchool("sunni", "granada", vanillaSchools));
	EXPECT_EQ("hanafi_school", EU5::CountryManager::pickReligiousSchool("sunni", "toledo", vanillaSchools)); // nobody's there
	EXPECT_EQ("hanafi_school", EU5::CountryManager::pickReligiousSchool("sunni", "delhi", vanillaSchools));	// not a Sunni there
	EXPECT_FALSE(EU5::CountryManager::pickReligiousSchool("catholic", "granada", vanillaSchools));
}

TEST(EU5World_CountryManagerTests, onlyANotableTreasuryIsKeptScaledToVanillas)
{
	EXPECT_FALSE(EU5::CountryManager::pickStartingGold(0.0));
	EXPECT_FALSE(EU5::CountryManager::pickStartingGold(300.0));	 // 60: EU5's default is as good
	EXPECT_FALSE(EU5::CountryManager::pickStartingGold(-300.0)); // and so for small debts
	EXPECT_EQ(100, EU5::CountryManager::pickStartingGold(500.0));
	EXPECT_EQ(500, EU5::CountryManager::pickStartingGold(2512.0));	  // Venice
	EXPECT_EQ(-300, EU5::CountryManager::pickStartingGold(-1500.0)); // Byzantium
}

TEST(EU5World_CountryManagerTests, aTreasuryStaysWithinVanillasRange)
{
	EXPECT_EQ(2500, EU5::CountryManager::pickStartingGold(100000.0)); // Mansa Musa is the richest EU5 knows.
	EXPECT_EQ(-500, EU5::CountryManager::pickStartingGold(-20000.0)); // Denmark the poorest.
}

TEST(EU5World_CountryManagerTests, crownAuthorityMovesTheTemplatesCentralization)
{
	EXPECT_EQ(60, EU5::CountryManager::pickCentralization({"crown_authority_0"}, 40)); // vassals do as they please
	EXPECT_EQ(40, EU5::CountryManager::pickCentralization({"crown_authority_1"}, 40)); // what the template describes
	EXPECT_EQ(20, EU5::CountryManager::pickCentralization({"crown_authority_2"}, 40));
	EXPECT_EQ(0, EU5::CountryManager::pickCentralization({"crown_authority_3", "male_only_law"}, 40));
	EXPECT_EQ(60, EU5::CountryManager::pickCentralization({"tribal_authority_1"}, 60));
	EXPECT_EQ(20, EU5::CountryManager::pickCentralization({"tribal_authority_3"}, 60));
}

TEST(EU5World_CountryManagerTests, centralizationStaysWithinBoundsAndNeedsAnAuthorityLaw)
{
	EXPECT_EQ(-100, EU5::CountryManager::pickCentralization({"crown_authority_3"}, -75));
	EXPECT_EQ(100, EU5::CountryManager::pickCentralization({"tribal_authority_0"}, 100));
	EXPECT_EQ(-20, EU5::CountryManager::pickCentralization({"crown_authority_2"}, std::nullopt)); // around EU5's own 0
	EXPECT_FALSE(EU5::CountryManager::pickCentralization({"male_only_law"}, 40));
}

TEST(EU5World_CountryManagerTests, monogamousFaithsMarryOneWife)
{
	EXPECT_EQ("monogamous_marriage",
		 EU5::CountryManager::pickMarriageLaw({"tenet_esotericism", "doctrine_monogamy"}, "monarchy", "norse_pagan_religion", "folk_european_group", "polygyny"));
	EXPECT_EQ("monogamous_marriage", EU5::CountryManager::pickMarriageLaw({"doctrine_monogamy"}, "monarchy", "sunni", "muslim", "muslim_marriage"));
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({"doctrine_monogamy"}, "monarchy", "catholic", "christian", "monogamous_marriage"));
}

TEST(EU5World_CountryManagerTests, polygamousFaithsMarryMoreWhereEU5LetsThem)
{
	EXPECT_EQ("muslim_marriage", EU5::CountryManager::pickMarriageLaw({"doctrine_polygamy"}, "monarchy", "sunni", "muslim", "monogamous_marriage"));
	EXPECT_EQ("polygyny",
		 EU5::CountryManager::pickMarriageLaw({"doctrine_concubines"}, "tribe", "slavic_religion", "folk_european_group", "monogamous_marriage"));
	EXPECT_EQ("polygyny", EU5::CountryManager::pickMarriageLaw({"doctrine_polygamy"}, "monarchy", "hindu", "dharmic", std::nullopt));
	// A Christian with concubines gets nothing EU5 doesn't have.
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({"doctrine_concubines"}, "monarchy", "catholic", "christian", "monogamous_marriage"));
	// A template that already allows more wives knows the local flavor.
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({"doctrine_concubines"}, "monarchy", "mahayana", "buddhist", "dishu_system"));
}

TEST(EU5World_CountryManagerTests, theocraciesAndFaithsWithoutAMarriageDoctrineKeepTheTemplatesLaw)
{
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({"doctrine_polygamy"}, "theocracy", "sunni", "muslim", "celibacy"));
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({"tenet_esotericism"}, "monarchy", "sunni", "muslim", "monogamous_marriage"));
	EXPECT_FALSE(EU5::CountryManager::pickMarriageLaw({}, "monarchy", "", "", std::nullopt));
}

TEST(EU5World_CountryManagerTests, theHeirReligionLawFitsTheHeirSelection)
{
	std::stringstream input;
	input << "theocratic_elective = { custom_tags = { empty_heir_religion_law } }\n";
	input << "salic_law = { }\n";
	EU5::HeirSelectionLoader heirSelectionLoader;
	heirSelectionLoader.loadHeirSelections(input);

	// A Hindu theocracy on a monarchy's template elects from the clergy.
	EXPECT_EQ("heir_special_succession", EU5::CountryManager::pickHeirReligionLaw("theocratic_elective", heirSelectionLoader, "heir_same_religion"));
	EXPECT_FALSE(EU5::CountryManager::pickHeirReligionLaw("theocratic_elective", heirSelectionLoader, "heir_special_succession"));
	// A bishopric's template on a hereditary monarchy has an heir after all.
	EXPECT_EQ("heir_same_religion", EU5::CountryManager::pickHeirReligionLaw("salic_law", heirSelectionLoader, "heir_special_succession"));
	EXPECT_FALSE(EU5::CountryManager::pickHeirReligionLaw("salic_law", heirSelectionLoader, "heir_any_religion"));
	// No heir selection of ours, the template's own goes with its own law.
	EXPECT_FALSE(EU5::CountryManager::pickHeirReligionLaw("", heirSelectionLoader, "heir_special_succession"));
}

TEST(EU5World_CountryManagerTests, aMuslimRealmNamedAfterItsDynastyGoesByItsOwnName)
{
	// EU5 calls it Almoravid Sultanate of Maghreb itself; with CK3's name it'd be Almoravid Sultanate of Almoravid.
	CK3::Title maghreb;
	maghreb.setLocalizedNames({{"english", "Almoravid"}});
	maghreb.setLocalizedAdjectives({{"english", "Almoravid"}});
	maghreb.setLocalizedOwnNames({{"english", "Maghreb"}});
	maghreb.setLocalizedOwnAdjectives({{"english", "Maghrebi"}});

	const auto& [muslimNames, muslimAdjectives] = EU5::CountryManager::pickNames(maghreb, "muslim");
	EXPECT_THAT(muslimNames, testing::ElementsAre(testing::Pair("english", "Maghreb")));
	EXPECT_THAT(muslimAdjectives, testing::ElementsAre(testing::Pair("english", "Maghrebi")));

	// Nobody else hears of the dynasty, so it stays in the name.
	const auto& [christianNames, christianAdjectives] = EU5::CountryManager::pickNames(maghreb, "christian");
	EXPECT_THAT(christianNames, testing::ElementsAre(testing::Pair("english", "Almoravid")));
	EXPECT_THAT(christianAdjectives, testing::ElementsAre(testing::Pair("english", "Almoravid")));
}

TEST(EU5World_CountryManagerTests, aMuslimRealmNotNamedAfterADynastyKeepsItsName)
{
	CK3::Title granada;
	granada.setLocalizedNames({{"english", "Granada"}});

	EXPECT_THAT(EU5::CountryManager::pickNames(granada, "muslim").first, testing::ElementsAre(testing::Pair("english", "Granada")));
}

namespace
{
// A realm as CK3::World hands it over: an independent title, its holder, and, unless titular, land.
std::shared_ptr<CK3::Title> makeRealm(const std::string& titleData, const std::string& holderData, const long long ID, const bool landed = true)
{
	std::stringstream titleInput(titleData);
	auto title = std::make_shared<CK3::Title>(titleInput, ID, commonItems::Color::Factory());
	std::stringstream holderInput(holderData);
	title->setHolder(std::make_shared<CK3::Character>(holderInput, ID));
	if (landed)
		title->setOwnedDFCounties({{"c_some_county", nullptr}});
	return title;
}

// France: a feudal kingdom under a rich, Catholic, French king with strong crown authority and male-only succession.
std::shared_ptr<CK3::Title> makeFrance()
{
	const auto france = makeRealm("key=k_france color=rgb { 20 50 210 } laws={ single_heir_succession_law male_only_law }",
		 "alive_data={ gold={ value=2512 } } landed_data={ government=feudal_government laws={ crown_authority_2 } }",
		 1);
	france->setLocalizedNames({{"english", "France"}, {"german", "Frankreich"}});
	france->setLocalizedAdjectives({{"english", "French"}});

	std::stringstream faithInput("tag=\"catholic\" doctrine=\"doctrine_monogamy\"");
	const auto faith = std::make_shared<CK3::Faith>(faithInput, 10, commonItems::Color::Factory());
	std::stringstream riteInput("rite_type=roman_rite");
	const auto rite = std::make_shared<CK3::Rite>(riteInput, 0, commonItems::Color::Factory());
	rite->setFaith(faith);
	france->getHolder()->setRite(rite);
	std::stringstream cultureInput("culture_template=french name=french");
	france->getHolder()->setCulture(std::make_shared<CK3::Culture>(cultureInput, 5, commonItems::Color::Factory()));
	return france;
}

EU5::CultureManager prepareCultures()
{
	std::stringstream cultureRules("link = { eu5 = french ck3 = french }");
	mappers::CultureMapper cultureMapper;
	cultureMapper.loadMappingRules(cultureRules);
	std::stringstream religionRules("link = { eu5 = catholic ck3 = catholic }");
	mappers::ReligionMapper religionMapper;
	religionMapper.loadMappingRules(religionRules);
	std::stringstream eu5Cultures("french = { language = french_language culture_groups = { french_group } }");
	EU5::CultureLoader cultureLoader;
	cultureLoader.loadCultures(eu5Cultures, commonItems::Color::Factory());

	EU5::CultureManager cultureManager;
	cultureManager.loadMappers(cultureMapper, religionMapper, mappers::LanguageMapper(), mappers::HeritageMapper());
	cultureManager.loadEU5Cultures(cultureLoader);
	return cultureManager;
}

// France imported and given its land, then dressed with the rules a French kingdom needs.
EU5::CountryManager prepareDressedFrance(const std::shared_ptr<CK3::Title>& france)
{
	std::stringstream tagRules("link = { eu5 = FRA ck3 = k_france }");
	mappers::TitleTagMapper titleTagMapper;
	titleTagMapper.loadMappingRules(tagRules);
	std::stringstream rankRules("link = { eu5 = rank_kingdom ck3 = kingdom }");
	mappers::CountryRankMapper countryRankMapper;
	countryRankMapper.loadMappingRules(rankRules);
	std::stringstream governmentRules("link = { eu5 = monarchy ck3 = feudal_government reform = feudal_nobility heir_selection = cognatic_primogeniture }");
	mappers::GovernmentMapper governmentMapper;
	governmentMapper.loadMappingRules(governmentRules);
	std::stringstream successionRules("link = { eu5 = salic_law ck3 = single_heir_succession_law gender = male_only_law }");
	mappers::SuccessionMapper successionMapper;
	successionMapper.loadMappingRules(successionRules);
	auto cultureManager = prepareCultures();

	EU5::CountryManager manager;
	manager.importCK3Realms({{"k_france", france}}, titleTagMapper, mappers::ProvinceMapper());
	manager.getCountries().at("FRA")->setLocations({"paris", "orleans"});
	manager.convertCountries(EU5::LocationManager(), countryRankMapper, governmentMapper, successionMapper, cultureManager, EU5::RegionManager());
	return manager;
}
} // namespace

TEST(EU5World_CountryManagerTests, realmsWithLandBecomeCountriesAndThoseLeftWithoutLocationsAreDropped)
{
	std::stringstream tagRules("link = { eu5 = FRA ck3 = k_france }");
	mappers::TitleTagMapper titleTagMapper;
	titleTagMapper.loadMappingRules(tagRules);

	EU5::CountryManager manager;
	manager.importCK3Realms({{"k_france", makeRealm("key=k_france", "", 1)},
										 {"d_brittany", makeRealm("key=d_brittany", "", 2)},
										 {"k_jerusalem", makeRealm("key=k_jerusalem", "", 3, false)}}, // a title and nothing else
		 titleTagMapper,
		 mappers::ProvinceMapper());

	ASSERT_THAT(manager.getCountries(), testing::UnorderedElementsAre(testing::Key("FRA"), testing::Key("Z00")));
	EXPECT_EQ("d_brittany", manager.getCountries().at("Z00")->getSourceTitle()->getName()); // no link for it: a tag of our own

	// France outvoted Brittany for every location they shared.
	manager.getCountries().at("FRA")->setLocations({"paris", "rennes"});
	manager.dropLandless();

	EXPECT_THAT(manager.getCountries(), testing::ElementsAre(testing::Key("FRA")));
}

TEST(EU5World_CountryManagerTests, aCountryIsDressedAfterItsTitleAndItsRuler)
{
	const auto manager = prepareDressedFrance(makeFrance());
	const auto& details = manager.getCountries().at("FRA")->getDetails();

	EXPECT_EQ("orleans", details.capital); // CK3's capital didn't make it across; the first location it owns will do.
	EXPECT_THAT(manager.getCapitals(), testing::ElementsAre("orleans"));
	EXPECT_EQ("rank_kingdom", details.rank);
	EXPECT_EQ("= rgb { 20 50 210 }", details.color->outputRgb());
	EXPECT_EQ("monarchy", details.governmentType);
	EXPECT_THAT(details.reforms, testing::ElementsAre("feudal_nobility"));
	EXPECT_EQ("salic_law", details.heirSelection); // the title's succession law overrides the government's default
	EXPECT_EQ(500, details.gold);
	EXPECT_EQ("catholic", details.religion);
	EXPECT_EQ("french", details.culture);
	EXPECT_EQ("french_language", details.courtLanguage);
	EXPECT_THAT(details.names, testing::UnorderedElementsAre(testing::Pair("english", "France"), testing::Pair("german", "Frankreich")));
	EXPECT_THAT(details.adjectives, testing::ElementsAre(testing::Pair("english", "French")));
}

TEST(EU5World_CountryManagerTests, aCountryWithNoGovernmentLinkIsWarnedAboutAndStillGetsItsHeirSelection)
{
	const auto republic = makeRealm("key=d_venice laws={ single_heir_succession_law male_only_law }", "landed_data={ government=republic_government }", 2);
	mappers::TitleTagMapper titleTagMapper;
	std::stringstream successionRules("link = { eu5 = salic_law ck3 = single_heir_succession_law gender = male_only_law }");
	mappers::SuccessionMapper successionMapper;
	successionMapper.loadMappingRules(successionRules);
	auto cultureManager = prepareCultures();
	EU5::CountryManager manager;
	manager.importCK3Realms({{"d_venice", republic}}, titleTagMapper, mappers::ProvinceMapper());
	manager.getCountries().at("Z00")->setLocations({"venezia"});

	std::stringstream log;
	auto* const stdOutBuf = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	manager.convertCountries(EU5::LocationManager(),
		 mappers::CountryRankMapper(),
		 mappers::GovernmentMapper(),
		 successionMapper,
		 cultureManager,
		 EU5::RegionManager());
	std::cout.rdbuf(stdOutBuf);

	const auto& details = manager.getCountries().at("Z00")->getDetails();
	EXPECT_TRUE(details.governmentType.empty());
	EXPECT_EQ("salic_law", details.heirSelection);
	EXPECT_EQ("rank_county", details.rank); // no rank link either: the least a country can be
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] Z00: no government for d_venice's republic_government. EU5 will pick one."));
	EXPECT_THAT(log.str(), testing::HasSubstr("[WARNING] Z00 (d_venice) has no culture or no religion. EU5 will be upset."));
}

TEST(EU5World_CountryManagerTests, aCountryTakesItsTemplateAndBendsTheTemplatesLawsToItsRealm)
{
	auto manager = prepareDressedFrance(makeFrance());
	std::stringstream templateRules("link = { template = catholic_monarchy government = monarchy religion = catholic }");
	mappers::CountryTemplateMapper templateMapper;
	templateMapper.loadMappingRules(templateRules);
	std::stringstream templateInput;
	templateInput << "government = { centralization_vs_decentralization = 40\n";
	templateInput << "laws = { marriage_law = polygyny heir_religion_law = heir_special_succession } }\n";
	EU5::SetupTemplateLoader setupTemplateLoader;
	setupTemplateLoader.loadSetupTemplate("catholic_monarchy", templateInput);
	const std::map<std::string, std::string> religionGroups{{"catholic", "christian"}};

	manager.applyTemplates(templateMapper, religionGroups, EU5::RegionManager(), EU5::DefaultMapParser());
	manager.applyLaws(setupTemplateLoader, EU5::HeirSelectionLoader(), religionGroups);

	const auto& details = manager.getCountries().at("FRA")->getDetails();
	EXPECT_THAT(details.includes, testing::ElementsAre("catholic_monarchy"));
	EXPECT_EQ(20, details.centralization); // crown authority 2 is one step tighter than the template's 40
	EXPECT_THAT(details.laws,
		 testing::UnorderedElementsAre(testing::Pair("marriage_law", "monogamous_marriage"), // the faith's doctrine, not the template's law
			  testing::Pair("heir_religion_law", "heir_same_religion")));							 // salic law has an heir, the template elects one
}

TEST(EU5World_CountryManagerTests, aCountryFittingNoTemplateKeepsOnlyWhatCK3SaysOfIt)
{
	auto manager = prepareDressedFrance(makeFrance());
	std::stringstream templateRules("link = { template = muslim_monarchy religion_group = muslim }");
	mappers::CountryTemplateMapper templateMapper;
	templateMapper.loadMappingRules(templateRules);
	const std::map<std::string, std::string> religionGroups{{"catholic", "christian"}};

	manager.applyTemplates(templateMapper, religionGroups, EU5::RegionManager(), EU5::DefaultMapParser());
	manager.applyLaws(EU5::SetupTemplateLoader(), EU5::HeirSelectionLoader(), religionGroups);

	const auto& details = manager.getCountries().at("FRA")->getDetails();
	EXPECT_TRUE(details.includes.empty());
	EXPECT_EQ(-20, details.centralization); // one step tighter than nothing
	EXPECT_THAT(details.laws, testing::ElementsAre(testing::Pair("marriage_law", "monogamous_marriage")));
}

namespace
{
using Peoples = std::map<std::pair<std::string, std::string>, double>;
const auto Ruler = Configuration::COUNTRYCULTURE::Ruler;
const auto Land = Configuration::COUNTRYCULTURE::Land;
const auto RulerIfQuarter = Configuration::COUNTRYCULTURE::RulerIfQuarter;
} // namespace

TEST(EU5World_CountryManagerTests, aCountryTakesItsRulersCultureByDefault)
{
	const Peoples peoples{{{"ck3 2", "czech"}, 900.0}, {{"ck3 1", "polish"}, 100.0}};
	EXPECT_EQ("polish", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, Ruler));
}

TEST(EU5World_CountryManagerTests, aCountryCanTakeTheCultureOfThePeopleMostOfItBelongsTo)
{
	const Peoples peoples{{{"ck3 2", "czech"}, 600.0}, {{"ck3 3", "german"}, 300.0}, {{"ck3 1", "polish"}, 400.0}};
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, Land));
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 9", "french", peoples, Land));
}

TEST(EU5World_CountryManagerTests, aPeopleSplitByRegionIsStillOnePeople)
{
	// The ruler's Han are wu in most of the land but liang around the capital: still the ruler's people, and the ruler's culture.
	const Peoples han{{{"ck3 1", "wu_culture"}, 600.0}, {{"ck3 1", "liang_culture"}, 100.0}, {{"ck3 2", "tibetan"}, 400.0}};
	EXPECT_EQ("liang_culture", EU5::CountryManager::pickCountryCulture("ck3 1", "liang_culture", han, Land));
	// Czechs and Moravians together outnumber the Polish ruler's people; the bigger of the two is the country's.
	const Peoples czechs{{{"ck3 2", "czech"}, 300.0}, {{"ck3 2", "moravian"}, 200.0}, {{"ck3 1", "polish"}, 400.0}};
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", czechs, Land));
}

TEST(EU5World_CountryManagerTests, aRulersCultureStaysTheCountrysWhereAQuarterOfItShareIt)
{
	const Peoples peoples{{{"ck3 2", "czech"}, 700.0}, {{"ck3 1", "polish"}, 250.0}, {{"ck3 3", "german"}, 50.0}};
	EXPECT_EQ("polish", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, RulerIfQuarter)); // 25%
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 3", "german", peoples, RulerIfQuarter));  // 5%
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 9", "french", peoples, RulerIfQuarter)); // none
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, Land));
}

TEST(EU5World_CountryManagerTests, peopleWhoKeptVanillasCultureCountForTheRulerOfThatCulture)
{
	const Peoples peoples{{{"eu5 polish", "polish"}, 300.0}, {{"eu5 czech", "czech"}, 700.0}};
	EXPECT_EQ("polish", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, RulerIfQuarter));
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, Land));
}

TEST(EU5World_CountryManagerTests, whereTheRulerOrThePeopleHaveNoCultureTheOtherDecides)
{
	const Peoples peoples{{{"ck3 2", "czech"}, 600.0}, {{"ck3 1", "polish"}, 100.0}};
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("", "", peoples, Ruler));
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("", "", peoples, RulerIfQuarter));
	EXPECT_EQ("polish", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", {}, Land));
	EXPECT_EQ("polish", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", {}, RulerIfQuarter));
	EXPECT_EQ("", EU5::CountryManager::pickCountryCulture("", "", {}, Land));
}

TEST(EU5World_CountryManagerTests, aTieBetweenPeoplesGoesTheSameWayEveryTime)
{
	const Peoples peoples{{{"ck3 3", "german"}, 500.0}, {{"ck3 2", "czech"}, 500.0}};
	EXPECT_EQ("czech", EU5::CountryManager::pickCountryCulture("ck3 1", "polish", peoples, Land));
}

TEST(EU5World_CountryManagerTests, aPeopleIsItsCK3CultureOrElseItsEU5One)
{
	EXPECT_EQ("ck3 42", EU5::CountryManager::getPeople(42, "polish"));
	EXPECT_EQ("eu5 polish", EU5::CountryManager::getPeople(std::nullopt, "polish"));
}

TEST(EU5World_CountryManagerTests, aCountryTakesItsRulersFaithByDefault)
{
	const std::map<std::string, double> believers{{"sunni", 900.0}, {"catholic", 100.0}};
	EXPECT_EQ("catholic", EU5::CountryManager::pickCountryReligion("catholic", believers, Configuration::COUNTRYRELIGION::Ruler));
}

TEST(EU5World_CountryManagerTests, aCountryCanTakeTheFaithMostOfItsPeopleHold)
{
	const std::map<std::string, double> believers{{"sunni", 600.0}, {"orthodox", 300.0}, {"catholic", 400.0}};
	EXPECT_EQ("sunni", EU5::CountryManager::pickCountryReligion("catholic", believers, Configuration::COUNTRYRELIGION::Land));
	EXPECT_EQ("sunni", EU5::CountryManager::pickCountryReligion("", believers, Configuration::COUNTRYRELIGION::Land));
	EXPECT_EQ("catholic", EU5::CountryManager::pickCountryReligion("catholic", {}, Configuration::COUNTRYRELIGION::Land));
}

TEST(EU5World_CountryManagerTests, aRulersFaithStaysTheCountrysWhereAQuarterOfItShareIt)
{
	const std::map<std::string, double> believers{{"sunni", 700.0}, {"catholic", 250.0}, {"orthodox", 50.0}};
	EXPECT_EQ("catholic", EU5::CountryManager::pickCountryReligion("catholic", believers, Configuration::COUNTRYRELIGION::RulerIfQuarter)); // 25%
	EXPECT_EQ("sunni", EU5::CountryManager::pickCountryReligion("orthodox", believers, Configuration::COUNTRYRELIGION::RulerIfQuarter));	 // 5%
	EXPECT_EQ("sunni", EU5::CountryManager::pickCountryReligion("tengri", believers, Configuration::COUNTRYRELIGION::RulerIfQuarter));		 // none
}
