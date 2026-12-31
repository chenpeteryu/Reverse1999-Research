#pragma once
#include "re1999/battle_session.hpp"
#include <algorithm>
#include <stdexcept>

namespace re1999::battle::local::tuning
{
// Independent from entity exPoint. Only the match owns mutable state.
inline Json FirstMelody()
{
    return {{"id",1},{"power",15},{"cap",99},{"recover",5},{"play",4},{"move",3},{"merge",2},
            {"skills",Json::array({
                {{"id",30010201},{"effect","upgrade"},{"costs",{40,50,60}},{"uses",0},{"cd",1},{"ready",1}},
                {{"id",30010202},{"effect","reroll"},{"costs",{25,25,25}},{"uses",0},{"cd",0},{"ready",1}}
            })}};
}
inline int Gain(Json& t,int plays,int moves,int merges,bool begin=false)
{
    const int amount=plays*t.at("play").get<int>()+moves*t.at("move").get<int>()+
        merges*t.at("merge").get<int>()+(begin?t.at("recover").get<int>():0);
    int power=std::min(t.at("cap").get<int>(),t.at("power").get<int>()+amount);
    t["power"]=power;
    return power;
}
inline Json& Spend(Json& t,int id,int round)
{
    for (auto& skill:t.at("skills"))
    {
        if (skill.at("id")!=id) continue;
        int uses=skill.at("uses").get<int>();
        const auto& costs=skill.at("costs");
        int cost=costs.at(std::min(static_cast<size_t>(uses),costs.size()-1)).get<int>();
        if (round<skill.at("ready").get<int>()) throw std::runtime_error("TUNING_COOLDOWN");
        if (t.at("power").get<int>()<cost) throw std::runtime_error("TUNING_POWER");
        t["power"]=t.at("power").get<int>()-cost;
        skill["uses"]=uses+1;
        skill["ready"]=round+skill.at("cd").get<int>();
        return skill;
    }
    throw std::runtime_error("UNKNOWN_TUNING");
}
}
