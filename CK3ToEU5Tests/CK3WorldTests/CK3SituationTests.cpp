#include "SituationManager/SituationManager.h"
#include "TitleManager/TitleManager.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
using testing::ElementsAre;
using testing::Pair;
using testing::UnorderedElementsAre;

// Fork (plan 6): the dynastic cycle's core counties, as the save lists them.

namespace
{
std::stringstream situations()
{
	std::stringstream input;
	input << "database={\n";
	input << "\t0={ type=dynastic_cycle start_date=-221.1.1 sub_region_refs={ 0 } history={ { catalyst={ value=0 } } } }\n";
	input << "\t1={ type=steppe sub_region_refs={ 1 } }\n";
	input << "\t2=none\n";
	input << "}\n";
	return input;
}

std::stringstream subRegions()
{
	std::stringstream input;
	input << "database={\n";
	input << "\t0={ situation=0 data={ key=\"core\" icon=\"x.dds\" map_color=rgb { 255 255 255 } } titles={ 3 4 5 } phase={ type=chaos } }\n";
	input << "\t1={ situation=1 data={ key=\"steppe_west\" geographical_regions={ world_steppe_west } } titles={ 6 } }\n";
	input << "\t2=none\n";
	input << "}\n";
	return input;
}
} // namespace

TEST(CK3World_SituationManagerTests, situationsAndSubRegionsCanBeLoaded)
{
	CK3::SituationManager situationManager;
	auto situationInput = situations();
	auto subRegionInput = subRegions();
	situationManager.loadSituations(situationInput);
	situationManager.loadSubRegions(subRegionInput);

	EXPECT_THAT(situationManager.getSituationTypes(), UnorderedElementsAre(Pair(0, "dynastic_cycle"), Pair(1, "steppe")));
	EXPECT_THAT(situationManager.getDynasticCycleTitleIDs(), ElementsAre(3, 4, 5)); // not the steppe's 6
}

TEST(CK3World_SituationManagerTests, coreTitlesBecomeCountyNames)
{
	CK3::SituationManager situationManager;
	auto situationInput = situations();
	auto subRegionInput = subRegions();
	situationManager.loadSituations(situationInput);
	situationManager.loadSubRegions(subRegionInput);

	CK3::TitleManager titles;
	// 3 is a county, 4 a duchy (left out), 5 is missing from the save.
	std::stringstream titleInput("landed_titles={ 3={ key=c_henan } 4={ key=d_henan } 6={ key=c_steppe } }");
	titles.loadTitles(titleInput, commonItems::Color::Factory());
	situationManager.linkTitles(titles);

	EXPECT_THAT(situationManager.getDynasticCycleCounties(), ElementsAre("c_henan"));
}

TEST(CK3World_SituationManagerTests, noCycleNoCore)
{
	CK3::SituationManager situationManager;
	auto subRegionInput = subRegions();
	situationManager.loadSubRegions(subRegionInput); // without the situations, nothing says sub-region 0 is a dynastic cycle's

	EXPECT_TRUE(situationManager.getDynasticCycleTitleIDs().empty());
}
