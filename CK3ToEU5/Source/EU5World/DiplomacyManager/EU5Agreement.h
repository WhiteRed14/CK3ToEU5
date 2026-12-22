#ifndef EU5_AGREEMENT_H
#define EU5_AGREEMENT_H
#include "Date.h"
#include <optional>
#include <string>
#include <vector>

/* What we write into 12_diplomacy.txt, 15_international_organizations.txt and 16_wars.txt. EU5 knows subjects as dependencies
 * with a subject_type (vassal, fiefdom, tributary, dominion...), alliances as scripted_mutual relations, and the HRE, the Church
 * and the Middle Kingdom as organizations.
 */

namespace EU5
{
struct Agreement
{
	std::string type = "dependency";
	std::string first;  // overlord
	std::string second; // subject
	std::string subjectType;
	std::optional<date> startDate;
	std::string relation; // scripted_mutual's type: alliance
	bool operator==(const Agreement& rhs) const = default;
};

// 16_wars.txt. A participant joins its side at someone's request: the leaders on their own (Instigator, Target), a subject at its
// overlord's call, anyone else as the leader's ally.
struct WarParticipant
{
	std::string tag;
	std::string reason; // Instigator, Target, Subject, Scripted
	std::string caller; // the side's leader, for all but the leader
	std::string which;  // alliance, for Scripted
	bool operator==(const WarParticipant& rhs) const = default;
};

struct War
{
	std::vector<WarParticipant> attackers; // leader first
	std::vector<WarParticipant> defenders;
	std::string targetLocation; // what the attacker wants: a location of the defenders'
	date startDate;
	date actionDate;
};

struct Truce
{
	std::string first;
	std::string second;
	date startDate;
	int months = 0;
	bool operator==(const Truce& rhs) const = default;
};

// 18_opinions.txt and 20_rivals.txt: first feels this way about second.
struct Opinion
{
	std::string first;
	std::string second;
	std::string type; // opinion_good_relations, opinion_angry...
	auto operator<=>(const Opinion& rhs) const = default;
};

struct Rivalry
{
	std::string first; // the one doing the rivaling
	std::string second;
	auto operator<=>(const Rivalry& rhs) const = default;
};

struct InternationalOrganization
{
	std::string type; // hre, catholic_church, middle_kingdom, tribal_confederation...
	std::vector<std::string> members;
	std::string leader;
	std::optional<date> creationDate;
	std::vector<std::pair<std::string, std::vector<std::string>>> roles; // emperor = { UBV } elector = { BOH SWB } free_city = { ... }
	std::vector<std::string> regions;												// The Middle Kingdom claims China by region.
	std::vector<std::string> areas;													// Fork (plan 2): the shogunate claims Japan by area.
	std::vector<std::string> locations;												// The HRE's lands, as a plain location list.
	std::vector<std::string> laws;
	std::vector<std::pair<std::string, std::string>> variables; // imperial_authority = 5, religion = religion:orthodox
};
} // namespace EU5

#endif // EU5_AGREEMENT_H
