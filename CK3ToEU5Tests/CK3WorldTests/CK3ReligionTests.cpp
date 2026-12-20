#include "ReligionManager/CK3ReligionManager.h"
#include "TitleManager/TitleManager.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
// Anonymised and trimmed from an 1178 save. Characters and counties follow rites; rites belong to faiths; faiths to religions.
std::stringstream religionInput()
{
	std::stringstream input;
	input << "religions={\n";
	input << "\t0={ religion_type=christianity_religion tag=\"christianity_religion\" family=rf_abrahamic faiths={ 14 15 } }\n";
	input << "\t1={ religion_type=akom_religion tag=\"akom_religion\" family=rf_pagan faiths={ 0 99 } }\n";
	input << "}\n";
	input << "great_holy_wars={ 100663296=none }\n";
	input << "holy_sites={\n";
	input << "\t0={ holy_site_type=jerusalem inventory={ holy_site_owner=0 equipped={ holy_relic_1=64 } artifacts={ 64 69 } } is_active=yes\n";
	input << "\t\ttotal_artifact_rarity=5 faiths={ 14 15 } barony=9139 }\n";
	input << "\t1={ holy_site_type=site_of_ancestors faiths={ 14 } barony=3480 }\n";
	input << "\t2={ faiths={ 14 } barony=1 }\n";
	input << "}\n";
	return input;
}

std::stringstream faithInput()
{
	std::stringstream input;
	input << "database={\n";
	input << "\t0={\n";
	input << "\t\tfaith_type=akom_pagan religion=1 main_rite=86\n";
	input << "\t\ttag=\"akom_pagan\" name=\"Akom\" adjective=\"Akom\" adherent=\"Akomist\" adherent_plural=\"Akomists\"\n";
	input << "\t\tcolor=rgb { 229 178 76 } icon=\"akanism\" religious_head=4294967295\n";
	input << "\t\ttenets={ { tenet=tenet_adorcism status=core } }\n";
	input << "\t\ttenet=tenet_adorcism\n";
	input << "\t\tdoctrine=pagan_hostility_doctrine doctrine=doctrine_monogamy\n";
	input << "\t}\n";
	input << "\t14={ faith_type=catholic religion=0 main_rite=0 holy_sites={ 0 1 } eminent_holy_sites={ 0 } tag=\"catholic\" name=\"Catholicism\" religious_head=500 }\n";
	input << "\t15={ template=orthodox religion=0 tag=\"orthodox\" religious_head=600 variables={ data={ { flag=has_been_reformed } } } }\n";
	input << "\t16={ tag=\"lost_faith\" religion=77 main_rite=77 }\n";
	input << "\t17=none\n";
	input << "}\n";
	return input;
}

std::stringstream riteInput()
{
	std::stringstream input;
	input << "database={\n";
	input << "\t0={\n";
	input << "\t\trite_type=roman_rite faith=14 founder=4294967295 head_of_rite=53886 origin_rite=4294967295\n";
	input << "\t\tdata={ tag=\"roman_rite\" name=\"Roman Rite\" adjective=\"Roman Rite\" color=rgb { 204 204 153 } tenet=tenet_dulia }\n";
	input << "\t}\n";
	input << "\t86={ rite_type=akom_rite faith=0 origin_rite=0 data={ name=\"Akom Rite\" } }\n";
	input << "\t87={ rite_type=orphan_rite faith=88 }\n";
	input << "}\n";
	return input;
}

struct LoadedReligions
{
	CK3::ReligionManager manager;
	LoadedReligions()
	{
		auto religions = religionInput();
		auto faiths = faithInput();
		auto rites = riteInput();
		manager.loadReligions(religions);
		manager.loadFaiths(faiths, commonItems::Color::Factory());
		manager.loadRites(rites, commonItems::Color::Factory());
	}
};
} // namespace

TEST(CK3World_ReligionTests, religionsCanBeLoaded)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;

	EXPECT_EQ(2, manager.getReligions().size());
	const auto& christianity = manager.getReligion(0);
	ASSERT_TRUE(christianity);
	EXPECT_EQ("christianity_religion", christianity->getName());
	EXPECT_EQ("rf_abrahamic", christianity->getFamily());
	EXPECT_THAT(christianity->getFaithIDs(), testing::ElementsAre(14, 15));
}

TEST(CK3World_ReligionTests, faithsCanBeLoaded)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;

	EXPECT_EQ(4, manager.getFaiths().size());
	const auto& akom = manager.getFaith(0);
	ASSERT_TRUE(akom);
	EXPECT_EQ("akom_pagan", akom->getName());
	EXPECT_EQ("akom_pagan", akom->getTemplate());
	EXPECT_EQ("Akom", akom->getCustomName());
	EXPECT_EQ("Akomist", akom->getAdherent());
	EXPECT_EQ("Akomists", akom->getAdherentPlural());
	EXPECT_EQ("akanism", akom->getIcon());
	EXPECT_EQ("= rgb { 229 178 76 }", akom->getColor()->outputRgb());
	EXPECT_THAT(akom->getDoctrines(), testing::ElementsAre("tenet_adorcism", "pagan_hostility_doctrine", "doctrine_monogamy"));
	EXPECT_EQ(1, akom->getReligionID());
	EXPECT_EQ(86, akom->getMainRiteID());
	EXPECT_FALSE(akom->getReligiousHeadID()); // 4294967295 is nobody.
	EXPECT_FALSE(akom->isReformed());

	EXPECT_EQ("orthodox", manager.getFaith(15)->getTemplate());
	EXPECT_TRUE(manager.getFaith(15)->isReformed());
	EXPECT_FALSE(manager.getFaith(17));
}

