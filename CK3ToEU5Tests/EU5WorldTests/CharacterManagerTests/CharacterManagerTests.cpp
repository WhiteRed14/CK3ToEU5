#include "CK3LocalizationLoader/CK3LocalizationLoader.h"
#include "CharacterManager/CK3Character.h"
#include "CharacterManager/CK3CharacterManager.h"
#include "CharacterManager/CharacterManager.h"
#include "Color.h"
#include "CountryManager/EU5Country.h"
#include "CultureManager/CK3Culture.h"
#include "DynastyManager/CK3DynastyManager.h"
#include "HouseNameLoader/HouseNameLoader.h"
#include "TitleManager/Title.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(EU5World_CharacterManagerTests, skillsBecomeAbilities)
{
	EXPECT_EQ(40, EU5::CharacterManager::toAbility(8, 4));
	EXPECT_EQ(100, EU5::CharacterManager::toAbility(20, 10));
	EXPECT_EQ(100, EU5::CharacterManager::toAbility(40, 30)); // the great are no greater than 100
	EXPECT_EQ(0, EU5::CharacterManager::toAbility(-3, 0));	 // the drunk no worse than 0
}

TEST(EU5World_CharacterManagerTests, birthdaysMoveWithTheStart)
{
	EXPECT_EQ(date("1408.3.4"), EU5::CharacterManager::shiftDate(date("1290.3.4"), 118));
	EXPECT_EQ(date("1290.3.4"), EU5::CharacterManager::shiftDate(date("1290.3.4"), 0));
	EXPECT_EQ(date("1293.2.28"), EU5::CharacterManager::shiftDate(date("1292.2.29"), 1));
	EXPECT_EQ(date("1307.3.4"), EU5::CharacterManager::shiftDate(date("1370.3.4"), -63)); // and back, for saves from after it
}

TEST(EU5World_CharacterManagerTests, keysAreLowercaseAndPlain)
{
	EXPECT_EQ("birger", EU5::CharacterManager::sanitizeKey("Birger"));
	EXPECT_EQ("jean_baptiste", EU5::CharacterManager::sanitizeKey("Jean-Baptiste"));
	EXPECT_EQ("lfgifu", EU5::CharacterManager::sanitizeKey("\xC3\x86lfgifu"));
	EXPECT_EQ("", EU5::CharacterManager::sanitizeKey("\xC3\x86"));
}

namespace
{
std::shared_ptr<EU5::Country> makeRealm(const std::string& tag, const std::shared_ptr<CK3::Character>& ruler)
{
	std::stringstream titleInput("key=k_" + tag);
	auto title = std::make_shared<CK3::Title>(titleInput, ruler->getID(), commonItems::Color::Factory());
	title->setHolder(ruler);
	auto country = std::make_shared<EU5::Country>(tag);
	country->setSourceTitle(title);
	return country;
}

std::shared_ptr<EU5::Character> findCharacter(const std::vector<std::shared_ptr<EU5::Character>>& characters, const std::string& key)
{
	for (const auto& character: characters)
		if (character->getKey() == key)
			return character;
	return nullptr;
}
} // namespace

TEST(EU5World_CharacterManagerTests, aRulersParentsAndLivingChildrenComeAlong)
{
	// King Alfonso of Castile, son of the late Sancho and of Maria. His son Fernando lives, his son Enrique died young, and his son
	// Pedro rules Portugal. Nobody else of the court comes along.
	std::stringstream input;
	input << "1={ first_name=\"Sancho\" birth=1250.1.1 family_data={ child={ 10 } } dead_data={ date=1295.4.25 } }\n";
	input << "2={ first_name=\"Maria\" birth=1260.1.1 female=yes family_data={ child={ 10 } } }\n";
	input << "10={ first_name=\"Alfonso\" birth=1285.1.1 family_data={ child={ 20 21 22 } } }\n";
	input << "20={ first_name=\"Fernando\" birth=1310.1.1 }\n";
	input << "21={ first_name=\"Enrique\" birth=1312.1.1 dead_data={ date=1315.1.1 } }\n";
	input << "22={ first_name=\"Pedro\" birth=1305.1.1 }\n";
	input << "30={ first_name=\"Courtier\" birth=1290.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CAS", makeRealm("CAS", ck3Characters.getCharacter(10))},
		 {"POR", makeRealm("POR", ck3Characters.getCharacter(22))}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	const EU5::RegionManager regionManager;
	const EU5::EU5LocalizationLoader localizations;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, regionManager, localizations, date("1326.1.1"), date("1326.1.1"));
	characterManager.importFamilies(countries, ck3Characters, cultureManager, traitMapper, regionManager, localizations, date("1326.1.1"), date("1326.1.1"));

	std::vector<std::string> keys;
	for (const auto& character: characterManager.getCharacters())
		keys.emplace_back(character->getKey());
	EXPECT_THAT(keys, testing::UnorderedElementsAre("ck3_1", "ck3_2", "ck3_10", "ck3_20", "ck3_22"));

	const auto& sancho = findCharacter(characterManager.getCharacters(), "ck3_1");
	ASSERT_TRUE(sancho);
	EXPECT_EQ(date("1295.4.25"), sancho->getDetails().deathDate);
	const auto& alfonso = findCharacter(characterManager.getCharacters(), "ck3_10");
	ASSERT_TRUE(alfonso);
	EXPECT_EQ("ck3_1", alfonso->getDetails().father);
	EXPECT_EQ("ck3_2", alfonso->getDetails().mother);
	EXPECT_EQ("ck3_10", findCharacter(characterManager.getCharacters(), "ck3_20")->getDetails().father);
	const auto& pedro = findCharacter(characterManager.getCharacters(), "ck3_22");
	EXPECT_EQ("ck3_10", pedro->getDetails().father);
	EXPECT_EQ("POR", pedro->getDetails().tag); // he came as Portugal's king, not as Castile's prince.
}

