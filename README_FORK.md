# CK3ToEU5: what this fork changes

This is a personal fork of the CK3 to EU5 converter
([ParadoxGameConverters/CK3ToEU5](https://github.com/ParadoxGameConverters/CK3ToEU5)), kept at
[WhiteRed14/CK3ToEU5](https://github.com/WhiteRed14/CK3ToEU5). This file explains every way it differs from the original,
for anyone who knows the original converter. For the converter in general, see [README.md](README.md) and the
[converter's wiki page](https://ck3.paradoxwikis.com/CK3_To_EU5_Converter).

- **Based on upstream commit:** `e072223` ("Crystal ball-ing the eu5 version.")
- **Fork changes:** listed in the [changelog](#changelog) below.
- **Launcher library:** the `Fronter` submodule comes from [WhiteRed14/Fronter](https://github.com/WhiteRed14/Fronter),
  branch `ck3toeu5-fork`: upstream Fronter `0fa9f7d` plus one fix (see [the launcher](#the-launcher-fronter)).
- **Tests:** 699 unit tests, all passing (upstream had 532 at the base commit).

## Contents
- [Principles](#principles)
- [Summary](#summary)
- [Changes that are always on](#changes-that-are-always-on)
  - [In-game cultures named like an EU5 culture become that culture](#in-game-cultures-named-like-an-eu5-culture-become-that-culture)
  - [Cadet houses merge into their dynasty's main house](#cadet-houses-merge-into-their-dynastys-main-house)
  - [New cultures get the culture groups of all their ancestors](#new-cultures-get-the-culture-groups-of-all-their-ancestors)
  - [Rulers are placed before consorts and heirs](#rulers-are-placed-before-consorts-and-heirs)
- [The launcher (Fronter)](#the-launcher-fronter)
- [New launcher options](#new-launcher-options)
  - [Towns and cities (`town_ranks`)](#towns-and-cities-town_ranks)
  - [Country culture (`country_culture`)](#country-culture-country_culture)
  - [Country religion (`country_religion`)](#country-religion-country_religion)
  - [Holy sites (`holy_sites`, `holy_site_cities`, `holy_site_buildings`)](#holy-sites-holy_sites-holy_site_cities-holy_site_buildings)
  - [Subjects of HRE members (`hre_subjects`)](#subjects-of-hre-members-hre_subjects)
  - [Down to counties: new choices for `shatter_hre_level`, `shatter_level` and `split_vassals`](#down-to-counties-new-choices-for-shatter_hre_level-shatter_level-and-split_vassals)
  - [Guelphs and Ghibellines (`guelphs_ghibellines`, `guelphs_ghibellines_situation`)](#guelphs-and-ghibellines-guelphs_ghibellines-guelphs_ghibellines_situation)
  - [Discovery (`discoveredBy`)](#discovery-discoveredby)
  - [The Mandate of Heaven and the Middle Kingdom (`celestial_emperor`, `middle_kingdom_members`)](#the-mandate-of-heaven-and-the-middle-kingdom-celestial_emperor-middle_kingdom_members)
  - [Development (`terrain_development`, `development_balance`, `development_inputs`, `development_thresholds`)](#development-terrain_development-development_balance-development_inputs-development_thresholds)
  - [Megalopolises (`megalopolises`)](#megalopolises-megalopolises)
  - [Population (`population`, `population_factors`, `pop_types`)](#population-population-population_factors-pop_types)
  - [Republics and theocracies (`republics_theocracies` and four more)](#republics-and-theocracies-republics_theocracies-and-four-more)
  - [Unowned land (`uncolonize`, `uncolonize_governments`, `uncolonize_pops`)](#unowned-land-uncolonize-uncolonize_governments-uncolonize_pops)
  - [Building countries: banks, the Hansa, Japanese clans (`banks_hansa`, `banks_hansa_sites`, `japanese_clans`)](#building-countries-banks-the-hansa-japanese-clans-banks_hansa-banks_hansa_sites-japanese_clans)
- [New and changed files](#new-and-changed-files)
- [Building and testing](#building-and-testing)
- [Changelog](#changelog)

## Principles
- **New behaviour is a launcher option.** Most fork changes are choices in the launcher (Fronter). Each option's default
  keeps the original converter's behaviour, so a conversion with all defaults matches upstream's apart from the four
  changes that are always on. The exceptions are `holy_site_cities` and `holy_site_buildings`, whose defaults only take
  effect when `holy_sites` is switched on, and `banks_hansa_sites`, whose default only matters with `banks_hansa = 2`; neither
  is on by default.
- **Tuning lives in data files.** Thresholds, lists and matching rules are in `configurables/` files (in a release; in
  the source tree, `CK3ToEU5/Data_Files/configurables/`) with comments explaining each rule. Players can change them
  without rebuilding.
- **Measured on a real save.** Every change was checked with the unit tests and a full conversion of a test save: an
  1140 Holy Roman Empire playthrough (later saves of it: 1169 for the holy sites, 1172 for `hre_subjects`). The numbers below come from those saves.
- **Personal.** Nothing here has been sent upstream, to the converter or to Fronter.

## Summary

| Change | Kind | Launcher option (configuration key) | Default |
|---|---|---|---|
| In-game cultures named like an EU5 culture become it | Always on | none | n/a |
| Cadet houses merge into the dynasty's main house | Always on | none | n/a |
| New cultures get all their ancestors' culture groups | Always on | none | n/a |
| Rulers placed before consorts and heirs | Always on (bug fix) | none | n/a |
| How towns and cities are chosen | Option | `town_ranks` = 1-4 | 1, by the rank rules (as upstream) |
| Whose culture a country takes | Option | `country_culture` = 1-3 | 1, the ruler's (as upstream) |
| Whose faith a country takes | Option | `country_religion` = 1-3 | 1, the ruler's (as upstream) |
| CK3 holy sites converted | Option | `holy_sites` = 1-3 | 1, EU5's own only (as upstream) |
| Holy sites also made holy cities | Option | `holy_site_cities` = 1-3 | 2, eminent sites in developed cities |
| Great buildings made lesser holy sites | Option | `holy_site_buildings` = 1-3 | 2, grand cathedrals and famous buildings |
| Which subjects of HRE members join the Empire | Option | `hre_subjects` = 1-4 | 1, direct vassals only (as upstream) |
| Shatter the HRE down to counties | New choices 3, 4 | `shatter_hre_level` = 1-4 | 1, down to duchies (as upstream) |
| Shatter other empires down to counties | New choices 3, 4 | `shatter_level` = 1-4 | 1, down to duchies (as upstream) |
| Split counts off as subjects | New choices 4-6 | `split_vassals` = 1-6 | 1, large vassals (as upstream) |
| Who joins the Guelphs and Ghibellines | Option | `guelphs_ghibellines` = 1-4 | 1, nobody (as upstream) |
| Guelph-Ghibelline struggle running from the start | Option | `guelphs_ghibellines_situation` = 1-2 | 1, left to chance (as upstream) |
| What countries know of the world: dealings, surroundings | New choices 3-6 | `discoveredBy` = 1-6 | 1, vanilla's (as upstream) |
| Who takes the Mandate of Heaven without a CK3 emperor | New choices 5-7 | `celestial_emperor` = 1-7 | 1, holder of Beijing (as upstream) |
| Who is in the Middle Kingdom | Option | `middle_kingdom_members` = 1-4 | 1, the emperor's subjects (as upstream) |
| Development from terrain, climate, coasts, rivers, lake shores | Option | `terrain_development` = 1-3 | 1, vanilla's terms (as upstream) |
| Evening out patchwork development | Option | `development_balance` = 1-5 | 1, as now (as upstream) |
| How CK3's development is weighed | Option (tick boxes) | `development_inputs` = { size empty_baronies buildings } | none ticked (as upstream) |
| Which development picks towns and holy cities | Option | `development_thresholds` = 1-2 | 1, CK3's own (as upstream) |
| Which places become megalopolises | Option | `megalopolises` = 1-6 | 1, none (as upstream) |
| How many people live where | Option | `population` = 1-5 | 1, vanilla's (as upstream) |
| What draws people to a place | Option (tick boxes) | `population_factors` = { development rank terrain water } | all ticked (only read with `population` 2-5) |
| Pop types of a place whose rank changed | Option | `pop_types` = 1-3 | 1, vanilla's (as upstream) |
| Republics and theocracies under a liege become countries | Option | `republics_theocracies` = 1-4 | 1, none (as upstream) |
| Which kinds, where, with what ties, limits on baronies | Options | `republics_theocracies_kinds` (tick boxes), `_scope` = 1-4, `_ties` = 1-3, `republic_baronies_limits` (tick boxes) | both kinds, CK3's HRE, HRE members else subjects, both limits (only read with `republics_theocracies` 2-4) |
| Thinly settled land left unowned | Option | `uncolonize` = 1-5 | 1, none (as upstream) |
| Whose land, and who its people belong to | Options | `uncolonize_governments` = 1-2, `uncolonize_pops` = 1-2 | tribes and hordes, pop countries (only read with `uncolonize` 2-5) |
| Vanilla's banks and Hanseatic League kept | Option | `banks_hansa` = 1-3 | 1, none (as upstream) |
| Where kept bank and Hansa buildings stand | Option | `banks_hansa_sites` = 1-3 | 2, towns and cities only (only read with `banks_hansa` 2) |
| Japanese clans | Option | `japanese_clans` = 1-3 | 1, none (as upstream) |

---

## Changes that are always on

These four came before the fork's rule that every change is an option. They have no launcher setting.

### In-game cultures named like an EU5 culture become that culture
*Commit `f65e141`.*

**Upstream.** A CK3 culture becomes an EU5 culture only through the culture map's rules (`culture_map*.txt`), which match
CK3 culture keys case-sensitively. Cultures made during a playthrough (divergent or hybrid cultures) have no key, only the
display name the player gave them, so the rules rarely match them, and each becomes a newly generated EU5 culture
(`ck3_<name>`), even when EU5 has a culture of exactly that name.

**Fork.** When no rule matches an in-game culture, the converter looks for an EU5 culture of the same name. It turns the
culture's English name (or else the name in the save) into a key (`Silesian` → `silesian`) and takes that EU5 culture, or
`<key>_culture` if EU5 uses that form. Examples from the test save: Silesian, Ruthenian, Burgundian, Uzbek.
- Rules still come first, so a hand-written rule always wins.
- Only in-game cultures are matched by name. Base CK3 cultures are left to the rules, because the same key can mean
  different peoples in the two games (CK3's Caucasian `avar` is not EU5's `avar_culture`).
- The same lookup is used when searching for a culture's parent in EU5.
- The log says `CK3 culture X is EU5's x, by name.` for each match. A line `CK3 culture X becomes ck3_x` with a
  capitalized X marks an in-game culture that neither a rule nor its name caught.

**Result on the test save.** 11 cultures matched by name; generated cultures went from 103 to 92. Matching by EU5's
English display names instead of keys found only some of these, so keys were kept.

**Code.** `EU5::CultureManager::findNamesake()`, used by `findCulture()` and `findParentCulture()`
(`Source/EU5World/CultureManager/EU5CultureManager.cpp`). Tests in `CultureManagerTests.cpp`.

### Cadet houses merge into their dynasty's main house
*Commit `25665f7`.*

**Upstream.** Every CK3 house becomes its own EU5 dynasty, so a dynasty with many cadet branches becomes many unrelated
EU5 dynasties (Piast-Opava, Piast-Silesia and so on, apart from Piast).

**Fork.** EU5 dynasties have no field for cadet branches (vanilla dynasties have only a name, home, name lists and name
type), so members of a cadet house are now written as members of their dynasty's main house. The branch names are lost.
- The main house is the dynasty's only house without a parent house (`parent_dynasty_house` in the save; only branches
  founded during play have one). Dynasties from history can also have several historical cadet houses without a parent,
  such as `house_piast_silesia`; then the main house is the one with the dynasty's own ID (Piast: dynasty 1590, house
  1590).
- If the main house has no readable name, members keep their own house.
- The dynasty's home is the capital of the country of its first converted member, but the main house's head takes
  precedence: Piast's home is Poznań, because the head of house Piast rules Poland from there.

**Result on the test save.** EU5 dynasties written went from 2446 to 1704. Piast went from 117 separate dynasties to one
(1259 characters). Hyphenated dynasty names went from 343 to 13. Every one of the 312 dynasties with several root houses
had a house with the dynasty's ID; 3 of 26003 dynasties had no usable main house and are not merged.

**Code.** CK3 side: `CK3::House::getParentHouseID()`, `CK3::Dynasty::getMainHouse()`, and
`DynastyManager::linkMainHouses()` (`Source/CK3World/DynastyManager/`). EU5 side: `CharacterManager::importDynasty()`
(`Source/EU5World/CharacterManager/`). Tests in `CK3DynastyTests.cpp` and `CharacterManagerTests.cpp`.

### New cultures get the culture groups of all their ancestors
*Commit `09a5e5f`.*

**Upstream.** A newly generated EU5 culture takes its culture groups from its CK3 heritage only
(`configurables/cultureGroups_map.txt`), or from its first mapped parent culture when the heritage has no groups. A
hybrid culture therefore belongs to only one side of its family.

**Fork.** A generated culture takes the groups of its heritage *and* of all its parents:
- a parent that maps to an EU5 culture (by rule or by name) brings that culture's groups;
- a parent that is itself an in-game culture brings its own heritage's groups and, recursively, its parents' groups.

Groups are not repeated and are sorted from the smallest group (fewest EU5 cultures) to the largest, keeping their order
on ties. The first group still decides language and look when the culture has no parent to copy them from.

**Result on the test save.** 39 of 93 generated cultures gained groups and none lost any; groups per culture went from
1.41 to 2.09 on average (at most 5). Dano-Polish: `slavic` → `polish, scandinavian, slavic`. Anglo-Nordic: `british` →
`british, scandinavian`.

**Code.** `CultureManager::gatherCultureGroups()` and `collectCultureGroups()`
(`Source/EU5World/CultureManager/EU5CultureManager.cpp`). Tests in `CultureManagerTests.cpp`.

### Rulers are placed before consorts and heirs
*Commit `5875135`. A bug fix.*

**Upstream.** A character is created once, by the first country that brings them along; that country's capital becomes
their birthplace, their culture is matched there, and their dynasty's home is set there. Countries were handled in tag
order, each bringing its ruler, consort and heir together. A ruler who was also another country's heir could therefore be
created as that other country's heir: in the test save, the Polish king was created as Brittany's heir, born in Vannes,
and the whole Piast dynasty got Vannes as its home.

**Fork.** All rulers are created first (the rulers of primary titles before the rest), and consorts and heirs only after
all rulers.

**Result on the test save.** Living rulers born outside their own capital went from 15 to 0.

**Code.** `CharacterManager::importRulers()`, now split into `importRuler()` and `importConsortAndHeir()`
(`Source/EU5World/CharacterManager/`). Tests in `CharacterManagerTests.cpp`.

---

## The launcher (Fronter)

The launcher is [Fronter](https://github.com/ParadoxGameConverters/Fronter), shared by all of Paradox Game Converters'
converters and included as the `Fronter` git submodule. The fork points that submodule at its own Fronter fork,
[WhiteRed14/Fronter](https://github.com/WhiteRed14/Fronter), branch `ck3toeu5-fork` (`.gitmodules`), so that Fronter
fixes can be kept without sending them upstream. The branch is upstream Fronter `0fa9f7d` ("Update commonItems (#290)")
plus the commits below. Fronter's own submodules (wxWidgets, commonItems) still come from ParadoxGameConverters.

**Option boxes grow to fit all their choices** (Fronter commit `10cc8f3`). Upstream Fronter makes each option box as tall
as its content (Fronter `2ca3d66`), but the bordered panel inside the box kept its fixed minimum height of 140 pixels, so
the choices below that were cut off. Upstream's own options never needed more room; the fork's do: `celestial_emperor`
(7 choices, two-line question) lost its last two choices, and the boxes with 5 or 6 choices (`split_vassals`,
`megalopolises`, `discoveredBy`, `i_am_hre` and others) were at or past the edge. The panel now grows with its content
(`Fronter/Source/Frames/Tabs/OptionBox.cpp`, `OptionBox::initializeOption()`); boxes that fit in 140 pixels keep their
size. This is the launcher's own drawing, so it is not an option. It changes no conversion.

---

## New launcher options

Each option appears in the launcher with a tooltip per choice (English in every language for now) and is written into
`configuration.txt` under the key shown.

### Towns and cities (`town_ranks`)
*Commit `e07e7ce`.*

**Why.** CK3's county and duchy capitals are mostly castle baronies. Upstream's `location_rank_map.txt` lets a castle be a
town only in a county with prosperity 60 or more, and never a city. The number of towns and cities is capped at what EU5
itself has in the converted land, and the places are handed out by: realm capitals first, then the wanted rank, then
prosperity, then building levels. So Kraków and Prague, among the most developed places in the world (top 0.1%), stayed
villages.

**The choices.** In every case the cap stays EU5's own number of towns and cities in the converted land, and every
realm's capital is at least a town.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | By the rank rules | As upstream. |
| 2 | By the rank rules, most developed first | `location_rank_map.txt` decides which places may be towns or cities; the most developed of them get the places. Cities go by development only; towns go to capitals first, then by development. Castles still can't be cities. |
| 3 | As above, and the biggest castles may be cities | As 2, and `location_rank_map_big_castles.txt` is read before the normal rules: any holding with 45+ building levels in a county with 60+ prosperity may be a city. |
| 4 | By development alone | The most developed places become the cities and the next ones the towns, whatever their holding. Big castle capitals become cities; city holdings rarely make it. |

**Result on the test save** (Kraków, Prague, Wrocław; and how many of the 50 most developed places stay rural):

| Value | Kraków / Prague / Wrocław | Rural among the top 50 |
|---|---|---|
| 1 | village / village / village | 40 |
| 2 | town / town / village | 31 |
| 3 | city / city / village | 31 |
| 4 | city / city / city | 0 |

For reference, building levels with districts: castles median 20, 99th percentile 55, highest 75; city holdings 99th
percentile 41, highest 44. The original rank map's thresholds were written for 20-40 levels.

**Files.** `configurables/location_rank_map_big_castles.txt` (new, choice 3). Code: `LocationManager` (including
`allotRanksByDevelopment()` and `weighDevelopment()`, the latter shared with the development import), `EU5World`,
`Configuration`.

### Country culture (`country_culture`)
*Commit `edc2223`.*

**Why.** A country always took its ruler's culture. When one dynasty rules far and wide, that gives odd results: in the
test save, rulers of the Polish/Silesian Piast family made Aragon, Bulgaria and the Papal State Polish or Silesian.

**The choices.**

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | The ruler's | As upstream. |
| 2 | Most of the people's | The culture most of the country's people hold, counting the pops of all its locations. |
| 3 | The ruler's, if a quarter of the people share it | The ruler's culture if at least 25% of the people hold it, else as 2. |

**Details.**
- People are counted by the **CK3 culture** their pops came from, not by EU5 culture. The Regional culture map splits one
  CK3 culture over several EU5 ones; counted by EU5 culture, China's Han ruler lost to his own Han subjects of another
  region (6 such false changes on the test save).
- Pops of the ruler's CK3 or EU5 culture count as the ruler's. With `cultures = 3` (vanilla pops), pops count by their EU5
  culture.
- The ruler keeps their own culture, and accepted cultures are not changed.
- The log reports `N countries took their people's culture over their ruler's`, with a Debug line per country.

**Result on the test save** (Regional cultures, 642 countries): choice 2 changes 246 countries, choice 3 changes 220.
Choice 1 gives byte-identical output to upstream.

**Code.** `CountryManager::pickCountryCulture()` and `pickByPeople()` (both tested without a world),
`CountryManager::rulerShare()`, `Location::getSourceCulture()` (set in `LocationManager::importPops()`), `Configuration`.

### Country religion (`country_religion`)
*Commit `58a3a4a`.*

**Why.** The same problem for faith: a country always took its ruler's faith, however few of its people shared it.

**The choices.** The same three as for culture, with the same 25%:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | The ruler's | As upstream. |
| 2 | Most of the people's | The faith most of the country's people hold, counting the pops of all its locations. |
| 3 | The ruler's, if a quarter of the people share it | The ruler's faith if at least 25% of the people hold it, else as 2. |

**Details.** Faiths are counted by EU5 religion (religions have no regional split). The ruler keeps their own faith, and
the ruler's culture is still matched using the ruler's own faith.

**Result on the test save** (642 countries): choice 2 changes 145 countries, choice 3 changes 123. For example, 29 dukes of
the Bosnian Church ruling Catholic lands of the Holy Roman Empire make their countries Catholic; Leon and Badajoz take an
in-game faith (`ck3_dynamic_faith_115`). Countries with a religious school went from 87 to 81. No new warnings. Defaults
give byte-identical output.

**Code.** `CountryManager::pickByPeople()` and `rulerShare()`, `EU5World`, `Configuration`.

### Holy sites (`holy_sites`, `holy_site_cities`, `holy_site_buildings`)
*Commit `db847d1`.*

**Upstream.** CK3's holy sites are not converted. EU5 keeps its own holy sites, even for faiths founded or reformed
during play, and holy sites founded in game are lost.

**Fork.** CK3's holy sites can become EU5 holy sites. An EU5 holy site is a location with a type, an importance (1-5) and
the religions that revere it. One CK3 holy site becomes one EU5 holy site per type and importance among the religions
that revere it: Jerusalem is a Christian holy site for Christians, an Islamic one for Muslims and a temple for Jews. The
rules are in `configurables/holy_sites.txt`:
- **Importance:** 2 for an ordinary holy site, 3 if the faith holds it eminent in CK3, plus 1 for each relic threshold
  passed (total relic rarity 5 and 10; common 1, masterwork 2, famed 3, illustrious 4). Always between 1 and 5.
- **Type:** chosen per religion by rules (CK3 holy site type, EU5 religion, EU5 religion group; first match wins), for
  example `christian_holy_site`, `orthodox_church_holy_site`, `islam_holy_site`, `temple`, `shrine`, `mountain`.
- **Shared episcopal sees** and **location fixes**, for places whose barony maps to the wrong EU5 location. For example
  the Vatican barony maps onto Bracciano, so Rome's holy site is moved to Rome.

#### `holy_sites`: what becomes of CK3's holy sites

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | EU5's own | As upstream: nothing is written. |
| 2 | Add CK3's to EU5's | EU5 keeps its holy sites. CK3's are added for each religion that reveres them, except where EU5 already has a holy site of that religion in that location. |
| 3 | CK3's replace EU5's | For every religion CK3 gives holy sites to, EU5's holy sites lose that religion (and changed vanilla files are written under their own names). Religions CK3 doesn't know (in the Americas, say) keep EU5's sites. Sites tied to a Hindu god or avatar stay while `keep_gods = yes` in `holy_sites.txt`, because without them Hindu countries can't reach their gods. |

#### `holy_site_cities`: which holy sites are also holy cities
Only matters when `holy_sites` is 2 or 3. EU5 makes some great holy places two holy sites at once, such as Varanasi, a
temple and a holy city. A converted holy site whose location becomes a city (or megalopolis) can also become a "city" holy
site of the same religions and importance, named "<Location> Holy City" (translated in `holy_sites.txt`).

| Value | Launcher text | What it does |
|---|---|---|
| 1 | None | Holy sites keep their single type. |
| **2** (default) | Eminent holy sites | An eminent holy site in a city with development 45+ also becomes a holy city. |
| 3 | Eminent, and well-developed others | As 2, and any other holy site in a city with development 50+. |

Development here is what CK3 left there, as the development import weighs it, before EU5 adds terrain, rivers and the
like. It is not the value written in the output's `14_development.txt`, which holds per-location adjustments. Converted
cities on the test save: 10th percentile 37, median 45, 90th percentile 62.

#### `holy_site_buildings`: lesser holy sites from great buildings
Only matters when `holy_sites` is 2 or 3. Cathedrals and their like become lesser holy sites (importance 1 or 2, as EU5's
own cathedrals are) of the faith of the county they stand in. A building is skipped if that faith's religion group
doesn't fit the building, or if that religion already has a holy site there.

| Value | Launcher text | What it does |
|---|---|---|
| 1 | None | Only CK3's holy sites are converted. |
| **2** (default) | Great buildings | The grand cathedral great project (`great_project_cathedral_01` gives importance 1, `_02` and `_03` give 2) and about 70 famous religious special buildings (Notre-Dame, Hagia Sophia, the Friday Mosque, Angkor Wat, the Shaolin Monastery...), each with the religion groups it fits. |
| 3 | Great buildings and top temples | As 2, and every temple holding built up to its top level (`temple_04`, `temple_citadel_04`) also makes an importance 1 holy site, for any faith. |

Grand cathedrals are usually marked `disabled=yes` in saves. That only means their holder isn't a bishop, so the CK3 bonus
is off; the building still stands and is converted.

**Result on the 1169 test save.** 242 CK3 holy sites became 277 EU5 holy site definitions and 16 holy cities (choice 2 of
`holy_site_cities`), or 30 holy cities with choice 3. Replace (`holy_sites = 3`) gave 306 definitions and 18 holy cities and
rewrote 13 vanilla files. `holy_site_buildings` added 53 sites with choice 2 and 131 more with choice 3.

**Code.** CK3 side: `CK3::HolySite` (from the save's `religion={ holy_sites }`) and the faith's `holy_sites` and
`eminent_holy_sites` (`Source/CK3World/ReligionManager/`). Rules: `mappers::HolySiteMapper`
(`Source/Mappers/HolySiteMapper/`). EU5's own holy sites: `EU5::HolySiteLoader`
(`Source/EU5World/Loaders/HolySiteLoader/`). Conversion: `EU5::HolySiteManager` (`Source/EU5World/HolySiteManager/`).
Output: `OUT::exportHolySites` (`Source/Output/outHolySites/`). Tests in `HolySiteMapperTests.cpp`,
`HolySiteManagerTests.cpp`, `CK3ReligionTests.cpp` and `ConfigurationTests.cpp`.

### Subjects of HRE members (`hre_subjects`)
*Commit `d83e032`.*

**Upstream.** When the converter shatters the Empire, the titles directly under the Empire's title (or, with
`shatter_hre_level` at duchies, the titles under its kingdoms) are made independent and flagged as members
(`Title::setInHRE()` in `TitleManager::shatterHRE()`). The emperor's own title is flagged too. Only countries made from
these titles are members. Countries that become separate EU5 countries later are left outside, however deep inside the
Empire they are:
- **vassals split off a member** (`split_vassals`, or a shattered realm's own subject kingdoms), which become EU5 subjects of
  the member;
- **crowns a member's ruler holds in personal union**, which become separate countries in a personal union.

**Fork.** The launcher can let these subjects join the Empire. The **Empire's land** is every CK3 county that the Empire's
title (`e_hre`, or the empire picked with `i_am_hre`) held de jure or de facto, recursively through its vassal titles. The
converter already marked it (`CountyDetail::isDeJureHRE()`), but nothing on the EU5 side read it before. It can reach far:
it includes the de jure land of every title held by the Empire's vassals. EU5's HRE locations stay what they were: the
members' locations.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | None: direct vassals only | As upstream. |
| 2 | Those on the Empire's land | A vassal or personal-union crown of a member (or of a subject that has joined) joins if more than half of its locations are the Empire's land. |
| 3 | All of them | Every vassal and personal-union crown of a member (or of a subject that has joined) joins, wherever its land is. |
| 4 | Those on the Empire's land, and fill the holes | As 2. Also, any other country with more than half of its locations on the Empire's land joins if the Empire's countries hold more than half of one of its EU5 areas. These are the holes inside the Empire, including countries that had left it in CK3. |

**Details.**
- **Vassals** are the `dependency` agreements of subject type `vassal` that the converter writes (`DiplomacyManager::importSubjects()`).
  **Personal unions** are countries whose rulers are the same character. **Tributaries never join.**
- **Joining is repeated in rounds** until nobody else qualifies. A subject that joins can bring in its own vassals and
  crowns in the next round. Candidates are taken in tag order, so two runs give the same Empire.
- **Holes (choice 4):** an area's size counts only the locations held by the converted countries; unowned land is left
  out. Joiners' land counts toward the Empire's share as soon as they join.
- **What joining means:** a joiner is written as a member, and its locations are added to the HRE's locations. Electors,
  the emperor and the archbishop electors are chosen as before.
- **Log:** a Debug line for each joiner (`XXX joins the Empire, a vassal of YYY.` / `in personal union with YYY` /
  `mostly on the Empire's land, in an area the Empire holds`), then an Info line `N countries join the Empire besides
  its direct vassals, per configuration.`

**Result on the 1172 test save** (Leszek of Poland, emperor; `shatter_hre_level = 2`, `split_vassals = 1`). Upstream
gives 226 members and 4912 HRE locations.

| Run | Members | HRE locations | Who joins |
|---|---|---|---|
| 1 (default) | 226 | 4912 | nobody; output byte-identical to upstream |
| 2 | 228 | 4958 | LON (vassal of k_leon's Y1H, capital Alba de Aliste) and SWA (vassal of Y2S, capital Baden) |
| 3 | 228 | 4958 | the same two: every subject of a member here is on the Empire's land |
| 4 | 237 | 4980 | the same two, plus 9 holes: FEZ (Western Sahara, where member Y0W holds most of the area), FRM (Fermo, in the Papal Marche), NAP, Z1D, Z1E, Z1U (around Naples), Z4M (lower Yik), Z58, Z6Y (west Anatolia) |
| `split_vassals = 3`, choice 1 | 225 | 4546 | nobody: the split-off vassals stay outside |
| `split_vassals = 3`, choice 2 | 250 | 4952 | 25 split-off vassals, which keeps the Empire about as large as without the split |
| `shatter_hre_level = 1`, choice 1 | 266 | 4958 | nobody (the kingdoms are shattered, so their dukes are direct members); the Empire still has its emperor |

In this save the Empire already had members in Anatolia (Y0V of Rum, Z79 of Smyrna), the Sahara (Y0W, capital Wadan) and
the Pontic steppe (Z7R, Z92) before this change. That is why choice 4 fills holes there too.

**Code.** `DiplomacyManager::surveyHRELand()` (each country's share of Empire land and its locations per EU5 area),
`DiplomacyManager::pickHREJoiners()` (pure, tested without a world), `DiplomacyManager::importHRE()`,
`EU5World::convertDiplomacy()`, `Configuration`. Tests in `DiplomacyManagerTests.cpp` and `ConfigurationTests.cpp`.

### Down to counties: new choices for `shatter_hre_level`, `shatter_level` and `split_vassals`
*Commit `7bd0d1a`.*

**Upstream.** Shattering (the HRE with `shatter_hre_level`, other empires with `shatter_empires` and `shatter_level`) goes
down to duchies at most: kingdoms are broken, and a duke keeps his counts. Splitting vassals off as EU5 subjects
(`split_vassals`) goes down to dukes at most. Upstream's choices are unchanged, and so are the defaults.

**Shattering down to counties** (`shatter_hre_level` and `shatter_level`, new choices 3 and 4). Both work as "Down to duchies"
(choice 1), and then also break up every duchy among the freed titles. The counties held under a duchy by the duke's own
vassal counts leave it. The duke keeps his duchy and the counties he holds himself; baronies stay. Duchies under a kingdom
that is kept whole (the Pope's or the Orthodox kingdom) are not touched.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Down to duchies | As upstream. |
| 2 | Keep kingdoms if any | As upstream. |
| 3 | Down to counties | Each count's land becomes a country of its own. In the HRE, an HRE member. |
| 4 | Down to counties, as their dukes' subjects | Each count's land becomes a country, an EU5 vassal of its duke. In the HRE, also an HRE member. |

A count with several counties under the same duke becomes one country (the converter's usual "one realm per ruler"). If a
duke holds two duchies, they become one country, and with choice 4 the counts of both become its subjects.

**Splitting counts off** (`split_vassals`, new choices 4 to 6). In all three, every vassal of count rank or above, below his
liege's rank, directly under an independent ruler, becomes that ruler's EU5 subject. As for upstream's choices, tribal
realms and the Pope are not split. One change from upstream's "Every duke and above" (choice 3, unchanged): **all the titles
one person holds under the same liege make one subject.** It is his primary title if that is among them, else his highest
title. Upstream's choice 3 makes each title a subject of its own, so a duke of two duchies becomes two countries with the
same ruler (17 extra such rulers on the test save).

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Large ones, by vassal_splitoff.txt | As upstream. |
| 3 | Every duke and above | As upstream. |
| 4 | Every count and above | Every count, duke and king directly under an independent ruler becomes a subject. A count under a duke stays in the duke's country. |
| 5 | Every count and above, at every depth | As 4, and so on down: the vassals of each new subject become its own subjects, so a count under a duke becomes the duke's subject. EU5 accepts subjects of subjects (its 1337 setup has 218). |
| 6 | Every count with enough land, and above | As 4, but a count becomes a subject only if he holds at least `count_min_counties` counties under that ruler (`vassal_splitoff.txt`, 2). Dukes and above always do. |
| 2 | None | As upstream. |

**With the HRE.** Counts freed by shattering the HRE are members, whichever of choices 3 and 4 is picked. Vassals split
off by `split_vassals` are not members unless `hre_subjects` brings them in (choice 2 or higher). Without it, splitting
counts shrinks the Empire a lot (choice 4: from 4912 to 3684 HRE locations).

**Log.** `N counties of dukes' vassals left their duchies, free / as their dukes' subjects.` (HRE); larger "members released"
counts per shattered empire; `N vassals of count rank and up made subjects (M more titles gathered under their holders'
subject title, K counts too small to split).`

**Result on the 1172 test save** (other settings as the user's: `shatter_hre_level = 2`, `shatter_empires = 1`,
`split_vassals = 1`, `hre_subjects = 1`). "Countries" counts the countries made from CK3 realms; "subjects" counts the vassal
agreements written.

| Run | Countries | Subjects | HRE members | HRE locations |
|---|---|---|---|---|
| user's settings (upstream) | 640 | 8 | 226 | 4912 |
| `split_vassals = 3` (upstream) | 806 | 170 | 225 | 4546 |
| `split_vassals = 4` | 1164 | 531 | 226 | 3684 |
| `split_vassals = 5` | 1385 | 755 | 226 | 3686 |
| `split_vassals = 5`, `hre_subjects = 2` | 1385 | 755 | 442 | 4952 |
| `split_vassals = 6` (2 counties) | 822 | 189 | 225 | 4372 |
| `shatter_hre_level = 1` (upstream) | 677 | 6 | 266 | 4958 |
| `shatter_hre_level = 3` | 955 | 6 | 542 | 4959 |
| `shatter_hre_level = 4` | 955 | 283 | 542 | 4959 |
| `shatter_hre_level = 4`, `split_vassals = 4` | 1282 | 612 | 543 | 4959 |
| `shatter_empires = 2` (all), `shatter_level = 1` (upstream) | 794 | 6 | 226 | 4915 |
| `shatter_empires = 2`, `shatter_level = 3` | 1045 | 6 | 226 | 4914 |
| `shatter_empires = 2`, `shatter_level = 4` | 1045 | 260 | 226 | 4914 |

- With the user's settings, output is byte-identical to upstream.
- `split_vassals = 4` made 544 subjects and gathered 81 extra titles under their holders' subject titles.
- `split_vassals = 6` kept 349 single-county counts in their liege's country.
- Shattering the HRE to counties freed 415 counties. They made about 280 countries, since many counts hold several.
- Shattering all empires to counties: Japan released 234 titles instead of 180, Goryeo 184 instead of 100.
- No new warnings in any run. Single-location countries rose only a little (226 to at most 297), because a CK3 county
  usually covers several EU5 locations.

**Code.**
- `TitleManager::breakDuchies()` (shattering down to counties) and `TitleManager::splitCountsAndUp()` with
  `pickSubjectTitle()` (splitting counts).
- `TitleManager::mergeIntoRealm()` now passes a merged title's subjects on to the realm (only choice 4 has any at that point).
- The `CK3::COUNTY_SHATTER` enum, wired in the `CK3::World` constructor with `Configuration`.
- `VassalSplitoffMapper::getCountMinCounties()`.
- Tests in `CK3TitleProcessingTests.cpp`, `ConfigurationTests.cpp` and `CK3SourceMapperTests.cpp`.

### Guelphs and Ghibellines (`guelphs_ghibellines`, `guelphs_ghibellines_situation`)
*Commit `458a693`.*

**Upstream.** EU5's two Italian factions are international organizations from vanilla's setup: `guelphs_io` (25 members, led by
Naples) and `ghibellines_io` (19, led by Milan). A vanilla organization survives conversion only if all its members do. In a
converted Italy they don't, so both factions are gone. EU5 can't found them again in game: they are unique, and
`create_visible_trigger` is `always = no`.

**Fork.** The factions can be founded again from the converted Italy.
- **Who counts:** only countries EU5 lets join (`can_join_trigger`): capital in `italy_region`, Christian religion group, not
  the HRE's emperor.
- **The Pope's realm** is always a Guelph. EU5 never lets PAP leave the Guelphs, and its scripts expect it there.
- **Leader:** the biggest member (by locations) that may lead, which means Catholic and not a subject. EU5 re-scores leaders
  by tax base every month anyway.
- A faction with no members isn't written. Where vanilla's own faction survives (all its members outside CK3's map), ours
  of that type gives way.

`guelphs_ghibellines`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Nobody | As upstream: no factions. |
| 2 | By vanilla's land | Each country takes the faction of the vanilla 1337 countries whose locations it now holds most of. With none of that land, or as much of each, it stays neutral. |
| 3 | The Empire against the rest | HRE members are Ghibellines, every other country a Guelph. |
| 4 | From CK3 politics | A score from ties to the emperor and the Pope (`configurables/guelphs_ghibellines.txt`). At +2 or more it joins the Ghibellines, at -2 or less the Guelphs; in between it stays neutral. |

The ties for choice 4 are read from what the converter has already made:
- HRE membership (+1) or not (-1);
- subject of the emperor's country (+3) or of the Pope's (-3);
- ruled by the emperor himself (+3);
- ally of the emperor (+2) or of the Pope (-2);
- friend of the emperor (+1) or of the Pope (-1);
- rival of the emperor (-2) or of the Pope (+2);
- a theocracy (-1).

`guelphs_ghibellines_situation`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Left to chance | As vanilla: the struggle starts at random in game. |
| 2 | Running from the start (experimental) | `22_situations.txt` is ours instead of an include of vanilla's. It is vanilla's file with its commented-out Guelph-Ghibelline block switched on (`status=active`, both sides' progress at vanilla's starting value). Set up this way the situation's `on_start` (introduction events, the voters list) may not run. Not yet checked in game. |

**Log.** Info lines `N Guelphs, led by X.` and `N Ghibellines, led by Y.`. A Debug line per Italian country gives its side,
its vanilla land and its ties and score.

**Result on the 1172 test save.** 26 countries have their capital in Italy. 20 are HRE members, the Pope among them, since
CK3's Empire covers almost all of Italy there. The emperor's POL is in Poland.

| Choice | Guelphs | Ghibellines | Neutral |
|---|---|---|---|
| 2, vanilla's land | 9, led by PAP: NAP, PAP, Tuscany, Salerno, Sant'Angelo, four small theocracies around Naples | 11, led by Sardinia: Genoa, Milan, Modena, Piedmont, Verona, Como (Y08), Venice, Aquileia, Fermo, Biella (Z7C) | 6 of Sicily's republics |
| 3, Empire against the rest | 7, led by PAP: PAP, NAP, Fermo and four theocracies outside the Empire | 19, led by Sardinia | none |
| 4, CK3 politics | 7, led by PAP (the theocracies outside the Empire) | 1: Venice, ruled by the emperor | 18 |

- With choice 4, no Italian country on this save has an alliance or rivalry with the emperor, so HRE membership alone (+1)
  decides nothing. A threshold of 1 in `guelphs_ghibellines.txt` makes every HRE member a Ghibelline, as with choice 3.
- With `guelphs_ghibellines = 1` the output is byte-identical to upstream. No new warnings.

**Code.**
- `DiplomacyManager::surveyItaly()` (who counts, and their ties).
- `pickItalianSides()` and `pickFactionLeader()` (pure).
- `importItalianFactions()` (called last in `EU5World::convertDiplomacy`).
- `mapVanillaFactionLand()` (read before `filterSetup`, in `EU5World::loadEU5Installation`) and `yieldToVanillaFactions()`
  (after `filterSetup`).
- `mappers::ItalianFactionMapper` and `OUT::outActiveGuelphsSituation()`.
- Tests in `DiplomacyManagerTests.cpp`, `ConfigurationTests.cpp` and `CK3SourceMapperTests.cpp`.

### Discovery (`discoveredBy`)
*Commit `a54e88f`.*

**Upstream.** Two choices. 1 Vanilla: a CK3 realm knows what the vanilla 1337 country that held its capital knew (or, if
nobody did, what all vanilla owners of its lands knew), plus the EU5 areas of its own locations. 2 Dynamic: on top of
that, every CK3 realm knows every region CK3's map touches. With 1, a small realm often knows little more than its own
areas; with 2, everyone in scope knows everything.

**Fork.** Four more choices in between. Each starts from choice 1 (not 2) and adds EU5 areas (`discovered_areas`) to
converted countries only; vanilla countries outside CK3's map keep their own discoveries.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Vanilla | As upstream. |
| 2 | Dynamic | As upstream. |
| 3 | Vanilla, plus the lands of everyone a country deals with | A country also knows the areas of the locations of: its overlord, its subjects and its overlord's other subjects (any subject type, tributaries too); its allies; everyone in a war it fights, both sides; its fellow members of the HRE, the Middle Kingdom or a tribal confederation; and the countries ruled by its ruler, his spouse, parents, children and siblings. |
| 4 | Vanilla, plus the lands of whoever leads them | The same ties, but in a group (an overlord and his subjects, an organization, a war) only the leaders learn every member's lands; members learn only their leaders'. Family ties count in full. |
| 5 | Vanilla, plus the surroundings, farther for bigger ranks | A country also knows every area within N steps of its own areas. A step goes from an area to any area touching it on EU5's map, sea areas included. N comes from its rank: `configurables/discovery_range.txt` (county 1, duchy 2, kingdom 3, empire 4). |
| 6 | Vanilla, plus the lands of everyone a country deals with and its surroundings | 3 and 5 together; the steps are counted from the country's own areas only. |

Details:
- **Not counted as ties:** the Catholic Church (it would join all of Catholic Europe) and the Italian factions (their
  members are neighbours anyway). Royal marriages and other `scripted_mutual` agreements that aren't alliances aren't ties;
  the family tie covers marriages between rulers.
- **Family** comes from the CK3 save: `primary_spouse` and the `child` lists of every character the converter loads (the
  living and `dead_unprunable`), so a dead parent still makes his ruling children siblings. A ruler is the CK3 holder of the
  country's source title; one ruler with several countries ties them together (personal unions).
- **The map.** EU5 has no list of neighbours, so the fork reads it from `in_game/map_data/locations.png` (each location in
  its own colour, named in `named_locations/*.txt`) plus the straits in `adjacencies.csv`, and wraps east to west as
  `default.map` says. The PNG reader is the fork's own, on the miniz library commonItems already bundles, and holds only two
  rows of the 16384 x 8192 picture at a time. It runs only for choices 5 and 6.

**Log.** Info lines `N pairs of countries have rulers of one family.` (3, 4, 6), `N locations know their neighbours.` and
`N areas know their neighbours.` (5, 6), and `Countries learned N more areas from their ties and their surroundings.`

**Result on the 1172 test save** (the user's other settings). 900 countries were converted from CK3 realms; "areas" counts each
one's `discovered_areas` (on top of these, every country keeps the exploration templates it inherits from vanilla).

| Choice | Mean areas | Median | Median by rank: county / duchy / kingdom / empire | POL (emperor) | PAP | VEN | SAR |
|---|---|---|---|---|---|---|---|
| 1 (default) | 2.0 | 1 | 1 / 2 / 4 / 7.5 | 7 | 8 | 2 | 6 |
| 3, dealings | 50.0 | 3 | 2 / 188 / 11 / 12 | 192 | 188 | 188 | 188 |
| 4, leaders only | 5.8 | 3 | 2 / 10 / 10.5 / 11.5 | 192 | 19 | 25 | 13 |
| 5, surroundings | 22.6 | 11 | 7 / 28 / 67 / 137 | 78 | 60 | 73 | 95 |
| 6, both | 63.7 | 14 | 8 / 190 / 74 / 140.5 | 202 | 199 | 203 | 211 |

- With choice 1 the output is byte-identical to upstream. No new warnings in any run.
- 83 pairs of countries have rulers of one family.
- With choice 3 every HRE member learns the whole Empire (about 188 areas). Most duchies here are HRE members, hence their
  median. With choice 4 only the emperor's POL does.
- The map has 28573 locations with neighbours, which make 805 areas with neighbours. Reading it takes about 2 seconds.
- Example (choice 5): Cebu (CEB, county rank, holding Luzon) knows Luzon, the Indonesian coast sea area, Mindanao and the
  Visayas.
- Empires see far with choice 5 (4 steps, about 137 areas). Lower `rank_empire` in `discovery_range.txt` for less.

**Code.**
- `EU5::LocationMapLoader` (new, `EU5World/Loaders/LocationMapLoader/`): colours, PNG, straits.
- `DefaultMapParser` reads `provinces`, `adjacencies` and `wrap_x` from `default.map`.
- `DiscoveryManager::mapPartners()`, `findFamilyTies()`, `areasWithin()` (pure), `loadAreaNeighbours()`, `loadRanges()`,
  `getRange()`, `getAreas()`.
- `EU5World::assignDiscovery()` (choices 3-6) and `EU5World::findRulerFamilies()`.
- Tests in `LocationMapLoaderTests.cpp` (tiny PNGs with every row filter, a palette and the wrap), `DiscoveryManagerTests.cpp`
  and `ConfigurationTests.cpp`.

### The Mandate of Heaven and the Middle Kingdom (`celestial_emperor`, `middle_kingdom_members`)
*Commit `cbac99b`.*

**Upstream.** The holder of CK3's h_china (the Celestial Emperor) leads EU5's Middle Kingdom. When nobody holds h_china,
`celestial_emperor` picks who does: the holder of Beijing (`dadu`, the default), Nanjing, Canton, or nobody. The members
are the emperor and its own subjects. The regions listed are north, south and west China. Vanilla's Middle Kingdom has
about 250 members: CHI, tributaries such as Champa and Dai Viet, vassals such as Korea, and many tusi.

**Fork, `celestial_emperor`: three new ways to pick an emperor when nobody holds h_china.** Only independent converted
countries can be picked. Ties go to the first tag alphabetically.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Holder of Beijing | As upstream. |
| 2-4 | Nanjing / Canton / destroy the Mandate | As upstream. |
| 5 | The strongest in the dynastic cycle's core | The country with the most locations in the core counties of CK3's dynastic cycle, the situation over China (save keys `situation_manager` and `situation_sub_region_manager`). With no dynastic cycle in the save, nobody gets the Mandate (and a warning says so). |
| 6 | The biggest in China | The country with its capital in EU5's north, south, east or west China region and the most locations. |
| 7 | The most developed in China | The same, by the sum of its locations' development (the weighed CK3 development the holy sites and town ranks use). |

**Fork, `middle_kingdom_members` (new option): who joins the emperor.** Every choice keeps EU5's own rules (`can_join_trigger`
and `auto_leave_trigger` in `middle_kingdom.txt`):
- a country at war with the emperor stays out (EU5 would throw it out at once);
- an empire-rank country stays out;
- so does anyone else's subject.
EU5's `at_war = no` only covers joining during play, so a country at war with someone else may still join at the start.
Only converted countries are considered.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | The emperor's subjects | As upstream. |
| 2 | Also every independent country in China | Plus every independent country with its capital in north, south, east or west China. |
| 3 | Also everyone EU5 allows | Plus every independent country EU5's join rules accept: a capital anywhere on the Asian continent (India, Persia and Anatolia included), or a culture in the Chinese or Confucian group, or a folk Asian or Buddhist faith. |
| 4 | Every independent country in China, as tributaries | As 2, and those countries also become the emperor's tributaries (`dependency` agreements, `subject_type = tributary`). |

The memberships are settled after the wars are converted, so the converter knows who fights the emperor.

**Log.** `The dynastic cycle's core spans N counties.` (on the CK3 side, always); with choices 5-7,
`N countries could claim the Mandate; X is the strongest, at S.` and `Nobody holds the Mandate of Heaven in CK3; X is the
strongest and takes it.`; with `middle_kingdom_members` 2-4, `N more countries join the Middle Kingdom (, M of them as
tributaries); K at war with X stay out.`

**Result on the 1172 test save.** Nobody holds h_china: China is in the chaos phase of its dynastic cycle, whose core spans
385 counties. With the defaults, Y23 (68 locations, capital Dadu) holds Beijing and takes the Mandate, with no subjects.

| Run | Emperor | Members | Tributaries of the emperor |
|---|---|---|---|
| defaults | Y23 (Dadu, 68 locations) | 1 | 0 |
| `celestial_emperor = 5` | Y11 (Minxian, east China, 136 locations, all in the core; 55 countries had a claim) | 1 | 0 |
| `celestial_emperor = 6` | Y11 (52 countries in China) | 1 | 0 |
| `celestial_emperor = 7` | Y11 (development 2976) | 1 | 0 |
| `middle_kingdom_members = 2` | Y23 | 52: west China 20, south 15, north 10, east 7 | 0 |
| `middle_kingdom_members = 3` | Y23 | 241: also Indonesia 29, Tibet 29, Indochina 19, Khorasan 16, west Siberia 14, Anatolia 13, Mongolia 12, Xinjiang 11, Bengal 9... | 0 |
| `celestial_emperor = 6`, `middle_kingdom_members = 4` | Y11 | 52 | 51 |

- With the defaults the output is byte-identical to upstream. No new warnings in any run.
- On this save the three new `celestial_emperor` choices agree, because Y11 is the biggest country in China, the richest and
  wholly inside the core. They differ where a big poor realm in the west or a realm with land outside the core is in the lead.
- Nobody in China was at war with the emperor here, so nobody was kept out for that.
- Choice 3 follows EU5's rules to the letter, so Anatolia, Khorasan and Bengal (Asian continent) and Buddhists everywhere
  join too.

**Code.**
- `CK3::SituationManager` (new, `CK3World/SituationManager/`): situations and sub-regions, and the dynastic cycle's core
  counties. Read in `CK3::World`, and linked to titles in `crosslinkDatabases`.
- `DiplomacyManager::pickMandateHolder()`, `pickMiddleKingdomJoiners()` (pure), `expandMiddleKingdom()` and `CHINA_REGIONS`;
  `importMiddleKingdom()` takes the strongest tag.
- `EU5World::measureMandateStrengths()` and `surveyMiddleKingdomCandidates()`, called from `convertDiplomacy`.
- Tests in `CK3SituationTests.cpp`, `DiplomacyManagerTests.cpp` and `ConfigurationTests.cpp`.

### Development (`terrain_development`, `development_balance`, `development_inputs`, `development_thresholds`)
*Commit `253a0b9`.*

**Upstream.** With `development = 1` (import, the default) each converted location's development is weighed from its CK3
baronies (`configurables/dev_weights.txt`, `LocationManager::weighDevelopment`). That value replaces vanilla's region, area and
province terms: the converter writes "weighed − region − area − province" as the location's own term in `14_development.txt`.
EU5 then adds the rest of vanilla's formula on top: base −2, vegetation, climate and topography terms, coast (5 × natural
harbour suitability), river (0.5 × river size), road +2, town +2 or city +5. The same weighed value decides town ranks
(`town_ranks` 2-4), holy cities and, in the fork, the Mandate (`celestial_emperor = 7`).

**Every input and its weight** (upstream, unchanged by default):

| Input | Weight | Range on the 1172 save |
|---|---|---|
| A holding in the barony | +8 (`dev_from_holding`) | 0 or 8; 43% of baronies have no holding and get 0 |
| Province size level | +4 per level above 1 (`dev_from_size`) | −4 to +36; 69% are level 1, 13 baronies reach 9-10 |
| Building levels, districts included | +0.5 per level (`dev_from_building`) | 0 to +37.5; castles median 20, p99 55, max 75 |
| County prosperity | +0.1 per point, once per location (`dev_from_prosperity`) | 0 to +10 |
| Several baronies on one location | averaged | |
| One barony on several locations | each location gets its full value | |

**The problem.** CK3 piles nearly all of a county's development into its holding barony, so converted development is a
patchwork: Herat 79 beside Karokh 0, Spoleto 75 beside Camerino 2, where vanilla gives them 20 and 11, 19 and 16. On the 1172
save the spread of final development inside an EU5 province is 8.0 (vanilla 1.7); 3408 converted locations sit at 1 or below
(vanilla 903) while 294 are above 50 (vanilla's highest anywhere is 48). Vanilla's terrain terms are small next to that.

**Fork, `development_balance`: evening out the patchwork.** Works on each converted location's geographic development (the
value written as its terms), grouped by EU5 province or area. Settings in `configurables/dev_balance.txt`.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | As now | As upstream. |
| 2 | Smooth | Value = `own_share` (0.5) × its own + the rest × its EU5 province's mean. Province totals stay the same. |
| 3 | Vanilla-based | Vanilla's value + `deviation_factor` (0.5) × (its CK3 value − its EU5 area's CK3 mean). Vanilla's regional levels come back (Italy, France, East China high); CK3 moves each location up or down. |
| 4 | Smooth, with a floor and a cap | 2, then at least `floor` (60%) of vanilla's value, then no land value above `cap` (43). What's cut off goes to the lowest locations of the same EU5 area, lowest first, never lifting them above the cap. |
| 5 | Vanilla-based, with a cap | 3, then the same cap. |

The **land value** the cap applies to is the geographic value plus base, vegetation, climate, topography and coast (and rivers
with `terrain_development = 3`). Roads and rank come on top in game, so 43 + a city's 5 = 48, vanilla's highest.

**Fork, `terrain_development`: bigger terms for the lay of the land.** Values in `configurables/dev_terrain.txt`, made with the
user's formula from the pop capacity and growth modifiers EU5 gives each trait (`static_modifiers/location.txt`): pop capacity
in % / 30 + growth in % × 0.2. Mediterranean +5 (vanilla +2), farmland +5.3 (+3), mountains −11.7 (−3), desert −6.3 (−3),
coast 2.8 for any port, rivers 1.3 / 2.7 / 4 / 5.3 / 6.7 by size, lake shore 1.5. The file lists every value with vanilla's beside it.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Vanilla's terms | As upstream. |
| 2 | The converter's terms, everywhere | The file's vegetation, climate, topography, coastal and river values replace vanilla's in the global formula written to `14_development.txt` (new keys such as `subpolar` are added). EU5 applies it to every location, converted or not. EU5 always multiplies coast by harbour suitability and river by size, and the formula has no lake key, so those parts follow EU5's rules. |
| 3 | The converter's terms, converted land only | Vanilla's formula stays. Each converted location gets (the file's terms − vanilla's terms) added to its own term. Coast without the harbour factor (`coastal_times_harbor = no`), rivers by size and lake shores all work here. |

- **Rivers.** EU5 keeps them only as a picture, `in_game/map_data/rivers.png` (16384 × 8192, palette). Indices 3-15 are 13 river
  widths; EU5 1.4 uses 4, 5, 11 and 15. For choice 3 the converter reads it row by row beside `locations.png` (the same reader
  as `discoveredBy` 5-6, a few seconds) and gives each location the widest index on it. `river_widths` in `dev_terrain.txt`
  turns that into a river size 1-5. **No game file says which width is which size, so that mapping is a guess, not checked
  in game.**
- **Lake shores.** A land location touching a lake location (`default.map`'s lakes) on the map. EU5 has no modifier for them;
  the +1.5 is the converter's own.

**Fork, `development_inputs` (tick boxes): fix the inputs themselves.** None ticked (the default) keeps upstream's formula.
The numbers are new keys in `dev_weights.txt`.

| Box | What it does |
|---|---|
| `size`: Province size with diminishing returns | `dev_from_size_root` (4.25) × √(levels above 1) instead of 4 per level: size 9 gives +12, not +32. |
| `empty_baronies`: Empty baronies share their county's development | A barony without a holding gets at least `empty_barony_share` (0.5) × the mean of its county's holding baronies, instead of nothing. Each holding barony counts once, however many locations it covers. |
| `buildings`: Buildings with diminishing returns | `dev_from_building_root` (2.25) × √(levels) instead of 0.5 per level: 20 levels give 10 as before, 75 give 19.5, not 37.5. |

**Fork, `development_thresholds`: what town ranks, holy cities and the Mandate look at.**

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | CK3's own | The weighed value, with the ticked inputs. Balancing and terrain don't move towns or holy cities. |
| 2 | The development written for EU5 | The balanced value, with terrain choice 3's difference. |

Note the inputs always reach the thresholds: they change the weighed value itself.

**Order.** `EU5World::prepareDevelopment` runs in `convertLocations` before `importTowns`. It applies the inputs, works out
terrain choice 3's differences, balances, and hands `LocationManager` the written and threshold values. `importDevelopment`
writes them later. Terrain is added after balancing, so it isn't evened out, but the cap counts it.

**Log.** Info lines `N counties measured for their empty baronies.` (`empty_baronies`), `N terms of the development formula
are the converter's.` (terrain 2), `N converted locations have a river, M lie on a lake shore.` (terrain 3), and
`Development of N converted locations (before roads and rank): CK3's mean ..., K at 1 or below, highest ...; written ...`
(whenever a choice other than the defaults is set, apart from the inputs alone).

**Result on the 1172 test save** (the user's other settings, `town_ranks = 3`). These are final development values,
measured with `tools/devstats.py`:
- they leave out roads and EU5's own river term (terrain 3's difference to it is counted);
- they are clamped at 0.

For comparison, vanilla on the same locations: mean 15.1, 903 at 1 or below, max 39, spread 1.7. "Ranks" counts locations
whose rank differs from the defaults' run.

| Run | Mean | ≤ 1 | Max | > 50 | Spread in a province | Herat / Karokh / Spoleto / Camerino / Kraków | Holy cities | Ranks |
|---|---|---|---|---|---|---|---|---|
| defaults | 15.0 | 3408 | 102 | 294 | 8.0 | 79 / 0 / 75 / 2 / 99 | 20 | 0 |
| terrain 2 | 14.6 | 3495 | 107 | 311 | 8.2 | 81 / 0 / 69 / 0 / 102 | 20 | 0 |
| terrain 3 | 15.7 | 3119 | 111 | 359 | 8.5 | 82 / 1 / 69 / 0 / 103 | 20 | 0 |
| terrain 3, thresholds 2 | 15.7 | 3119 | 111 | 362 | 8.5 | the same | 21 | 215 |
| balance 2 | 14.4 | 2044 | 84 | 89 | 4.6 | 52 / 10 / 60 / 9 / 84 | 20 | 0 |
| balance 2, thresholds 2 | 14.4 | 2044 | 84 | 91 | 4.5 | the same | 9 | 280 |
| balance 3 | 15.0 | 1344 | 61 | 16 | 4.6 | 44 / 1 / 42 / 3 / 49 | 20 | 0 |
| balance 4 | 15.4 | 999 | 48 | 0 | 3.9 | 43 / 10 / 48 / 18 / 48 | 20 | 0 |
| balance 5 | 15.0 | 1341 | 48 | 0 | 4.5 | 43 / 1 / 42 / 3 / 48 | 20 | 0 |
| all three inputs | 15.9 | 456 | 58 | 8 | 4.8 | 42 / 14 / 48 / 2 / 58 | 5 | 167 |
| terrain 3 + balance 4 + inputs + thresholds 2 | 16.5 | 524 | 48 | 0 | 4.2 | 35 / 18 / 36 / 7 / 48 | 1 | 407 |

- With every default the output is byte-identical to upstream. No new warnings in any run.
- Terrain 3 found a river in 6338 of 13815 converted locations (11778 of 28573 on the whole map) and a lake shore beside 891.
- Terrain alone makes the patchwork slightly worse: its values are bigger on both ends. The balancing choices are the ones
  that even it out. Balance 4 comes closest to every wish: nothing above 48, a third of the near-zero locations, half the spread.
- **Holy cities.** The thresholds in `holy_sites.txt` (45 and 50) were set for upstream's weighed value. The inputs lower the
  big capitals that reach them (Rome 71.5 → 45.3), so only 5 holy cities are left. With thresholds 2 and a cap of 43, hardly
  any place can reach 45. Lower the thresholds in `holy_sites.txt` with these choices.
- Camerino stays low with balance 3 and 5, because CK3 left it far below its area's mean. `empty_baronies` lifts such places.

**Code.**
- `Configuration`: `TERRAINDEV`, `DEVBALANCE`, `DEVTHRESHOLDS`, `developmentInputs`.
- `mappers::DevWeightsMapper`: the three new keys and the `DevInputs` curves. New `mappers::DevTerrainMapper` and
  `mappers::DevBalanceMapper` for the two new files.
- `EU5::DevelopmentBalance` (new, pure): `smooth`, `vanillaBased`, `applyFloor`, `capAndShare`.
- `DevelopmentManager::getLandTerms()`, `overrideLandTerms()` and `getTerrainDifference()`.
- `LocationManager::setDevelopmentInputs()` and `setDevelopmentOverrides()`.
- `EU5::PngRowReader` (new, split out of `LocationMapLoader`): streams any PNG row by row.
- `LocationMapLoader::loadImages()` reads `rivers.png` alongside. Fixed on the way: a false "inflate is stuck" error when a row
  ended exactly where a data chunk did. EU5's `rivers.png` hit it; `locations.png` happened not to.
- `LocationTemplateLoader::getHarborSuitability()`; `DefaultMapParser` reads `rivers`.
- `EU5World::prepareDevelopment()` and `loadLocationMap()`.
- Tests in `DevelopmentBalanceTests.cpp`, `DevTerrainMapperTests.cpp`, `DevBalanceMapperTests.cpp`, `DevWeightsMapperTests.cpp`,
  `DevelopmentManagerTests.cpp`, `LocationMapLoaderTests.cpp` (a rivers picture, the row reader, a PNG cut into 1-byte chunks)
  and `ConfigurationTests.cpp`.

### Megalopolises (`megalopolises`)
*Commit `49f38b1`.*

**Upstream.** EU5's rank above city is the megalopolis (`common/location_ranks`):
- pop capacity +400 and +50%, four times the burghers and labourers wanted;
- 200 free building levels;
- doom for the country, and a bigger fort limit.

Vanilla's 1337 setup has four: Constantinople, Cairo, Dadu and Hangzhou. The converter counts them toward EU5's city quota,
but only ever hands out towns and cities, so the converted land never has a megalopolis. On the 1172 save only Dadu even
stays a city and a capital (of Y23). Constantinople, Cairo and Hangzhou are villages of countries that rule from elsewhere.

**Fork.** A new option, applied after the towns and cities are chosen (`town_ranks` decides which places are cities). The
choices that look at development use the value the town ranks used (`development_thresholds`). "Independent" means no CK3
liege and no suzerain: in game only a country that isn't a subject may raise a megalopolis.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | None | As upstream. |
| 2 | Vanilla's, where they are still capitals | A vanilla megalopolis stays one if the conversion makes it a city and an independent country's capital. |
| 3 | Vanilla's four, always | Constantinople, Cairo, Dadu and Hangzhou, whoever holds them and whatever CK3 made of them. Up to four places more than EU5's city quota. |
| 4 | The most developed capitals, as many as vanilla had | As many as vanilla had in the converted land (4), for the most developed independent city capitals. |
| 5 | Capitals above the thresholds | Independent city capitals with development of at least `min_development` (75) and a country of at least `min_locations` (20) locations, up to `max_count` (8), the most developed first (`configurables/megalopolis.txt`). |
| 6 | Imperial seats | The capital of every independent empire-rank country, if it is a city. |

Details:
- A vanilla megalopolis keeps vanilla's town setup (`greek_city_port`, `cairo_city`, `chinese_city`, `hangzhou_city`).
  Another keeps what the town ranks gave it.
- Buildings now know the megalopolis rank. `megalopolis = yes/no` in `building_types` is read. A building that doesn't
  mention it goes by what it says about cities, so no farm stands in a megalopolis. This changes nothing unless a megalopolis
  is made.
- **Not checked in game:**
  - EU5 asks for a market centre, a population of 400 and a capital to upgrade a location. Setup ignores that: vanilla's
    Constantinople has 120 pops. Whether a converted megalopolis that isn't a market centre keeps its rank at the start
    still needs checking.
  - This option doesn't raise populations. `population` 2-5 weigh a megalopolis 4 times a village (`rank_megalopolis`).

**Log.** Info `Megalopolises: <locations>.`, and a Debug line per megalopolis saying what it was before.

**Result on the 1172 test save** (the user's other settings, `town_ranks = 3`):

| Choice | Megalopolises |
|---|---|
| 1 (default) | none; output byte-identical to upstream |
| 2, vanilla's where still capitals | Dadu (Y23) |
| 3, vanilla's four | Cairo, Constantinople, Dadu, Hangzhou (three of them were villages); Constantinople, now above city rank, also becomes an importance 3 holy city (`holy_site_cities`) |
| 4, most developed, vanilla's count | Angkor (98), Kraków (91), Baghdad (91), Prague (83) |
| 5, thresholds | the same four, plus Pagan (78) and Kanauj (77) |
| 6, imperial seats | Angkor, Córdoba, Kaesong, Kanauj, Kyoto, London |

Only the ranks of those places change (and the holy city with choice 3). No new warnings.

**Code.**
- `Configuration::MEGALOPOLIS`; `mappers::MegalopolisMapper` (new) for `megalopolis.txt`.
- `LocationManager::pickMegalopolises()` (pure), `raiseMegalopolises()` (after `importTowns`); `CapitalSeat`, `MegalopolisCandidate`.
- `EU5World::surveyCapitalSeats()`.
- `BuildingType` reads `megalopolis`.
- Tests in `LocationManagerTests.cpp`, `MegalopolisMapperTests.cpp`, `BuildingTypeLoaderTests.cpp` and `ConfigurationTests.cpp`.

### Population (`population`, `population_factors`, `pop_types`)
*Commit `59b731d`.*

**Upstream.** Every converted location keeps vanilla's 1337 pops: their sizes and types (peasants, burghers, nobles...) stay
as EU5 has them, and only their culture and faith change to the converted ones. So a place CK3 built up keeps vanilla's
people. On the 1172 save, Kraków (CK3 development 91, a city) has 33 thousand people, Camerino (a village, development 2)
38 thousand. The ranks don't change the people either. 646 of the 717 converted towns and 164 of the 255 converted cities
have no burghers at all, because vanilla had villages there.

**Fork.** Three new options, applied last among the locations (after ranks, megalopolises, buildings and development).
Country culture and religion (`country_culture`, `country_religion`) were already chosen on vanilla's numbers.

`population`: how many people live where.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Vanilla's | As upstream. |
| 2 | Shared out within each area | Each EU5 area keeps vanilla's total. A location's factor is its weight divided by the area's mean weight, kept between `share_min` (0.25) and `share_max` (4); vanilla's size times the factor, then the area is scaled back to its old total. |
| 3 | Shared out within each region | The same per EU5 region, so people also move between the region's areas. |
| 4 | Rescaled | Vanilla's size times (weight / the region's mean weight), kept between `rescale_min` (0.5) and `rescale_max` (2). Totals change. |
| 5 | Modelled from the weights | The converted land keeps vanilla's total, shared out by weight alone; vanilla's map only gives the total. |

With 2-5, a converted location vanilla left empty first gets `empty_location_share` (0.5) times the mean pops of the
peopled locations of its EU5 province (else its area), converted or not, with the same types, cultures and faiths.

`population_factors` (tick boxes, all ticked by default): what makes up a location's weight. An unticked factor counts as 1.

| Box | Factor |
|---|---|
| `development` | `dev_base` (10) + the development the town ranks looked at (CK3's weighed value, or the written one with `development_thresholds = 2`). |
| `rank` | `rank_village` 1, `rank_town` 1.5, `rank_city` 2.5, `rank_megalopolis` 4. |
| `terrain` | (1 + vegetation) × (1 + climate) × (1 + topography): EU5's own pop capacity modifiers, e.g. farmland 1, mediterranean 1.5, mountains -0.5, arctic -0.33. |
| `water` | 1 + `coastal` (0.25, a location with a port) + `river` (0.1) × the river's size (1-5, from `rivers.png`, the same unchecked width mapping as `dev_terrain.txt`). |

`pop_types`: who lives in a place whose rank the conversion changed.

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | Vanilla's | As upstream: every location keeps vanilla's pop types. |
| 2 | Its rank's mix, with new population sizes | As 3, but only when `population` isn't 1. |
| 3 | Its rank's mix, always | Where the converted rank differs from vanilla's, the location takes the type mix of vanilla's locations of its new rank in its EU5 region (else super-region, else the world). Each culture-and-faith group keeps its total; only the split by type changes. |

All numbers are in `configurables/population_weights.txt`.

**Log.** Info `Settling the people.`, the count of empty locations filled, the count that took their rank's mix, and
`Converted population X thousand before, Y after; the biggest ... at ...; burghers Z% of towns and cities.`

**Result on the 1172 test save** (the user's other settings, `town_ranks = 3`; all factors ticked unless said). Population in
thousands over the 13634 converted locations. "Fits development" is the rank correlation between a location's people and
its development; "spread" is the mean, over areas, of the coefficient of variation of location populations.

| Run | Total | Biggest | Fits development | Spread | Kraków / Prague / Paris / Rome / London | Spoleto / Camerino / Herat / Karokh |
|---|---|---|---|---|---|---|
| 1 (default) | 345,344 | Jiaxing 913 | 0.33 | 0.55 | 33 / 66 / 254 / 65 / 42 | 43 / 38 / 7 / 2 |
| 2, within areas | 345,593 | Jiaxing 1212 | 0.53 | 1.02 | 114 / 256 / 559 / 121 / 153 | 69 / 10 / 23 / 1 |
| 2, development only | 345,528 | Jiaxing 1091 | 0.56 | 0.79 | 67 / 144 / 380 / 92 / 64 | 89 / 15 / 18 / 1 |
| 3, within regions | 345,675 | Kunshan 1662 | 0.54 | 1.00 | 117 / 231 / 931 / 200 / 155 | 51 / 7 / 20 / 1 |
| 4, rescaled | 367,163 | Jiaxing 1599 | 0.50 | 0.84 | 67 / 132 / 509 / 131 / 84 | 67 / 19 / 13 / 1 |
| 5, modelled | 344,640 | Minxian 454 | 0.81 | 0.64 | 272 / 273 / 293 / 449 / 250 | 101 / 16 / 74 / 7 |

- With every default the output is byte-identical to upstream. No new warnings in any run.
- 24 of the 35 converted locations vanilla left empty took in people; the other 11 have no peopled location in their province
  or area. The totals of 2, 3 and 5 grow by those (about 250 thousand); 5 then shares out the same total as before.
- 2 and 3 keep vanilla's map and sharpen it: Paris more than doubles. 3 also moves people between areas, so a rich area
  gains at its poorer neighbours' cost (Kunshan, beside Jiaxing, 1.7 million). 4 adds 6% people overall. 5 follows CK3 most
  closely and forgets vanilla's big Chinese cities (Jiaxing 913 → 68): EU5 placed them where CK3's China is less developed.
- A place may get more people than EU5's pop capacity there allows (with 2-4 the biggest grow to 1.2-1.7 million). Food and
  capacity in game aren't checked.
- `pop_types` 3 alone: 1691 converted locations take their new rank's mix. Towns without burghers fall from 646 to 220, cities
  from 164 to 0; burghers are 3.0% of towns' people (was 1.6%) and 7.1% of cities' (was 2.6%). It works both ways. Of the places whose burghers changed, the 649 promoted
  from village or town gain them (91 → 892 thousand), and the 542 demoted ones lose most of theirs (1708 → 97 thousand),
  so the converted land has fewer burghers overall (0.7% → 0.4% of its people). Many vanilla towns have no burghers
  either, hence the 220.
- `pop_types` 2 with `population` 2: the same, on the new sizes (1697 locations, the filled ones included).

**Code.**
- `Configuration::POPULATION`, `Configuration::POPTYPES`, `populationFactors`.
- `mappers::PopulationWeightsMapper` (new) for `population_weights.txt`: `getWeight()`, `getRiverSize()`.
- `EU5::PopulationBalance` (new, pure): `share`, `rescale`, `model`.
- `LocationManager`: `fillEmptyLocations()`, `getPopSizes()`, `resizePops()`, `mixPopTypes()`, `applyTypeMix()` (pure), `rankName()`.
- `EU5World::resizePopulation()`, called at the end of `convertLocations`.
- Tests in `PopulationWeightsMapperTests.cpp`, `PopulationBalanceTests.cpp`, `LocationManagerTests.cpp` and `ConfigurationTests.cpp`.

### Republics and theocracies (`republics_theocracies` and four more)
*Commit `7e0012d`.*

**Upstream.** Only independent realms (and split vassals) become countries. CK3's mayors (republic and merchant governments)
and bishops (theocracy, ecclesiastical) are almost always vassals of a feudal liege. They hold counties or single city and
temple baronies, and they vanish into their liege's country. Vanilla's 1337 Europe has about 120 republics and 78
theocracies, many of them the HRE's free cities and prince-bishoprics (Lübeck is a one-location `catholic_free_city`).
On the 1172 save in CK3's HRE, 461 baronies, 57 counties and 2 duchies are held by mayors or bishops under someone else's
realm (1,500 baronies on the whole map).

**Fork.** Five new options. Republics and theocracies split off just before CK3's realms become countries (after the vassal
split). A split title leaves its liege and takes its counties out of the realm's; a split barony becomes a realm holding only
its own location (its county's holder no longer counts it). A republic keeps its own patricians and a theocracy its bishops:
only those under a realm of another kind leave. A ruler of a realm gets no second country.

`republics_theocracies`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | None | As upstream. |
| 2 | Counts and up | Every holder of a county or more whose government is a ticked kind, under someone else's realm, becomes a country with all he holds there. His primary title (else his highest) names it; his other titles there go under it. A republic duke goes before a republic count under him. |
| 3 | Also the leading baronies | Those, and baronies held by mayors and bishops in someone else's county with at least `min_barony_development` and `min_barony_buildings`, best developed first. One barony per holder (his best). |
| 4 | Also baronies, as many as vanilla has | Those, and the best developed such baronies, without thresholds, until the scope has as many republics and theocracies as vanilla's 1337 setup has there. Vanilla's are counted per kind, by capitals on land CK3's realms take; a country's government comes from its own `government = { type }` or its template's. |

`republics_theocracies_kinds` (tick boxes, both ticked): `republics` (`republic_governments`), `theocracies`
(`theocracy_governments`).

`republics_theocracies_scope`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | CK3's HRE | The realm they leave, or an overlord it was split off from, is an HRE member or the emperor's (or the unshattered Empire). In this save that includes England and Greece. |
| 2 | Vanilla's HRE land and Italy | Their capital lies on land vanilla's 1337 HRE members own, or in `italy_region` (key `italy`). |
| 3 | Europe | Their capital lies on EU5's Europe continent (key `europe`). |
| 4 | Everywhere | Anywhere. |

`republics_theocracies_ties`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | HRE members, else subjects | In CK3's HRE a free member of the Empire, as vanilla's free cities; elsewhere a subject (vassal) of the realm it left. |
| 2 | Subjects | Always a subject of the realm it left; in the HRE it joins only through `hre_subjects`. |
| 3 | Independent | In CK3's HRE a member of the Empire, elsewhere fully independent. |

`republic_baronies_limits` (tick boxes, both ticked, only for choices 3 and 4): `per_liege` lets at most `per_liege_max` (3)
baronies leave one realm; `own_location` skips a barony whose EU5 location also maps from other baronies.

All numbers and lists are in `configurables/republics_theocracies.txt`. A barony's development is what the town ranks weigh
for one barony (`dev_weights.txt`) plus its county's prosperity.

**Log.** Info: the candidates, vanilla's and the conversion's counts (choice 4), `Split off: N republic county, ...; M join
the Empire, K are subjects.` Debug: a line per candidate barony and per split title.

**Result on the 1172 test save** (the user's other settings: `shatter_hre_level = 2`, `split_vassals = 1`). Converted
republics and theocracies are those the converter writes; vanilla's 1337 Europe has about 120 and 78, and its HRE 313 members.

| Run | Split off | Countries | Republics (one-location) | Theocracies | HRE members |
|---|---|---|---|---|---|
| 1 (default) | none; output byte-identical to upstream | 900 | 11 (1) | 12 | 226 |
| 2, counts and up | 13 republic counties (11 Greek ones of `k_hellas`, Benevento, Nicosia), the republic duchy of Aleppo, 6 bishops' counties (Brabant, Saarbrücken, Zeeland, Beirut, Skolt, Viena) | 919 | 25 (3) | 18 | 246 |
| 3, leading baronies | those and 53 baronies | 973 | 78 (40) | 18 | 299 |
| 3, no limits ticked | those and 84 baronies; 9 of them lost their only location's vote and came to nothing | 994 | 100 (58) | 18 | 321 |
| 4, vanilla's count | those and 94 republic and 2 theocracy baronies (vanilla has 119 and 73 in the scope, the conversion 25 and 11) | 1015 | 119 (69) | 20 | 342 |
| 3, scope 2 (vanilla's HRE land and Italy) | 2 republic and 3 bishops' counties, 25 baronies | 929 | 38 (19) | 15 | 254 |
| 4, scope 3 (Europe) | 12 republic and 8 theocracy counts and dukes, 102 baronies; 93 join the Empire, 29 subjects | 1021 | 123 (65) | 22 | 319 |
| 2, scope 4, ties 2 (subjects, everywhere) | 20 republic and 17 theocracy counts and dukes, all subjects | 934 | 31 (3) | 27 | 226 |
| 3, scope 3, ties 3 (independent) | 20 counts and dukes, 62 baronies; 64 join the Empire, the rest free | 981 | 85 (41) | 20 | 290 |

- With every default the output is byte-identical to upstream. No new warnings in any run.
- The barony thresholds: 423 candidate baronies in CK3's HRE (one per mayor or bishop); development median 26, p90 33,
  max 58; building levels median 29 (districts count), so `min_barony_buildings` only keeps out the barest. 30 is about the
  top fifth: 84 candidates, 72 with a location of their own, 53 after `per_liege_max`. They come from all over the Empire,
  up to 3 each from Poland, Bohemia, the Papal State and French duchies: Częstochowa, Terni, Narbonne, Monza, Nijmegen,
  Bergen op Zoom, Épernay...
- Fewer counts split than the save holds, because a republic keeps its patricians: the Greek republic counts under the
  republic `x_d_republic_9320` stay.
- Theocracies stay few: CK3 bishops in this save hold few baronies of their own (18 under lieges of another kind on the whole map),
  so choice 4 can't fill vanilla's theocracy count.
- **Not done:** a one-location republic takes `catholic_republic` like any other converted republic, not vanilla's
  `catholic_free_city` template (`country_template_map.txt` has no rank condition).

**Code.**
- `Configuration::REPUBLICS`, `REPUBLICSCOPE`, `REPUBLICTIES`, `republicsKinds`, `republicBaronyLimits`.
- `mappers::RepublicsTheocraciesMapper` (new) for `republics_theocracies.txt`.
- `EU5::RepublicSplit` (new, pure): `pickBaronies()`, `vanillaGovernmentType()`.
- `EU5World::splitRepublicsTheocracies()`, called in `convertCountries` before `importCK3Realms`.
- `CountryManager::isBaronyRealm()`; `getCapitalLocation()` places a barony realm in its own barony (both now public).
- `LocationManager::assignLocations()`: a barony realm votes for its own location; its county's realm skips that barony.
- `SetupTemplate::governmentType`; `DiplomacyManager::getVanillaMembers()`; `TitleManager::pickSubjectTitle()` is public.
- Tests in `RepublicSplitTests.cpp`, `RepublicsTheocraciesMapperTests.cpp`, `LocationManagerTests.cpp`,
  `SetupTemplateLoaderTests.cpp` and `ConfigurationTests.cpp`.

---

### Unowned land (`uncolonize`, `uncolonize_governments`, `uncolonize_pops`)
*Commit `80ab89e`.*

**Upstream.** Every converted location belongs to the CK3 realm that held most of its baronies. CK3 has no empty land, so
neither has the converted part of the map. Vanilla's 1337 setup leaves about half its peopled locations unowned (14,980 of
28,560): the Siberian forest, the steppe's edges, the Sahel, the north of Scandinavia, Ezo. Their people belong to pop countries
such as the Tavastians (`TAV`, `type = pop`, `add_pops_from_locations`), and the land is there to be colonized. On the 1172 save
the converted tribes (119 realms, 698 locations) have a median development of 0.3, and the steppe hordes hold another 407
locations.

**Fork.** Three new options. After the pops are in (their cultures matched for the old owner) and before the countries pick
their capitals, cultures and religions, the chosen land loses its owner. Realms left with nothing are no countries. An unowned
location is never made a town (it still counts toward vanilla's quota, so the owned land gets the same number of towns and
cities) and is nobody's de jure core.

`uncolonize`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | No | As upstream. |
| 2 | Outskirts | In an eligible realm, each location under `outskirts_max_development` (3) outside the EU5 area of the realm's capital becomes unowned. The capital is the CK3 capital barony's location, else the area the realm holds most of. |
| 3 | Whole small realms | An eligible realm with at most `realm_max_locations` (10) locations averaging under `realm_max_development` (3) loses them all. |
| 4 | Outskirts and whole small realms | 3, then 2 for the realms left. |
| 5 | Where vanilla has no owner | In an eligible realm, each location none of vanilla's 1337 countries owns (no `own_` list; a pop country's `add_pops_from_locations` owns nothing). |

`uncolonize_governments` (only choice 5 looks at it): **1** (default) tribes and hordes: only realms whose EU5 government
(`government_map.txt`) is in the `governments` list (`tribe`, `steppe_horde`); 2 any government: every realm loses vanilla's
empty land. Choices 2-4 always use the list.

`uncolonize_pops`: **1** (default) pop countries: the uncolonized locations are grouped by the culture most of their people
belong to and by EU5 region, and each group becomes a pop country like vanilla's: `type = pop`, `add_pops_from_locations`, the
template `country_template_map.txt` gives a tribe of its religion there, `discovered_areas` its own areas,
`starting_technology_level = 0`, a tribal government with `ruler = random`. Its religion is the one most of its people follow,
its tag a generated one, its name and adjective its culture's name, its colour muted and fixed by tag. 2 nobody: the pops live
in unowned locations with no country.

Development is CK3's weighed development (`dev_weights.txt`), what the town ranks see before `development_inputs` and
`development_balance`. All thresholds and the government list are in `configurables/uncolonize.txt`.

**Log.** Info: `N locations of M of K eligible realms are nobody's now.`, the realms left with no location, `N pop countries
hold the people of unowned land`. Debug: a line per realm that loses land.

**Result on the 1172 test save** (the user's other settings). 169 realms are tribes or hordes.

| Run | Unowned locations | Realms losing land | Countries | Pop countries (largest) |
|---|---|---|---|---|
| 1 (default) | none; output byte-identical to upstream | | 900 | 0 |
| 2, outskirts | 265 | 46 (Buryatia 35 of 82, Gobir 29 of 48, Takrur 19 of 36, Songhay 17 of 45) | 900 | 51 (19 locations: Kyrgyz, Soninke, Wolof) |
| 3, whole small realms | 167 | 70, all gone (the steppe's Kazakh, Bugurslan, Sighnaq and Gobi chiefs) | 830 | 28 (34) |
| 4, both | 408 | 103 | 830 | 63 (47: Kyrgyz in Siberia; Mongolian 32, Tuvan 27) |
| 5, where vanilla has no owner | 197 | 37 (Aynumosir 27 of 38, Buryatia 32, the Sami's Aarjetje 16 of 19, Yugra 9 of 11) | 881 | 26 (33) |
| 5, any government | 867 | 120 of 640 realms | 862 | 102 (66: Ainu; Sami 52, Temne 27, Formosan 23) |
| 2, nobody | 265 | 46 | 900 | 0 |

- With every default the output is byte-identical to upstream. No new warnings in any run.
- No unowned location is a town or anyone's core in any run; every unowned location with people went to a pop country (25
  peopleless ones in the any-government run need none).
- Pop countries' templates: `eurasian_tribe`, `subsaharan_tribe`, `eurasian_orthodox_tribe`, `eurasian_muslim_tribe`,
  `asia_advanced_tribe` and their kin.
- **Unverified in game:** whether EU5 lets these locations be colonized as it does vanilla's empty land, and whether a pop
  country with a new tag and no coat of arms shows well (EU5 should make up a coat of arms).

**Code.**
- `Configuration::UNCOLONIZE`, `UNCOLONIZEGOVERNMENTS`, `UNCOLONIZEPOPS`.
- `mappers::UncolonizeMapper` (new) for `uncolonize.txt`.
- `EU5::Uncolonize` (new, pure): `pickUncolonized()`, `dominant()`, `pickColor()`.
- `EU5World::uncolonize()` in `convertCountries` after `importPops`; `makePopCountries()` at the end of `convertCountries`;
  `namePopCountries()` once the cultures are named; `getPopCountries()`.
- `LocationManager::setUncolonized()`: `importTowns` and `assignDeJureCores` skip those locations.
- `OUT::outPopCountrySetup()`; `exportCountries` writes pop countries' setups and definitions.
- Tests in `UncolonizeTests.cpp`, `UncolonizeMapperTests.cpp` and `ConfigurationTests.cpp`.

---

### Building countries: banks, the Hansa, Japanese clans (`banks_hansa`, `banks_hansa_sites`, `japanese_clans`)
*Commit `a6b2cd8`.*

**Upstream.** Vanilla has 150 countries with `type = building`: they own no land, only buildings in other countries' towns
(`07_cities_and_buildings.txt`: `hanseatic_kontor = { tag = HSA level = 2 location = riga }`). They are the Hanseatic League
(HSA, seat Lübeck: 40 active buildings, 36 of them kontors; vanilla comments out 32 more with `#not a town or city`), the
Florentine banks Peruzzi, Bardi and Acciaioli (PRZ, BRD, ACC: 24 banking offices), and 145 Japanese clans and imperial courts
(787 yakata, shoen and yamashiro in CK3's land, in the `japanese_shogunate` and `shinto` organizations led by JAP).
`VanillaSetupLoader::filterCountries` writes a building country as not present once CK3 takes its seat, and its buildings
go with the converted locations.

**Fork.** Three new options. After the towns and the characters are made, `EU5World::convertBuildingCountries` brings these
countries back. A kept vanilla tag keeps vanilla's setup (rulers, dynasty, templates) and its seat; `filterSetup` lets it stay.
Its buildings in CK3's land go into the locations with its tag; buildings also stand on land `uncolonize` left unowned.

`banks_hansa`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | No | As upstream. |
| 2 | Vanilla's, at vanilla's sites | HSA, PRZ, BRD and ACC (`hansa_tags`, `bank_tags`) keep their buildings at vanilla's sites, as `banks_hansa_sites` allows. A seat that is no town moves to the most developed town among its own sites. |
| 3 | Vanilla's, at sites picked from the conversion | The same tags, and as many buildings of each type as vanilla has in CK3's land, with vanilla's levels (biggest at the best site), at the most developed towns and cities that fit: for the Hansa in `hansa_regions`, for the banks anywhere, both only where the owner's religion is of `religion_groups` (Christian). A tag keeps its vanilla seat if that is still a fitting town; otherwise the best site, for a bank the best fitting town in `bank_seat_regions` (Italy) that no other bank moved to. A location holds one banking office, whichever bank's. |

`banks_hansa_sites` (only with 2): 1 all of vanilla's sites, villages too; **2** (default) only sites that are still towns
or cities, which follows vanilla, since it comments out its own Hansa buildings in villages; 3 a building in a village moves to
the most developed town of the same EU5 area that has no building of that type yet, and goes if there is none.

`japanese_clans`:

| Value | Launcher text | What it does |
|---|---|---|
| **1** (default) | No | As upstream. |
| 2 | Vanilla's clans | Every vanilla building country with `include = "japanese_clan"` (the clans and both imperial courts) whose seat CK3 took stays, with all its buildings there. |
| 3 | Clans from CK3 | Every CK3 holder of converted land under a liege, of a government in `clan_governments` (`japan_feudal_government`, `japan_administrative_government`), who rules no country, becomes a clan: a generated tag named after their primary title, their CK3 character as ruler (made as for any country), culture and religion from them, `include = "japanese_clan"` and reform `japanese_clan`, a yakata at their seat, then `clan_shoen` shoen and `clan_yamashiro` yamashiro (2 each) at their other locations, most developed first. Those holding a duchy or more are the `shugo_daimyo`. |

With either Japanese choice, `japanese_shogunate` and `shinto` are written as in vanilla: members the clans (and, with 2, the
imperial courts as `japanese_emperor`, and vanilla's `shugo_daimyo` among those kept) plus the shogun, the converted owner of
vanilla JAP's capital (Kyoto), who leads the shogunate; vanilla's laws, areas and creation dates. Without a shogun there is no
shogunate.

All tags, regions and numbers are in `configurables/building_countries.txt`.

**Log.** Info: `The Hansa and the banks: N buildings in CK3's land.`, `N Japanese clans with M buildings, under the shogun TAG.`
Debug: per tag, how many of its buildings it keeps and its seat; a seat that moved.

**Result on the 1172 test save** (the user's other settings).

| Run | Kept | Buildings in CK3's land | Notes |
|---|---|---|---|
| defaults | none; output byte-identical to upstream | 0 | |
| `banks_hansa = 2`, sites 1 (all) | HSA (Lübeck), PRZ, ACC (Florence), BRD | 64: Hansa 40, banks 24; 37 in villages | BRD's seat Prato is a village: it moves to Paris, its best town |
| `banks_hansa = 2`, sites 2 (default) | the same | 27: Hansa 11, banks 16 | |
| `banks_hansa = 2`, sites 3 | the same | 51: Hansa 29, banks 22, all in towns and cities | BRD moves to Córdoba |
| `banks_hansa = 3` | HSA (Lübeck), PRZ, ACC (Florence), BRD (Caserta) | 64, all in towns and cities | see below |
| `japanese_clans = 2` | 145 clans and courts | 787 (760 in villages, as in vanilla) | shogunate and shinto of 146 under JAP |
| `japanese_clans = 3` | 48 clans made from CK3 | 195 (189 in villages) | shogunate and shinto of 49 under JAP |
| `banks_hansa = 3`, `japanese_clans = 3` | both of the above | 259 | |

- With every default the output is byte-identical to upstream. No new warnings in any run.
- With `banks_hansa = 3`, the Hansa's 36 kontors went mostly to Lesser Poland and Silesia (Kraków, Wieliczka, Nowy Sącz,
  Częstochowa, Wrocław, Opole...), plus Cologne, Trier, Liège, Maastricht, Ypres, Osnabrück, Lübeck. EU5's
  `north_german_region` reaches Poland, and the player's Piast towns are the most developed there. Narrow `hansa_regions` for
  a more northern League. The banks' offices went to Rome, Naples, Palermo, Paris, Orléans, Prague, Plzeň, Cologne, Córdoba
  and other cities.
- CK3's Japan in this save: `e_japan` (JAP, 281 locations) with about 67 vassals of Japanese governments (4 dukes, 58 counts,
  5 barons) and the independent duchy of Hokurikudo; 48 of those holders hold converted land and rule no country of their own.
- **Unverified in game:** whether EU5 keeps foreign buildings in villages (`banks_hansa_sites = 1`; clan buildings stand in
  villages in vanilla too); whether the shogunate works under a converted JAP, which has no `shogunate` reform; coats of arms of
  the new clan tags.

**Code.**
- `Configuration::BANKSHANSA`, `BANKSHANSASITES`, `JAPANESECLANS`.
- `mappers::BuildingCountriesMapper` (new) for `building_countries.txt`.
- `EU5::BuildingCountries` (new, pure): `placeVanillaBuildings()`, `pickSites()`, `spreadBuildings()`, `pickCapital()`,
  `planClanBuildings()`.
- `EU5World::convertBuildingCountries()`, called in `convertCK3World` after the characters; `getBuildingCountries()`; the
  Japanese organizations join the rest after `convertDiplomacy`.
- `VanillaSetupLoader::filterSetup()` takes the kept building tags; `VanillaCountry::setCapital()`.
- `Building::tag`: a building country's building; `outCitiesAndBuildings` writes it even on unowned land.
- `InternationalOrganization::areas`; `OUT::outBuildingCountrySetup()`; `CharacterManager::getCharacter()` is public.
- Tests in `BuildingCountriesTests.cpp`, `BuildingCountriesMapperTests.cpp` and `ConfigurationTests.cpp`.

---

## New and changed files

**Configuration keys** (in `configuration.txt`, written by the launcher; defaults as in `configuration-example.txt`):
```
town_ranks = "1"
country_culture = "1"
country_religion = "1"
holy_sites = "1"
holy_site_cities = "2"
holy_site_buildings = "2"
hre_subjects = "1"
guelphs_ghibellines = "1"
guelphs_ghibellines_situation = "1"
discoveredBy = "1"   # upstream key; the fork adds choices 3-6
celestial_emperor = "1"   # upstream key; the fork adds choices 5-7
middle_kingdom_members = "1"
terrain_development = "1"
development_balance = "1"
development_inputs = { }   # tick boxes: any of "size" "empty_baronies" "buildings"
development_thresholds = "1"
megalopolises = "1"
population = "1"
population_factors = { "development" "rank" "terrain" "water" }   # tick boxes
pop_types = "1"
republics_theocracies = "1"
republics_theocracies_kinds = { "republics" "theocracies" }   # tick boxes
republics_theocracies_scope = "1"
republics_theocracies_ties = "1"
republic_baronies_limits = { "per_liege" "own_location" }   # tick boxes
uncolonize = "1"
uncolonize_governments = "1"
uncolonize_pops = "1"
banks_hansa = "1"
banks_hansa_sites = "2"
japanese_clans = "1"
```

**New data files** (`configurables/`):

| File | Read by | Contents |
|---|---|---|
| `location_rank_map_big_castles.txt` | `town_ranks = 3` | Extra rank rules read before `location_rank_map.txt`: big castles may be cities. |
| `holy_sites.txt` | `holy_sites` = 2 or 3 | Importance, holy cities, `keep_gods`, location fixes, type rules, buildings. |
| `guelphs_ghibellines.txt` | `guelphs_ghibellines = 4` | Threshold and the weight of each tie to the emperor or the Pope. |
| `discovery_range.txt` | `discoveredBy` = 5 or 6 | How many area steps a country sees around its own, by rank (county 1, duchy 2, kingdom 3, empire 4). |
| `dev_terrain.txt` | `terrain_development` = 2 or 3 | Development values for vegetation, climate, topography, coast, river sizes and lake shores; the rivers.png width to river size mapping. |
| `dev_balance.txt` | `development_balance` = 2-5 | `own_share`, `deviation_factor`, `floor`, `cap`. |
| `megalopolis.txt` | `megalopolises = 5` | `min_development`, `min_locations`, `max_count`. |
| `republics_theocracies.txt` | `republics_theocracies` = 2-4 | Which CK3 governments are republics and theocracies, `min_barony_development`, `min_barony_buildings`, `per_liege_max`, the scope's `italy` region and `europe` continent. |
| `building_countries.txt` | `banks_hansa` 2-3, `japanese_clans` 2-3 | `hansa_tags`, `bank_tags`, `hansa_regions`, `bank_seat_regions`, `religion_groups`, `clan_governments`, `clan_shoen`, `clan_yamashiro`. |
| `uncolonize.txt` | `uncolonize` = 2-5 | `governments` whose land goes, `outskirts_max_development`, `realm_max_development`, `realm_max_locations`. |
| `population_weights.txt` | `population` = 2-5 | `dev_base`, rank factors, vegetation/climate/topography values, `coastal`, `river`, `river_widths`, `share_min/max`, `rescale_min/max`, `empty_location_share`. |

**Changed data files:**
- `vassal_splitoff.txt` has a new key, `count_min_counties = 2`, read only by `split_vassals = 6`.
- `dev_weights.txt` has three new keys, `dev_from_size_root = 4.25`, `dev_from_building_root = 2.25` and
  `empty_barony_share = 0.5`, used only for the `development_inputs` boxes that are ticked.

**Launcher files:** `fronter-options.txt` (the options) and every `options_l_*.yml` (their texts and tooltips; English in
all languages for now).

## Building and testing
As for upstream (see [README.md](README.md)); on Windows, with Visual Studio 2022 and its C++ workload (toolset v143):
```
git submodule update --init --recursive
MSBuild.exe -m -p:Configuration=Release CK3ToEU5.sln
```
The converter goes to `Release\CK3ToEU5\` and the launcher to `Release\ConverterFrontend.exe`. To run the tests, run
`CK3ToEU5Tests.exe` from inside `Release-Tests\`.

The `Fronter` submodule comes from the fork's own Fronter repository (see [the launcher](#the-launcher-fronter)). In a
clone made before that change, run `git submodule sync Fronter` once, then `git submodule update --init --recursive`.

The launcher reads its options and texts from `Release\Configuration\`, which the build fills from
`CK3ToEU5/Data_Files/` (`Copy_Files.bat`). After changing `fronter-options.txt` or an `options_l_*.yml`, build again (or
copy them there), or the launcher shows the old texts or bare keys such as `BANKSHANSA`.

## Changelog
Newest first. Every change was tested with the unit tests and a full conversion of the test save.

| Commit | Change | Kind |
|---|---|---|
| `FORKHASH` | Launcher: Fronter submodule moved to WhiteRed14/Fronter `ck3toeu5-fork`, whose `10cc8f3` makes option boxes grow to fit all their choices | Launcher fix |
| `a6b2cd8` | Vanilla's banks, the Hansa and Japanese clans kept or made from CK3: `banks_hansa`, `banks_hansa_sites`, `japanese_clans` | Options |
| `80ab89e` | Thinly settled land left unowned, with pop countries: `uncolonize`, `uncolonize_governments`, `uncolonize_pops` | Options |
| `7e0012d` | Republics and theocracies under a liege become countries: `republics_theocracies` and four more | Options |
| `59b731d` | How many people live where, and their pop types: `population`, `population_factors`, `pop_types` | Options |
| `5b68c8d` | `dev_terrain.txt`: hills, plateau and wetlands only slow growth in EU5 (smaller values) | Data fix |
| `49f38b1` | Which places become megalopolises: `megalopolises` | Option |
| `253a0b9` | Development: `terrain_development`, `development_balance`, `development_inputs`, `development_thresholds` | Options |
| `cbac99b` | Who takes the Mandate of Heaven and who is in the Middle Kingdom: `celestial_emperor` 5-7, `middle_kingdom_members` | Options |
| `a54e88f` | What countries know of the world: `discoveredBy` 3-6 | Option (new choices) |
| `458a693` | Who joins the Guelphs and Ghibellines: `guelphs_ghibellines`, `guelphs_ghibellines_situation` | Options |
| `7bd0d1a` | Down to counties: `shatter_hre_level` and `shatter_level` 3-4, `split_vassals` 4-6 | Options (new choices) |
| `d83e032` | Which subjects of HRE members join the Empire: `hre_subjects` | Option |
| `db847d1` | Holy site conversion: `holy_sites`, `holy_site_cities`, `holy_site_buildings` | Options |
| `58a3a4a` | Whose faith a country takes: `country_religion` | Option |
| `edc2223` | Whose culture a country takes: `country_culture` | Option |
| `e07e7ce` | How towns and cities are chosen: `town_ranks` | Option |
| `5875135` | Rulers placed before consorts and heirs | Always on (bug fix) |
| `09a5e5f` | New cultures get all their ancestors' culture groups | Always on |
| `25665f7` | Cadet houses merge into their dynasty's main house | Always on |
| `f65e141` | In-game cultures named like an EU5 culture become that culture | Always on |