TEST(CK3World_ReligionTests, ritesCanBeLoaded)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;

	EXPECT_EQ(3, manager.getRites().size());
	const auto& roman = manager.getRite(0);
	ASSERT_TRUE(roman);
	EXPECT_EQ("roman_rite", roman->getName());
	EXPECT_EQ("roman_rite", roman->getTemplate());
	EXPECT_EQ("Roman Rite", roman->getCustomName());
	EXPECT_EQ("= rgb { 204 204 153 }", roman->getColor()->outputRgb());
	EXPECT_THAT(roman->getDoctrines(), testing::ElementsAre("tenet_dulia"));
	EXPECT_EQ(14, roman->getFaithID());
	EXPECT_EQ(53886, roman->getHeadOfRiteID());
	EXPECT_FALSE(roman->getOriginRiteID());

	// A rite with no tag in data goes by its type.
	EXPECT_EQ("akom_rite", manager.getRite(86)->getName());
	EXPECT_EQ(0, manager.getRite(86)->getOriginRiteID());
}

TEST(CK3World_ReligionTests, everythingLinksBothWaysAndDanglingIDsAreDropped)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;
	manager.linkFaithsIntoReligions();
	manager.linkReligionsIntoFaiths();
	manager.linkFaithsIntoRites();
	manager.linkRitesIntoFaiths();

	// Akom religion lists faith 99 which doesn't exist; it's dropped with a warning.
	EXPECT_EQ(1, manager.getReligion(1)->getFaiths().size());
	EXPECT_EQ(2, manager.getReligion(0)->getFaiths().size());

	ASSERT_TRUE(manager.getFaith(14)->getReligion());
	EXPECT_EQ("christianity_religion", manager.getFaith(14)->getReligion()->getName());
	ASSERT_TRUE(manager.getFaith(14)->getMainRite());
	EXPECT_EQ("roman_rite", manager.getFaith(14)->getMainRite()->getName());
	EXPECT_FALSE(manager.getFaith(16)->getReligion());
	EXPECT_FALSE(manager.getFaith(16)->getMainRite());

	// A rite's faith is its parent, and the religion is above that.
	ASSERT_TRUE(manager.getRite(0)->getFaith());
	EXPECT_EQ("catholic", manager.getRite(0)->getFaith()->getName());
	ASSERT_TRUE(manager.getRite(0)->getReligion());
	EXPECT_EQ("christianity_religion", manager.getRite(0)->getReligion()->getName());
	EXPECT_FALSE(manager.getRite(87)->getFaith());
	EXPECT_FALSE(manager.getRite(87)->getReligion());
}

TEST(CK3World_ReligionTests, religiousHeadsAreLinkedByTitle)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;
	std::stringstream titleInput;
	titleInput << "landed_titles={ 500={ key=k_papal_state holder=1 } }\n";
	CK3::TitleManager titleManager;
	titleManager.loadTitles(titleInput, commonItems::Color::Factory());
	manager.linkReligiousHeads(titleManager);

	ASSERT_TRUE(manager.getFaith(14)->getReligiousHead());
	EXPECT_EQ("k_papal_state", manager.getFaith(14)->getReligiousHeadName());
	EXPECT_FALSE(manager.getFaith(15)->getReligiousHead()); // title 600 doesn't exist.
}

TEST(CK3World_ReligionTests, holySitesCanBeLoaded)
{
	const LoadedReligions religions;
	const auto& manager = religions.manager;

	// The one without a type is no holy site at all.
	ASSERT_EQ(2, manager.getHolySites().size());
	const auto& jerusalem = manager.getHolySites().at(0);
	EXPECT_EQ("jerusalem", jerusalem->getType());
	EXPECT_EQ(9139, jerusalem->getBaronyID());
	EXPECT_THAT(jerusalem->getFaithIDs(), testing::ElementsAre(14, 15));
	EXPECT_EQ(5, jerusalem->getRelicRarity());
	const auto& krakow = manager.getHolySites().at(1);
	EXPECT_EQ("site_of_ancestors", krakow->getType());
	EXPECT_EQ(3480, krakow->getBaronyID());
	EXPECT_EQ(0, krakow->getRelicRarity());
}

TEST(CK3World_ReligionTests, faithsKnowTheirHolySitesAndWhichAreEminent)
{
	const LoadedReligions religions;
	const auto& catholic = religions.manager.getFaith(14);
	ASSERT_TRUE(catholic);

	EXPECT_THAT(catholic->getHolySiteIDs(), testing::ElementsAre(0, 1));
	EXPECT_THAT(catholic->getEminentHolySiteIDs(), testing::ElementsAre(0));
	EXPECT_TRUE(religions.manager.getFaith(0)->getHolySiteIDs().empty());
}