TEST(EU5World_CharacterManagerTests, cadetBranchesJoinTheirDynastysMainHouse)
{
	// EU5 has no cadet branches: the dukes of Opava and Raciborz are Piasts there, and the Piasts are at home where the head of their
	// main line, King Boleslaw, rules. Bob's house founded a dynasty of its own.
	std::stringstream dynastyInput;
	dynastyInput << "dynasty_house={\n";
	dynastyInput << "\t1590={ localized_name=\"Piast\" dynasty=1590 head_of_house=4 }\n";
	dynastyInput << "\t50000={ localized_name=\"Piast-Opava\" dynasty=1590 parent_dynasty_house=1590 }\n";
	dynastyInput << "\t50001={ localized_name=\"Piast-Raciborz\" dynasty=1590 parent_dynasty_house=50000 }\n";
	dynastyInput << "\t60000={ localized_name=\"Bobsons\" dynasty=2 }\n";
	dynastyInput << "}\n";
	dynastyInput << "dynasties={ 1590={ key=699 } 2={ key=5 } }\n";
	CK3::DynastyManager dynastyManager;
	dynastyManager.loadDynasties(dynastyInput);
	dynastyManager.linkDynasties();
	dynastyManager.localizeHouses(CK3::LocalizationLoader(), CK3::HouseNameLoader());

	std::stringstream input;
	input << "1={ first_name=\"Mieszko\" birth=1100.1.1 }\n";
	input << "2={ first_name=\"Wladyslaw\" birth=1105.1.1 }\n";
	input << "3={ first_name=\"Bob\" birth=1110.1.1 }\n";
	input << "4={ first_name=\"Boleslaw\" birth=1090.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	ck3Characters.getCharacter(1)->setHouse(dynastyManager.getHouse(50000));
	ck3Characters.getCharacter(2)->setHouse(dynastyManager.getHouse(50001));
	ck3Characters.getCharacter(3)->setHouse(dynastyManager.getHouse(60000));
	ck3Characters.getCharacter(4)->setHouse(dynastyManager.getHouse(1590));
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"OPA", makeRealm("OPA", ck3Characters.getCharacter(1))},
		 {"RAC", makeRealm("RAC", ck3Characters.getCharacter(2))},
		 {"BOB", makeRealm("BOB", ck3Characters.getCharacter(3))},
		 {"POL", makeRealm("POL", ck3Characters.getCharacter(4))}};
	countries.at("OPA")->getDetails().capital = "opava"; // met first, but Boleslaw is the head
	countries.at("POL")->getDetails().capital = "krakow";
	countries.at("RAC")->getDetails().capital = "raciborz";

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));

	EXPECT_EQ("ck3_house_1590", findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().dynasty);
	EXPECT_EQ("ck3_house_1590", findCharacter(characterManager.getCharacters(), "ck3_2")->getDetails().dynasty);
	EXPECT_EQ("ck3_house_60000", findCharacter(characterManager.getCharacters(), "ck3_3")->getDetails().dynasty);
	EXPECT_EQ(2, characterManager.getDynasties().size());
	EXPECT_EQ("ck3_house_1590", findCharacter(characterManager.getCharacters(), "ck3_4")->getDetails().dynasty);
	EXPECT_EQ("Piast", characterManager.getLocalizations().at("ck3_house_1590").at("english"));
	const auto& piasts = std::ranges::find(characterManager.getDynasties(), "ck3_house_1590", &EU5::Dynasty::key);
	ASSERT_NE(piasts, characterManager.getDynasties().end());
	EXPECT_EQ("krakow", piasts->home);
}

