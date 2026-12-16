#include "CK3LocalizationLoader/CK3LocalizationLoader.h"
#include "CultureManager/CK3Culture.h"
#include "CultureManager/EU5CultureManager.h"
#include "ReligionManager/CK3Faith.h"
#include "ReligionManager/CK3Religion.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
EU5::CultureManager prepareManager()
{
	std::stringstream cultureRules;
	cultureRules << "link = { eu5 = french ck3 = french }\n";
	cultureRules << "link = { eu5 = swedish ck3 = swedish }\n";
	cultureRules << "link = { eu5 = french ck3 = Burgundian }\n"; // a rule for an in-game culture EU5 has a namesake of
	mappers::CultureMapper cultureMapper;
	cultureMapper.loadMappingRules(cultureRules);

	std::stringstream religionRules;
	religionRules << "link = { eu5 = catholic ck3 = catholic }\n";
	mappers::ReligionMapper religionMapper;
	religionMapper.loadMappingRules(religionRules);

	std::stringstream languageRules;
	languageRules << "link = { eu5 = turkic_language ck3 = language_turkic }\n";
	mappers::LanguageMapper languageMapper;
	languageMapper.loadMappingRules(languageRules);

	std::stringstream heritageRules;
	heritageRules << "link = { heritage = heritage_turkic eu5 = turkic_group }\n";
	mappers::HeritageMapper heritageMapper;
	heritageMapper.loadMappingRules(heritageRules);

	std::stringstream eu5Cultures;
	eu5Cultures << "french = { language = french_language color = rgb { 1 2 3 } tags = { french_gfx european_gfx } culture_groups = { french_group } }\n";
	eu5Cultures << "uyghur = { language = turkic_language tags = { turkic_gfx } culture_groups = { turkic_group } }\n";
	eu5Cultures << "silesian = { language = polish_language tags = { slavic_gfx } culture_groups = { bohemian_group polish_group slavic_group } }\n";
	eu5Cultures << "uzbek_culture = { language = turkic_language culture_groups = { turkic_group } }\n";
	eu5Cultures << "burgundian = { language = french_language culture_groups = { french_group } }\n";
	eu5Cultures << "swedish = { language = swedish_language tags = { norse_gfx } culture_groups = { scandinavian_group } }\n";
	EU5::CultureLoader cultureLoader;
	cultureLoader.loadCultures(eu5Cultures, commonItems::Color::Factory());

	EU5::CultureManager manager;
	manager.loadMappers(cultureMapper, religionMapper, languageMapper, heritageMapper);
	manager.loadEU5Cultures(cultureLoader);
	return manager;
}

std::shared_ptr<CK3::Culture> makeCulture(const std::string& definition, const long long id)
{
	std::stringstream input(definition);
	return std::make_shared<CK3::Culture>(input, id, commonItems::Color::Factory());
}
} // namespace

TEST(EU5World_CultureManagerTests, mappedCulturesStayMapped)
{
	auto manager = prepareManager();
	const auto& culture = makeCulture("culture_template=french name=french", 1);

	EXPECT_EQ("french", manager.matchCulture(*culture, "catholic", {}, "FRA"));
	EXPECT_TRUE(manager.getNewCultures().empty());
}

