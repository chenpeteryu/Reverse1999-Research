#pragma once
#include <cstdint>
#include "mechanics/bindings.hpp"

namespace re1999::battle::local
{
// Verified subsets of 4.2.0 / 190. Never interpret an unknown behavior as damage.
struct Support
{
    enum Target { None, Party, Lowest, Selected, Self, Opponents } target = None;
    double attack = 0, maxHp = 0, missing = 0, lowHpExtra = 0, critBonus = 0;
    double defense = 0, mdefense = 0;
    double secondHeal = 0, regeneration = 0;
    int turns = 0;
    bool sturdy = false, noCrit = false, secondSturdy = false;
};

inline Support SupportFor(std::int64_t skill)
{
    Support s;
    const auto group = skill / 10;
    const auto rank = skill % 10;
    if (rank < 1 || rank > 3) return s;
    const auto& table=traits::Rules().support;
    const auto it=table.find(std::to_string(group));
    if (it==table.end()) return s;
    const auto& row=*it;
    const auto target=row.value("target","party");
    s.target=target=="selected"?Support::Selected:target=="lowest"?Support::Lowest:
        target=="self"?Support::Self:Support::Party;
    auto amount=[&](const char* key) {
        if (!row.contains(key)) return 0.0;
        const auto& value=row.at(key);
        return (value.is_array()?value.at(static_cast<size_t>(rank-1)):value).get<double>();
    };
    s.attack=amount("attack");
    s.maxHp=amount("maxHp");
    s.missing=amount("missing");
    s.lowHpExtra=amount("lowHpExtra");
    s.critBonus=amount("critBonus");
    s.regeneration=amount("regeneration");
    s.turns=row.value("turns",0);
    s.sturdy=row.value("sturdy",false);
    s.noCrit=row.value("noCrit",false);
    s.secondHeal=amount("secondHeal");
    s.secondSturdy=amount("secondSturdy")>0;
    return s;
}
}