TEST(EU5World_CharacterManagerTests, aRulerWhoIsAlsoAnotherRealmsHeirComesFromTheirOwnRealm)
{
	// Tomasz rules Poland and is heir to Brittany, whose tag comes first. He is still born in his own capital, Poznan, and his
	// Piasts are at home there, not in Brittany.
	std::stringstream dynastyInput;
	dynastyInput << "dynasty_house={ 1590={ localized_name=\"Piast\" dynasty=1590 head_of_house=2 } }\n";
	dynastyInput << "dynasties={ 1590={ key=699 } }\n";
	CK3::DynastyManager dynastyManager;
	dynastyManager.loadDynasties(dynastyInput);
	dynastyManager.linkDynasties();
	dynastyManager.localizeHouses(CK3::LocalizationLoader(), CK3::HouseNameLoader());

	std::stringstream input;
	input << "1={ first_name=\"Alain\" birth=1080.1.1 }\n";
	input << "2={ first_name=\"Tomasz\" birth=1091.1.30 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	ck3Characters.getCharacter(2)->setHouse(dynastyManager.getHouse(1590));
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"BRI", makeRealm("BRI", ck3Characters.getCharacter(1))},
		 {"POL", makeRealm("POL", ck3Characters.getCharacter(2))}};
	countries.at("BRI")->getDetails().capital = "vannes";
	countries.at("BRI")->getSourceTitle()->setHeirs({ck3Characters.getCharacter(2)});
	countries.at("POL")->getDetails().capital = "poznan";

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));

	EXPECT_EQ("ck3_2", countries.at("BRI")->getDetails().heir);
	EXPECT_EQ("ck3_2", countries.at("POL")->getDetails().ruler);
	const auto& tomasz = findCharacter(characterManager.getCharacters(), "ck3_2");
	EXPECT_EQ("poznan", tomasz->getDetails().birthLocation);
	EXPECT_EQ("POL", tomasz->getDetails().tag);
	ASSERT_EQ(1, characterManager.getDynasties().size());
	EXPECT_EQ("poznan", characterManager.getDynasties().front().home);
}

TEST(EU5World_CharacterManagerTests, parentsAreWrittenBeforeTheirChildren)
{
	const auto son = std::make_shared<EU5::Character>("son");
	son->getDetails().father = "father";
	const auto father = std::make_shared<EU5::Character>("father");
	father->getDetails().mother = "grandmother";
	const auto grandmother = std::make_shared<EU5::Character>("grandmother");
	const auto stranger = std::make_shared<EU5::Character>("stranger");
	stranger->getDetails().father = "somebody_not_here";

	std::vector<std::string> keys;
	for (const auto& character: EU5::CharacterManager::orderParentsFirst({son, stranger, father, grandmother}))
		keys.emplace_back(character->getKey());

	EXPECT_THAT(keys, testing::ElementsAre("grandmother", "father", "son", "stranger"));
}

TEST(EU5World_CharacterManagerTests, ownGrandfathersDoNotLoopForever)
{
	const auto first = std::make_shared<EU5::Character>("first");
	first->getDetails().father = "second";
	const auto second = std::make_shared<EU5::Character>("second");
	second->getDetails().father = "first";

	EXPECT_EQ(2, EU5::CharacterManager::orderParentsFirst({first, second}).size());
}

TEST(EU5World_CharacterManagerTests, rulerTraitsComeWithTheYearsOfTheReign)
{
	EXPECT_EQ(0, EU5::CharacterManager::rulerTraitSlots(date("1326.6.1"), date("1327.1.1")));
	EXPECT_EQ(1, EU5::CharacterManager::rulerTraitSlots(date("1320.1.1"), date("1327.1.1")));
	EXPECT_EQ(2, EU5::CharacterManager::rulerTraitSlots(date("1310.1.1"), date("1327.1.1")));
	EXPECT_EQ(3, EU5::CharacterManager::rulerTraitSlots(date("1290.1.1"), date("1327.1.1")));
}

TEST(EU5World_CharacterManagerTests, onlyTheRulerHasRulerTraitsAndThenAsManyAsTheReignAllows)
{
	// Alfonso has held Castile for twelve years: two traits of his three. His wife Maria is brave too, but she doesn't rule.
	std::stringstream input;
	input << "10={ first_name=\"Alfonso\" birth=1285.1.1 traits={ 0 1 2 } family_data={ primary_spouse=11 } }\n";
	input << "11={ first_name=\"Maria\" birth=1290.1.1 female=yes traits={ 0 } family_data={ primary_spouse=10 } }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	ck3Characters.getCharacter(10)->setTraits({"brave", "just", "diligent"});
	ck3Characters.getCharacter(11)->setTraits({"brave"});
	ck3Characters.getCharacter(10)->setSpouse(ck3Characters.getCharacter(11));
	std::stringstream titleInput("key=k_castile date=1314.1.1");
	auto title = std::make_shared<CK3::Title>(titleInput, 1, commonItems::Color::Factory());
	title->setHolder(ck3Characters.getCharacter(10));
	auto castile = std::make_shared<EU5::Country>("CAS");
	castile->setSourceTitle(title);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CAS", castile}};

	std::stringstream traitRules("ruler = { conqueror = { brave = 5 } just_ruler = { just = 5 } industrious = { diligent = 3 } }");
	mappers::TraitMapper traitMapper;
	traitMapper.loadMappingRules(traitRules);
	EU5::CultureManager cultureManager;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));

	EXPECT_EQ(date("1314.1.1"), castile->getDetails().reignStart);
	EXPECT_THAT(findCharacter(characterManager.getCharacters(), "ck3_10")->getDetails().rulerTraits, testing::ElementsAre("conqueror", "just_ruler"));
	EXPECT_TRUE(findCharacter(characterManager.getCharacters(), "ck3_11")->getDetails().rulerTraits.empty());
}