TEST(EU5World_CultureManagerTests, aDivergentCultureLooksLikeItsParent)
{
	auto manager = prepareManager();
	const auto& french = makeCulture("culture_template=french name=french", 1);
	const auto& walloon = makeCulture("name=\"Walloon\" language=language_oil heritage=heritage_frankish color={ 10 20 30 }", 2);
	walloon->setParents({french});
	walloon->setLocalizedNames({{"english", "Walloon"}, {"french", "Wallon"}});

	EXPECT_EQ("ck3_walloon", manager.matchCulture(*walloon, "catholic", {}, "FRA"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	const auto& newCulture = manager.getNewCultures().front();
	EXPECT_EQ("french_language", newCulture.language);
	EXPECT_THAT(newCulture.cultureGroups, testing::ElementsAre("french_group"));
	EXPECT_THAT(newCulture.tags, testing::UnorderedElementsAre("french_gfx", "european_gfx"));
	EXPECT_EQ("Wallon", manager.getLocalizations().at("ck3_walloon").at("french"));

	// Asked again, it's the same culture.
	EXPECT_EQ("ck3_walloon", manager.matchCulture(*walloon, "catholic", {}, "BRB"));
	EXPECT_EQ(1, manager.getNewCultures().size());
}

TEST(EU5World_CultureManagerTests, anInGameCultureNamedLikeAnEU5CultureBecomesIt)
{
	auto manager = prepareManager();
	const auto& silesian = makeCulture("name=\"Silesian\" language=language_west_slavic heritage=heritage_west_slavic", 7);
	const auto& uzbek = makeCulture("name=\"Uzbek\" language=language_turkic heritage=heritage_turkic", 8);

	EXPECT_EQ("silesian", manager.matchCulture(*silesian, "catholic", {}, "SIL"));
	EXPECT_EQ("uzbek_culture", manager.matchCulture(*uzbek, "sunni", {}, "UZB"));
	EXPECT_EQ("silesian", manager.findCulture(*silesian, "catholic", {}, "SIL"));
	EXPECT_TRUE(manager.getNewCultures().empty());
}

TEST(EU5World_CultureManagerTests, anInGameCultureIsKnownByItsEnglishName)
{
	auto manager = prepareManager();
	const auto& silesian = makeCulture("name=\"Ślązacy\" language=language_west_slavic heritage=heritage_west_slavic", 7);
	silesian->setLocalizedNames({{"english", "Silesian"}, {"polish", "Ślązacy"}});

	EXPECT_EQ("silesian", manager.matchCulture(*silesian, "catholic", {}, "SIL"));
	EXPECT_TRUE(manager.getNewCultures().empty());
}

TEST(EU5World_CultureManagerTests, aRuleBeatsAnEU5CultureOfTheSameName)
{
	auto manager = prepareManager();
	const auto& burgundian = makeCulture("name=\"Burgundian\" language=language_oil heritage=heritage_frankish", 9);

	EXPECT_EQ("french", manager.matchCulture(*burgundian, "catholic", {}, "BUR"));
	EXPECT_TRUE(manager.getNewCultures().empty());
}

TEST(EU5World_CultureManagerTests, aBaseCultureIsNotTakenForAnEU5CultureOfTheSameName)
{
	auto manager = prepareManager();
	const auto& uzbek = makeCulture("culture_template=uzbek name=uzbek language=language_turkic heritage=heritage_turkic", 10);

	EXPECT_EQ("ck3_uzbek", manager.matchCulture(*uzbek, "sunni", {}, "UZB"));
	EXPECT_EQ(1, manager.getNewCultures().size());
}

TEST(EU5World_CultureManagerTests, aHybridOfAnInGameNamesakeLooksLikeTheEU5Culture)
{
	auto manager = prepareManager();
	const auto& silesian = makeCulture("name=\"Silesian\" language=language_west_slavic heritage=heritage_west_slavic", 7);
	const auto& hybrid = makeCulture("name=\"Dano-Silesian\" language=language_west_slavic heritage=heritage_west_slavic", 11);
	hybrid->setParents({silesian});

	EXPECT_EQ("ck3_dano_silesian", manager.matchCulture(*hybrid, "catholic", {}, "SIL"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	const auto& newCulture = manager.getNewCultures().front();
	EXPECT_EQ("polish_language", newCulture.language);
	EXPECT_THAT(newCulture.cultureGroups, testing::ElementsAre("bohemian_group", "polish_group", "slavic_group"));
	EXPECT_THAT(newCulture.tags, testing::ElementsAre("slavic_gfx"));
}

TEST(EU5World_CultureManagerTests, aHybridBelongsToTheGroupsOfBothParentsTheMostSpecificFirst)
{
	// french_group has two EU5 cultures (french, burgundian), scandinavian_group one (swedish).
	auto manager = prepareManager();
	const auto& french = makeCulture("culture_template=french name=french", 1);
	const auto& swedish = makeCulture("culture_template=swedish name=swedish", 12);
	const auto& hybrid = makeCulture("name=\"Franco-Swedish\" language=language_oil heritage=heritage_frankish", 13);
	hybrid->setParents({french, swedish});

	EXPECT_EQ("ck3_franco_swedish", manager.matchCulture(*hybrid, "catholic", {}, "FRA"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	EXPECT_THAT(manager.getNewCultures().front().cultureGroups, testing::ElementsAre("scandinavian_group", "french_group"));
}

TEST(EU5World_CultureManagerTests, groupsComeThroughParentsMadeInGameAndWithTheHeritage)
{
	// Normand, made in game from the French, maps to nothing; its heritage and its French parent count for its own hybrid child.
	// turkic_group (uyghur, uzbek_culture) and french_group are as specific as each other, so they keep the order they came in.
	auto manager = prepareManager();
	const auto& french = makeCulture("culture_template=french name=french", 1);
	const auto& swedish = makeCulture("culture_template=swedish name=swedish", 12);
	const auto& normand = makeCulture("name=\"Normand\" language=language_oil heritage=heritage_turkic", 14);
	normand->setParents({french});
	const auto& hybrid = makeCulture("name=\"Normanno-Swedish\" language=language_oil heritage=heritage_frankish", 15);
	hybrid->setParents({normand, swedish});

	EXPECT_EQ("ck3_normanno_swedish", manager.matchCulture(*hybrid, "catholic", {}, "NRM"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	EXPECT_THAT(manager.getNewCultures().front().cultureGroups, testing::ElementsAre("scandinavian_group", "turkic_group", "french_group"));
}

TEST(EU5World_CultureManagerTests, anUnmappedCultureFindsItsFamilyThroughLanguageAndHeritage)
{
	auto manager = prepareManager();
	const auto& khazar = makeCulture("culture_template=khazar name=khazar language=language_turkic heritage=heritage_turkic", 3);

	EXPECT_EQ("ck3_khazar", manager.matchCulture(*khazar, "tengri", {}, "KHZ"));
	const auto& newCulture = manager.getNewCultures().front();
	EXPECT_EQ("turkic_language", newCulture.language);
	EXPECT_THAT(newCulture.cultureGroups, testing::ElementsAre("turkic_group"));
	EXPECT_THAT(newCulture.tags, testing::ElementsAre("turkic_gfx")); // like anyone in its group
}

TEST(EU5World_CultureManagerTests, aCultureOfUnknownLanguageAndFamilyIsNoCulture)
{
	auto manager = prepareManager();
	const auto& mystery = makeCulture("culture_template=mystery name=mystery language=language_mystery heritage=heritage_mystery", 4);

	EXPECT_FALSE(manager.matchCulture(*mystery, "catholic", {}, "XXX"));
	EXPECT_TRUE(manager.getNewCultures().empty());
}

TEST(EU5World_CultureManagerTests, aCultureOfUnknownLanguageSpeaksWhatMostOfItsFamilySpeaks)
{
	auto manager = prepareManager();
	// Heritage known, language not: Etruscans of the turkic family for want of a better test.
	const auto& etruscan = makeCulture("culture_template=etruscan name=etruscan language=language_etruscan heritage=heritage_turkic", 5);

	EXPECT_EQ("ck3_etruscan", manager.matchCulture(*etruscan, "catholic", {}, "ETR"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	EXPECT_EQ("turkic_language", manager.getNewCultures()[0].language);
	EXPECT_THAT(manager.getNewCultures()[0].cultureGroups, testing::ElementsAre("turkic_group"));
}

TEST(EU5World_CultureManagerTests, aCultureOfAHeritageEU5HasNoGroupForStaysGroupless)
{
	auto manager = prepareManager();
	const auto& illyrian = makeCulture("culture_template=illyrian name=illyrian language=language_turkic heritage=heritage_albanian", 6);

	EXPECT_EQ("ck3_illyrian", manager.matchCulture(*illyrian, "catholic", {}, "ILY"));
	ASSERT_EQ(1, manager.getNewCultures().size());
	EXPECT_EQ("turkic_language", manager.getNewCultures()[0].language);
	EXPECT_TRUE(manager.getNewCultures()[0].cultureGroups.empty());
	EXPECT_THAT(manager.getNewCultures()[0].tags, testing::ElementsAre("turkic_gfx")); // like the uyghurs, who speak it too
}

TEST(EU5World_CultureManagerTests, anUnmappedFaithFollowsItsReligionsMappedFaith)
{
	auto manager = prepareManager();
	std::stringstream catholicInput("tag=\"catholic\"");
	const auto catholic = std::make_shared<CK3::Faith>(catholicInput, 10, commonItems::Color::Factory());
	std::stringstream hereticInput("tag=\"dynamic_faith_104\"");
	const auto heretic = std::make_shared<CK3::Faith>(hereticInput, 20, commonItems::Color::Factory());
	const auto christianity = std::make_shared<CK3::Religion>();
	christianity->setFaiths({{10, catholic}, {20, heretic}});
	heretic->setReligion(christianity);

	EXPECT_EQ("catholic", manager.matchReligion(*catholic));
	EXPECT_EQ("catholic", manager.matchReligion(*heretic));
}

namespace
{
void loadReligions(EU5::CultureManager& manager)
{
	std::stringstream eu5Religions;
	eu5Religions << "catholic = { color = rgb { 1 2 3 } group = christian language = church_dialect tags = { catholic_gfx christian_gfx } }\n";
	eu5Religions << "orthodox = { group = christian tags = { orthodox_gfx } }\n";
	eu5Religions << "norse = { color = rgb { 4 5 6 } group = folk_european_group tags = { pagan_gfx } }\n";
	EU5::ReligionLoader religionLoader;
	religionLoader.loadReligions(eu5Religions, commonItems::Color::Factory());

	std::stringstream groupRules;
	groupRules << "link = { eu5 = christian ck3 = christianity_religion }\n";
	groupRules << "link = { eu5 = folk_european_group ck3 = rf_pagan }\n";
	mappers::ReligionGroupMapper religionGroupMapper;
	religionGroupMapper.loadMappingRules(groupRules);

	manager.loadEU5Religions(religionLoader, religionGroupMapper);
}
} // namespace

TEST(EU5World_CultureManagerTests, anUnmappedFaithBecomesAReligionLookingLikeItsMappedSibling)
{
	auto manager = prepareManager();
	loadReligions(manager);
	std::stringstream catholicInput("tag=\"catholic\"");
	const auto catholic = std::make_shared<CK3::Faith>(catholicInput, 10, commonItems::Color::Factory());
	std::stringstream hereticInput(
		 "tag=\"iconoclast\" name=\"Iconoclasm\" adjective=\"Iconoclast\" desc=\"Smash the icons.\" color=rgb { 10 20 30 } icon=\"iconoclast\"");
	const auto heretic = std::make_shared<CK3::Faith>(hereticInput, 20, commonItems::Color::Factory());
	std::stringstream christianityInput("tag=\"christianity_religion\" family=rf_abrahamic");
	const auto christianity = std::make_shared<CK3::Religion>(christianityInput, 8);
	christianity->setFaiths({{10, catholic}, {20, heretic}});
	heretic->setReligion(christianity);

	EXPECT_EQ("ck3_iconoclast", manager.matchReligion(*heretic));
	ASSERT_EQ(1, manager.getNewReligions().size());
	const auto& religion = manager.getNewReligions()[0];
	EXPECT_EQ("christian", religion.group);
	EXPECT_EQ("catholic", religion.lookalike);
	EXPECT_THAT(religion.tags, testing::UnorderedElementsAre("catholic_gfx", "christian_gfx"));
	EXPECT_EQ("church_dialect", religion.language);
	EXPECT_EQ(commonItems::Color(std::array{10, 20, 30}), religion.color);
	EXPECT_EQ("iconoclast", religion.icon);

	const auto& localizations = manager.getLocalizations();
	EXPECT_EQ("Iconoclasm", localizations.at("ck3_iconoclast").at("english"));
	EXPECT_EQ("Iconoclast", localizations.at("ck3_iconoclast_ADJ").at("english"));
	EXPECT_EQ("Smash the icons.", localizations.at("ck3_iconoclast_desc").at("english"));

	// Asked again, it's the same religion.
	EXPECT_EQ("ck3_iconoclast", manager.matchReligion(*heretic));
	EXPECT_EQ(1, manager.getNewReligions().size());
}

TEST(EU5World_CultureManagerTests, aFaithWithoutMappedKinLooksLikeAnyoneOfItsFamilysGroup)
{
	auto manager = prepareManager();
	loadReligions(manager);
	std::stringstream faithInput("tag=\"egyptian_pagan\" name=\"Kemetic\"");
	const auto kemetic = std::make_shared<CK3::Faith>(faithInput, 73, commonItems::Color::Factory());
	std::stringstream religionInput("tag=\"kushitism_religion\" family=rf_pagan");
	const auto kushitism = std::make_shared<CK3::Religion>(religionInput, 24);
	kushitism->setFaiths({{73, kemetic}});
	kemetic->setReligion(kushitism);

	EXPECT_EQ("ck3_egyptian_pagan", manager.matchReligion(*kemetic));
	const auto& religion = manager.getNewReligions()[0];
	EXPECT_EQ("folk_european_group", religion.group);
	EXPECT_EQ("norse", religion.lookalike);
	EXPECT_EQ(commonItems::Color(std::array{4, 5, 6}), religion.color); // CK3 gave it none
	EXPECT_EQ("Kemetic", manager.getLocalizations().at("ck3_egyptian_pagan_ADJ").at("english"));
}

TEST(EU5World_CultureManagerTests, inAGroupWithoutLooksANewReligionStillBorrowsAnIcon)
{
	auto manager = prepareManager();
	std::stringstream eu5Religions("tengri = { group = folk_asian_group } bimoism = { group = folk_asian_group }");
	EU5::ReligionLoader religionLoader;
	religionLoader.loadReligions(eu5Religions, commonItems::Color::Factory());
	std::stringstream groupRules("link = { eu5 = folk_asian_group ck3 = rf_pagan }");
	mappers::ReligionGroupMapper religionGroupMapper;
	religionGroupMapper.loadMappingRules(groupRules);
	manager.loadEU5Religions(religionLoader, religionGroupMapper);

	std::stringstream faithInput("tag=\"zun_pagan\"");
	const auto zun = std::make_shared<CK3::Faith>(faithInput, 5, commonItems::Color::Factory());
	std::stringstream religionInput("tag=\"zunism_religion\" family=rf_pagan");
	const auto zunism = std::make_shared<CK3::Religion>(religionInput, 2);
	zun->setReligion(zunism);

	EXPECT_EQ("ck3_zun_pagan", manager.matchReligion(*zun));
	EXPECT_EQ("bimoism", manager.getNewReligions()[0].lookalike); // the first by name
	EXPECT_TRUE(manager.getNewReligions()[0].tags.empty());
}

TEST(EU5World_CultureManagerTests, aFaithWithNoMappedRelativesHasNoReligion)
{
	auto manager = prepareManager();
	std::stringstream input("tag=\"dynamic_faith_119\"");
	const CK3::Faith loner(input, 30, commonItems::Color::Factory());

	EXPECT_FALSE(manager.matchReligion(loner));
}

TEST(EU5World_CultureManagerTests, aNewCultureWithCK3NamesSpeaksItsOwnDialect)
{
	auto manager = prepareManager();
	std::stringstream names("name_list_walloon = { male_names = { Baudouin GO_dke } female_names = { Ide } }");
	CK3::NameListLoader nameListLoader;
	nameListLoader.loadNameLists(names);
	std::stringstream locInput("l_english:\n GO_dke:0 \"Godke\"\n Ide:0 \"Ide\"\n");
	CK3::LocalizationLoader localizationLoader;
	localizationLoader.loadLocalizations(locInput);
	nameListLoader.localizeNames(localizationLoader);
	manager.loadNameLists(nameListLoader);

	const auto& french = makeCulture("culture_template=french name=french", 1);
	const auto& walloon = makeCulture("name=\"Walloon\" language=language_oil heritage=heritage_frankish name_list=name_list_walloon", 2);
	walloon->setParents({french});
	walloon->setLocalizedNames({{"english", "Walloon"}});
	EXPECT_EQ("ck3_walloon", manager.matchCulture(*walloon, "catholic", {}, "FRA"));

	ASSERT_EQ(1, manager.getNewDialects().size());
	const auto& dialect = manager.getNewDialects()[0];
	EXPECT_EQ("ck3_walloon_dialect", dialect.key);
	EXPECT_EQ("french_language", dialect.language);
	EXPECT_THAT(dialect.maleNames, testing::ElementsAre("Baudouin", "GO_dke"));
	EXPECT_THAT(dialect.femaleNames, testing::ElementsAre("Ide"));
	EXPECT_EQ("ck3_walloon_dialect", manager.getNewCultures()[0].language);

	const auto& localizations = manager.getLocalizations();
	EXPECT_EQ("Walloon", localizations.at("ck3_walloon_dialect").at("english"));
	EXPECT_EQ("Godke", localizations.at("GO_dke").at("english"));
	EXPECT_FALSE(localizations.contains("Ide")); // It reads as written.
}

TEST(EU5World_CultureManagerTests, aNewCultureWithoutCK3NamesKeepsItsLanguage)
{
	auto manager = prepareManager();
	const auto& khazar = makeCulture("culture_template=khazar name=khazar language=language_turkic heritage=heritage_turkic name_list=name_list_unknown", 3);

	EXPECT_EQ("ck3_khazar", manager.matchCulture(*khazar, "tengri", {}, "KHZ"));
	EXPECT_TRUE(manager.getNewDialects().empty());
	EXPECT_EQ("turkic_language", manager.getNewCultures()[0].language);
}

TEST(EU5World_CultureManagerTests, aCultureSpeaksWhatItsDefinitionNames)
{
	auto manager = prepareManager();
	const auto& khazar = makeCulture("culture_template=khazar name=khazar language=language_turkic heritage=heritage_turkic name_list=name_list_unknown", 3);
	ASSERT_EQ("ck3_khazar", manager.matchCulture(*khazar, "tengri", {}, "KHZ"));

	EXPECT_EQ("turkic_language", manager.getCultureLanguage("ck3_khazar")); // ours
	EXPECT_EQ("french_language", manager.getCultureLanguage("french"));		// vanilla's
	EXPECT_EQ(std::nullopt, manager.getCultureLanguage("atlantean"));
}

TEST(EU5World_CultureManagerTests, aNewCultureSpeaksALanguageWithDialectsInItsDefaultDialect)
{
	std::stringstream languageRules;
	languageRules << "link = { eu5 = turkic_language ck3 = language_turkic }\n";
	mappers::LanguageMapper languageMapper;
	languageMapper.loadMappingRules(languageRules);

	std::stringstream languages;
	languages << "turkic_language = { dialects = { uyghur_dialect = { default = yes } kipchak_dialect = {} } }\n";
	EU5::CultureLoader cultureLoader;
	cultureLoader.loadLanguages(languages, commonItems::Color::Factory());

	EU5::CultureManager manager;
	manager.loadMappers({}, {}, languageMapper, {});
	manager.loadEU5Cultures(cultureLoader);
	const auto& khazar = makeCulture("culture_template=khazar name=khazar language=language_turkic heritage=heritage_turkic name_list=name_list_unknown", 3);

	EXPECT_EQ("ck3_khazar", manager.matchCulture(*khazar, "tengri", {}, "KHZ"));
	EXPECT_EQ("uyghur_dialect", manager.getNewCultures()[0].language);
}

TEST(EU5World_CultureManagerTests, findingACultureMakesNothingNew)
{
	// French is mapped. Walloon is not, until someone living brings it along; then it is found too.
	auto manager = prepareManager();
	const auto& french = makeCulture("culture_template=french name=french", 1);
	const auto& walloon = makeCulture("name=\"Walloon\" language=language_oil heritage=heritage_frankish", 2);
	walloon->setParents({french});

	EXPECT_EQ("french", manager.findCulture(*french, "catholic", {}, "FRA"));
	EXPECT_FALSE(manager.findCulture(*walloon, "catholic", {}, "FRA"));
	EXPECT_TRUE(manager.getNewCultures().empty());

	EXPECT_EQ("ck3_walloon", manager.matchCulture(*walloon, "catholic", {}, "FRA"));
	EXPECT_EQ("ck3_walloon", manager.findCulture(*walloon, "catholic", {}, "FRA"));
	EXPECT_EQ(1, manager.getNewCultures().size());
}

TEST(EU5World_CultureManagerTests, findingAFaithMakesNothingNew)
{
	auto manager = prepareManager();
	loadReligions(manager);
	std::stringstream catholicInput("tag=\"catholic\"");
	const auto catholic = std::make_shared<CK3::Faith>(catholicInput, 10, commonItems::Color::Factory());
	std::stringstream hereticInput("tag=\"iconoclast\" name=\"Iconoclasm\"");
	const auto heretic = std::make_shared<CK3::Faith>(hereticInput, 20, commonItems::Color::Factory());
	std::stringstream christianityInput("tag=\"christianity_religion\" family=rf_abrahamic");
	const auto christianity = std::make_shared<CK3::Religion>(christianityInput, 8);
	christianity->setFaiths({{10, catholic}, {20, heretic}});
	heretic->setReligion(christianity);

	EXPECT_EQ("catholic", manager.findReligion(*catholic));
	EXPECT_FALSE(manager.findReligion(*heretic));
	EXPECT_TRUE(manager.getNewReligions().empty());

	EXPECT_EQ("ck3_iconoclast", manager.matchReligion(*heretic));
	EXPECT_EQ("ck3_iconoclast", manager.findReligion(*heretic));
}