TEST(EU5World_CharacterManagerTests, aReignMovesWithTheStartLikeBirthdays)
{
	// An Invictus king, born in year -20, crowned in year 1, saved in year 3 and started in 1337: crowned in 1335.
	EXPECT_EQ(date("1335.6.1"), EU5::CharacterManager::pickReignStart(date("1.6.1"), date("-20.1.1"), 1334, date("1337.4.1")));
}

TEST(EU5World_CharacterManagerTests, aReignStartsNoEarlierThanBirthAndBeforeTheGameStarts)
{
	// A broken save crowning a king before his birth; a title acquired after the date the game starts at.
	EXPECT_EQ(date("1300.1.1"), EU5::CharacterManager::pickReignStart(date("1290.1.1"), date("1300.1.1"), 0, date("1337.4.1")));
	EXPECT_EQ(date("1337.3.31"), EU5::CharacterManager::pickReignStart(date("1340.1.1"), date("1300.1.1"), 0, date("1337.4.1")));
	EXPECT_EQ(date("1337.3.31"), EU5::CharacterManager::pickReignStart(date("1337.4.1"), date("1300.1.1"), 0, date("1337.4.1"))); // crowned today
}

TEST(EU5World_CharacterManagerTests, datesMoveByTheYearsBetweenTheSaveAndTheStart)
{
	EXPECT_EQ(137, EU5::CharacterManager::yearShift(date("1200.6.1"), date("1337.4.1"))); // an early save: forward
	EXPECT_EQ(-63, EU5::CharacterManager::yearShift(date("1400.6.1"), date("1337.4.1"))); // a late save: back
	EXPECT_EQ(0, EU5::CharacterManager::yearShift(date("1400.6.1"), date("1400.6.1")));	  // started on the save's date: not at all
}

TEST(EU5World_CharacterManagerTests, aSaveFromAfterTheStartKeepsEveryonesAge)
{
	// A save from 1400 started in 1337. King Alfonso, 30, has ruled Castile for ten years; his son Fernando is 5; his father
	// Sancho died twenty years ago. Everyone moves back 63 years: nobody is a child who wasn't, or born after the game starts.
	std::stringstream input;
	input << "1={ first_name=\"Sancho\" birth=1340.1.1 family_data={ child={ 10 } } dead_data={ date=1380.4.25 } }\n";
	input << "10={ first_name=\"Alfonso\" birth=1370.1.1 family_data={ child={ 20 } } }\n";
	input << "20={ first_name=\"Fernando\" birth=1395.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	std::stringstream titleInput("key=k_castile date=1390.1.1");
	auto title = std::make_shared<CK3::Title>(titleInput, 1, commonItems::Color::Factory());
	title->setHolder(ck3Characters.getCharacter(10));
	auto castile = std::make_shared<EU5::Country>("CAS");
	castile->setSourceTitle(title);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CAS", castile}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1400.6.1"), date("1337.4.1"));
	characterManager.importFamilies(countries, ck3Characters, cultureManager, traitMapper, {}, {}, date("1400.6.1"), date("1337.4.1"));

	EXPECT_EQ(date("1307.1.1"), findCharacter(characterManager.getCharacters(), "ck3_10")->getDetails().birthDate);
	EXPECT_EQ(date("1327.1.1"), castile->getDetails().reignStart);
	EXPECT_EQ(date("1332.1.1"), findCharacter(characterManager.getCharacters(), "ck3_20")->getDetails().birthDate);
	EXPECT_EQ(date("1277.1.1"), findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().birthDate);
	EXPECT_EQ(date("1317.4.25"), findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().deathDate);
}

TEST(EU5World_CharacterManagerTests, nobodyIsBornOrDiesAfterTheGameStarts)
{
	// A 1400.6.1 save started on 1337.4.1: a baby of 1400.5.1 would be born on 1337.5.1, a month into the game. Born the day
	// before it starts instead. The same for one who died last month, and for an early save started late.
	EXPECT_EQ(date("1337.3.31"), EU5::CharacterManager::shiftBeforeStart(date("1400.5.1"), -63, date("1337.4.1")));
	EXPECT_EQ(date("1337.3.31"), EU5::CharacterManager::shiftBeforeStart(date("1200.5.1"), 137, date("1337.4.1")));
	EXPECT_EQ(date("1337.2.1"), EU5::CharacterManager::shiftBeforeStart(date("1400.2.1"), -63, date("1337.4.1"))); // earlier ones move as they are
}

TEST(EU5World_CharacterManagerTests, regnalNumbersCountEarlierHoldersOfTheName)
{
	// Erik, Knut, Erik, Erik again (one man, twice), Sverker, Erik: the last is the third Erik, not the fourth.
	EXPECT_THAT(EU5::CharacterManager::pickRegnalNumbers(
						 {{1, "name_eric"}, {2, "name_canute"}, {3, "name_eric"}, {3, "name_eric"}, {4, "name_sverker"}, {5, "name_eric"}}),
		 testing::ElementsAre(1, 1, 2, 2, 1, 3));
}

TEST(EU5World_CharacterManagerTests, onlyMonarchiesAndTheocraciesNumberTheirRulers)
{
	EXPECT_TRUE(EU5::CharacterManager::usesRegnalNumbers("monarchy"));
	EXPECT_TRUE(EU5::CharacterManager::usesRegnalNumbers("theocracy"));
	EXPECT_FALSE(EU5::CharacterManager::usesRegnalNumbers("republic"));
	EXPECT_FALSE(EU5::CharacterManager::usesRegnalNumbers("tribe"));
	EXPECT_FALSE(EU5::CharacterManager::usesRegnalNumbers("steppe_horde"));
}

namespace
{
std::shared_ptr<EU5::Country> makeRealmWithHistory(const std::string& tag,
	 const std::string& governmentType,
	 const CK3::CharacterManager& ck3Characters,
	 const std::vector<std::pair<date, long long>>& history,
	 const long long rulerID)
{
	std::stringstream titleInput("key=k_" + tag + " date=1300.1.1");
	auto title = std::make_shared<CK3::Title>(titleInput, rulerID, commonItems::Color::Factory());
	std::vector<std::pair<date, std::shared_ptr<CK3::Character>>> linkedHistory;
	for (const auto& [theDate, holderID]: history)
		linkedHistory.emplace_back(theDate, ck3Characters.getCharacter(holderID)); // nullptr for the lost and the destroyed
	title->setHolderHistory(linkedHistory);
	title->setHolder(ck3Characters.getCharacter(rulerID));
	auto country = std::make_shared<EU5::Country>(tag);
	country->setSourceTitle(title);
	country->getDetails().governmentType = governmentType;
	return country;
}
} // namespace

TEST(EU5World_CharacterManagerTests, kingsAreNumberedByTheirTitlesHistory)
{
	// Sweden: Erik, Knut, a king lost to the save, Erik, and now Erik again, the third Erik we know of. Novgorod, a republic,
	// had two Yaroslavs as well, but republics don't number their posadniks.
	std::stringstream input;
	input << "1={ first_name=\"Erik\" dead_data={ date=1200.1.1 } }\n";
	input << "2={ first_name=\"Knut\" dead_data={ date=1210.1.1 } }\n";
	input << "3={ first_name=\"Erik\" dead_data={ date=1250.1.1 } }\n";
	input << "4={ first_name=\"Erik\" }\n";
	input << "10={ first_name=\"Yaroslav\" dead_data={ date=1250.1.1 } }\n";
	input << "11={ first_name=\"Yaroslav\" }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{
		 {"SWE",
			  makeRealmWithHistory("SWE",
					"monarchy",
					ck3Characters,
					{{date("1180.1.1"), 1}, {date("1200.1.1"), 2}, {date("1210.1.1"), 99}, {date("1222.1.1"), 3}, {date("1250.1.1"), 4}},
					4)},
		 {"NOV", makeRealmWithHistory("NOV", "republic", ck3Characters, {{date("1230.1.1"), 10}, {date("1250.1.1"), 11}}, 11)}};

	std::stringstream eu5Loc;
	eu5Loc << "l_english:\n name_erik: \"Erik\"\n";
	EU5::EU5LocalizationLoader eu5Localizations;
	eu5Localizations.loadLocalizations(eu5Loc);
	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, eu5Localizations, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, eu5Localizations, date("1326.1.1"), date("1326.1.1"));

	const auto& sweden = countries.at("SWE")->getDetails();
	EXPECT_EQ(3, sweden.regnalNumber);
	EXPECT_THAT(sweden.regnalNumbers, testing::UnorderedElementsAre(testing::Pair("name_erik", 3), testing::Pair("ck3_name_knut", 1)));
	const auto& novgorod = countries.at("NOV")->getDetails();
	EXPECT_FALSE(novgorod.regnalNumber);
	EXPECT_TRUE(novgorod.regnalNumbers.empty());
}

TEST(EU5World_CharacterManagerTests, aTitleCreatedAnewEndsWithItsCurrentHolder)
{
	// Destroyed under Erik, created again by Knut, who isn't in the history yet; and Erik twice in a row is one reign.
	std::stringstream input;
	input << "1={ first_name=\"Erik\" }\n";
	input << "2={ first_name=\"Knut\" }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	std::stringstream titleInput("key=k_sweden date=1311.9.8");
	CK3::Title title(titleInput, 1, commonItems::Color::Factory());
	title.setHolderHistory({{date("1280.1.1"), ck3Characters.getCharacter(1)}, {date("1290.1.1"), ck3Characters.getCharacter(1)}, {date("1308.4.21"), nullptr}});
	title.setHolder(ck3Characters.getCharacter(2));

	const auto& reigns = EU5::CharacterManager::getReigns(title);

	ASSERT_EQ(3, reigns.size());
	EXPECT_EQ(date("1280.1.1"), reigns[0].first);
	EXPECT_EQ(1, reigns[0].second->getID());
	EXPECT_FALSE(reigns[1].second);
	EXPECT_EQ(date("1311.9.8"), reigns[2].first);
	EXPECT_EQ(2, reigns[2].second->getID());
}

TEST(EU5World_CharacterManagerTests, formerRulersComeAlongWithTheirReigns)
{
	// Sweden, saved in 1326 and started in 1337: Erik (1180-1200), Knut (1200-1210), someone lost to the save (1210-1222), Erik
	// the younger (1222-1240), the title destroyed until Knut's son Magnus took it up in 1245 and lost it to Birger in 1250.
	// Magnus came back in 1260 and reigns still. Everything moves eleven years on; the dead stay dead, and Birger, deposed, lives.
	std::stringstream input;
	input << "1={ first_name=\"Erik\" birth=1150.1.1 dead_data={ date=1200.1.1 } }\n";
	input << "2={ first_name=\"Knut\" birth=1170.1.1 dead_data={ date=1210.1.1 } }\n";
	input << "3={ first_name=\"Erik\" birth=1190.1.1 dead_data={ date=1240.1.1 } }\n";
	input << "4={ first_name=\"Magnus\" birth=1230.1.1 }\n";
	input << "5={ first_name=\"Birger\" birth=1220.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"SWE",
		 makeRealmWithHistory("SWE",
			  "monarchy",
			  ck3Characters,
			  {{date("1180.1.1"), 1},
					{date("1200.1.1"), 2},
					{date("1210.1.1"), 99},
					{date("1222.1.1"), 3},
					{date("1240.1.1"), 0},
					{date("1245.1.1"), 4},
					{date("1250.1.1"), 5},
					{date("1260.1.1"), 4}},
			  4)}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1337.4.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1326.1.1"), date("1337.4.1"));

	std::vector<std::tuple<std::string, date, date, std::optional<int>>> terms;
	for (const auto& term: countries.at("SWE")->getDetails().pastRulerTerms)
		terms.emplace_back(term.character, term.startDate, term.endDate, term.regnalNumber);
	EXPECT_THAT(terms,
		 testing::ElementsAre(std::tuple("ck3_1", date("1191.1.1"), date("1211.1.1"), 1),
			  std::tuple("ck3_2", date("1211.1.1"), date("1221.1.1"), 1),
			  std::tuple("ck3_3", date("1233.1.1"), date("1251.1.1"), 2),
			  std::tuple("ck3_4", date("1256.1.1"), date("1261.1.1"), 1),
			  std::tuple("ck3_5", date("1261.1.1"), date("1271.1.1"), 1)));
	EXPECT_EQ(1, countries.at("SWE")->getDetails().regnalNumber); // Magnus is still the first Magnus.
	EXPECT_EQ(date("1211.1.1"), findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().deathDate);
	EXPECT_FALSE(findCharacter(characterManager.getCharacters(), "ck3_5")->getDetails().deathDate);
	EXPECT_EQ(5, characterManager.getCharacters().size());
}

TEST(EU5World_CharacterManagerTests, republicsKeepTheirPastRulersUnnumbered)
{
	std::stringstream input;
	input << "10={ first_name=\"Yaroslav\" birth=1200.1.1 dead_data={ date=1250.1.1 } }\n";
	input << "11={ first_name=\"Yaroslav\" birth=1220.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{
		 {"NOV", makeRealmWithHistory("NOV", "republic", ck3Characters, {{date("1230.1.1"), 10}, {date("1250.1.1"), 11}}, 11)}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1326.1.1"), date("1326.1.1"));

	const auto& terms = countries.at("NOV")->getDetails().pastRulerTerms;
	ASSERT_EQ(1, terms.size());
	EXPECT_EQ("ck3_10", terms[0].character);
	EXPECT_FALSE(terms[0].regnalNumber);
}

TEST(EU5World_CharacterManagerTests, aReignOlderThanTheCalendarIsDropped)
{
	// A 1453 save started in 1337 moves everything back 116 years. A king of the year 50 would reign in the year -66.
	std::stringstream input;
	input << "1={ first_name=\"Ancient\" birth=20.1.1 dead_data={ date=90.1.1 } }\n";
	input << "2={ first_name=\"Recent\" birth=1400.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{
		 {"ROM", makeRealmWithHistory("ROM", "monarchy", ck3Characters, {{date("50.1.1"), 1}, {date("1440.1.1"), 2}}, 2)}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1453.1.1"), date("1337.4.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1453.1.1"), date("1337.4.1"));

	EXPECT_TRUE(countries.at("ROM")->getDetails().pastRulerTerms.empty());
	EXPECT_EQ(1, characterManager.getCharacters().size());
}

TEST(EU5World_CharacterManagerTests, formerRulersBringNoCulturesAlongThatNobodyLivingHas)
{
	// The Khazar khagan of old would make a Khazar culture for himself alone. He is counted a Cuman, as the country is.
	std::stringstream languageRules("link = { eu5 = turkic_language ck3 = language_turkic }");
	mappers::LanguageMapper languageMapper;
	languageMapper.loadMappingRules(languageRules);
	std::stringstream heritageRules("link = { heritage = heritage_turkic eu5 = turkic_group }");
	mappers::HeritageMapper heritageMapper;
	heritageMapper.loadMappingRules(heritageRules);
	std::stringstream eu5Cultures("uyghur = { language = turkic_language tags = { turkic_gfx } culture_groups = { turkic_group } }");
	EU5::CultureLoader cultureLoader;
	cultureLoader.loadCultures(eu5Cultures, commonItems::Color::Factory());
	EU5::CultureManager cultureManager;
	cultureManager.loadMappers({}, {}, languageMapper, heritageMapper);
	cultureManager.loadEU5Cultures(cultureLoader);

	std::stringstream input;
	input << "1={ first_name=\"Bulan\" birth=700.1.1 dead_data={ date=760.1.1 } }\n";
	input << "2={ first_name=\"Konchak\" birth=1290.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	std::stringstream khazarInput("culture_template=khazar name=khazar language=language_turkic heritage=heritage_turkic");
	ck3Characters.getCharacter(1)->setCulture(std::make_shared<CK3::Culture>(khazarInput, 3, commonItems::Color::Factory()));
	const auto& country = makeRealmWithHistory("CUM", "steppe_horde", ck3Characters, {{date("730.1.1"), 1}, {date("1320.1.1"), 2}}, 2);
	country->getDetails().capital = "sarkel";
	country->getDetails().culture = "cuman";
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"CUM", country}};

	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1326.1.1"), date("1326.1.1"));

	EXPECT_EQ("cuman", findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().culture);
	EXPECT_TRUE(cultureManager.getNewCultures().empty());
}

TEST(EU5World_CharacterManagerTests, aReignOfNoDaysIsNoReign)
{
	// Carloman held the title in the morning and Pepin by the evening. Carloman still counts as a Carloman.
	std::stringstream input;
	input << "1={ first_name=\"Carloman\" birth=700.1.1 dead_data={ date=760.1.1 } }\n";
	input << "2={ first_name=\"Pepin\" birth=710.1.1 dead_data={ date=768.1.1 } }\n";
	input << "3={ first_name=\"Carloman\" birth=1290.1.1 }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{
		 {"FRA", makeRealmWithHistory("FRA", "monarchy", ck3Characters, {{date("751.1.1"), 1}, {date("751.1.1"), 2}, {date("768.1.1"), 3}}, 3)}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1326.1.1"), date("1326.1.1"));

	const auto& terms = countries.at("FRA")->getDetails().pastRulerTerms;
	ASSERT_EQ(1, terms.size());
	EXPECT_EQ("ck3_2", terms[0].character);
	EXPECT_EQ(2, countries.at("FRA")->getDetails().regnalNumber);
	EXPECT_FALSE(findCharacter(characterManager.getCharacters(), "ck3_1"));
}

TEST(EU5World_CharacterManagerTests, popesAreNumberedByTheNameTheyTook)
{
	// Guido reigned as John, Pietro as Sixtus, Lino as Zosimus, whom EU5 doesn't know; and Mats, pope now, is John again: John II.
	std::stringstream input;
	input << "1={ first_name=\"Guido\" regnal_name=\"Ioannes_regnal\" dead_data={ date=1290.1.1 } }\n";
	input << "2={ first_name=\"Pietro\" regnal_name=\"Sixtus\" dead_data={ date=1300.1.1 } }\n";
	input << "3={ first_name=\"Lino\" regnal_name=\"Zosimus_regnal\" dead_data={ date=1310.1.1 } }\n";
	input << "4={ first_name=\"Mats\" regnal_name=\"Ioannes_regnal\" }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	std::stringstream ck3Loc;
	ck3Loc << "l_english:\n Zosimus_regnal:0 \"Zosimus\"\n";
	std::stringstream ck3FrenchLoc;
	ck3FrenchLoc << "l_french:\n Zosimus_regnal:0 \"Zosime\"\n";
	CK3::LocalizationLoader ck3Localizations;
	ck3Localizations.loadLocalizations(ck3Loc);
	ck3Localizations.loadLocalizations(ck3FrenchLoc);
	ck3Characters.localizeRegnalNames(ck3Localizations);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{{"PAP",
		 makeRealmWithHistory("PAP",
			  "theocracy",
			  ck3Characters,
			  {{date("1280.1.1"), 1}, {date("1290.1.1"), 2}, {date("1300.1.1"), 3}, {date("1310.1.1"), 4}},
			  4)}};

	std::stringstream eu5Loc;
	eu5Loc << "l_english:\n name_john: \"John\"\n name_sixtus: \"Sixtus\"\n";
	EU5::EU5LocalizationLoader eu5Localizations;
	eu5Localizations.loadLocalizations(eu5Loc);
	std::stringstream mapperInput("link = { eu5 = name_john ck3 = Ioannes_regnal }");
	mappers::RegnalNameMapper regnalNameMapper;
	regnalNameMapper.loadMappingRules(mapperInput);
	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, eu5Localizations, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, regnalNameMapper, {}, eu5Localizations, date("1326.1.1"), date("1326.1.1"));

	const auto& papacy = countries.at("PAP")->getDetails();
	std::vector<std::pair<std::string, std::optional<int>>> pastPopes;
	for (const auto& term: papacy.pastRulerTerms)
		pastPopes.emplace_back(term.regnalName, term.regnalNumber);
	EXPECT_THAT(pastPopes, testing::ElementsAre(testing::Pair("name_john", 1), testing::Pair("name_sixtus", 1), testing::Pair("ck3_regnal_zosimus", 1)));
	EXPECT_EQ("name_john", papacy.regnalName);
	EXPECT_EQ(2, papacy.regnalNumber);
	EXPECT_THAT(papacy.regnalNumbers,
		 testing::UnorderedElementsAre(testing::Pair("name_john", 2), testing::Pair("name_sixtus", 1), testing::Pair("ck3_regnal_zosimus", 1)));
	EXPECT_THAT(characterManager.getLocalizations().at("ck3_regnal_zosimus"),
		 testing::UnorderedElementsAre(testing::Pair("english", "Zosimus"), testing::Pair("french", "Zosime")));
}

TEST(EU5World_CharacterManagerTests, aRegnalNameNobodyCanReadLeavesTheRulerTheirOwn)
{
	// Bob took a name with no localization anywhere. He stays Bob, and Bob I.
	std::stringstream input;
	input << "1={ first_name=\"Bob\" regnal_name=\"Nobody_regnal\" }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	const std::map<std::string, std::shared_ptr<EU5::Country>> countries{
		 {"PAP", makeRealmWithHistory("PAP", "theocracy", ck3Characters, {{date("1310.1.1"), 1}}, 1)}};

	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, {}, date("1326.1.1"), date("1326.1.1"));
	characterManager.importRulerHistory(countries, cultureManager, traitMapper, {}, {}, {}, date("1326.1.1"), date("1326.1.1"));

	const auto& papacy = countries.at("PAP")->getDetails();
	EXPECT_TRUE(papacy.regnalName.empty());
	EXPECT_EQ(1, papacy.regnalNumber);
	EXPECT_THAT(papacy.regnalNumbers, testing::ElementsAre(testing::Pair("ck3_name_bob", 1)));
}

TEST(EU5World_CharacterManagerTests, nicknamesAreEU5sOwnWhereItHasThemAndOursElsewhere)
{
	// Five kings: the Great (EU5 knows the key), the Old (EU5 knows it as the_old), the Honest (EU5 doesn't; CK3 says it in two
	// languages), the Lord of Banamba (built on the fly; only the save's text has it), and one who never earned a nickname.
	std::stringstream input;
	input << "1={ first_name=\"Charles\" nickname=nick_the_great }\n";
	input << "2={ first_name=\"Gorm\" nickname=nick_the_old }\n";
	input << "3={ first_name=\"Bob\" nickname=nick_the_honest }\n";
	input << "4={ first_name=\"Kanafa\" nickname=nick_the_lord_of_realm nickname_text=\"the Lord of Banamba\" }\n";
	input << "5={ first_name=\"Plain\" }\n";
	CK3::CharacterManager ck3Characters;
	ck3Characters.loadCharacters(input);
	ck3Characters.getCharacter(3)->setNicknames({{"english", "the Honest"}, {"french", "le Franc"}});
	std::map<std::string, std::shared_ptr<EU5::Country>> countries;
	for (const auto& [tag, id]: std::vector<std::pair<std::string, long long>>{{"FRA", 1}, {"DAN", 2}, {"ENG", 3}, {"MAL", 4}, {"POR", 5}})
		countries.emplace(tag, makeRealm(tag, ck3Characters.getCharacter(id)));

	std::stringstream eu5Loc;
	eu5Loc << "l_english:\n nick_the_great: \"the Great\"\n the_old: \"the Old\"\n";
	EU5::EU5LocalizationLoader eu5Localizations;
	eu5Localizations.loadLocalizations(eu5Loc);
	std::stringstream nicknameRules("link = { eu5 = the_old ck3 = nick_the_old }");
	mappers::NicknameMapper nicknameMapper;
	nicknameMapper.loadMappingRules(nicknameRules);
	EU5::CultureManager cultureManager;
	const mappers::TraitMapper traitMapper;
	EU5::CharacterManager characterManager;
	characterManager.loadMappers(nicknameMapper);
	characterManager.importRulers(countries, cultureManager, traitMapper, {}, eu5Localizations, date("1326.1.1"), date("1326.1.1"));

	EXPECT_EQ("nick_the_great", findCharacter(characterManager.getCharacters(), "ck3_1")->getDetails().nicknameKey);
	EXPECT_EQ("the_old", findCharacter(characterManager.getCharacters(), "ck3_2")->getDetails().nicknameKey);
	EXPECT_EQ("ck3_nick_the_honest", findCharacter(characterManager.getCharacters(), "ck3_3")->getDetails().nicknameKey);
	EXPECT_EQ("ck3_nickname_4", findCharacter(characterManager.getCharacters(), "ck3_4")->getDetails().nicknameKey);
	EXPECT_TRUE(findCharacter(characterManager.getCharacters(), "ck3_5")->getDetails().nicknameKey.empty());

	const auto& localizations = characterManager.getLocalizations();
	EXPECT_THAT(localizations.at("ck3_nick_the_honest"),
		 testing::UnorderedElementsAre(testing::Pair("english", "the Honest"), testing::Pair("french", "le Franc")));
	EXPECT_THAT(localizations.at("ck3_nickname_4"), testing::ElementsAre(testing::Pair("english", "the Lord of Banamba")));
	EXPECT_FALSE(localizations.contains("the_old")); // EU5's own needs nothing from us.
}
