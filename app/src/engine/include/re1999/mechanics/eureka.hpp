#pragma once
#include "inspiration_pool.hpp"

namespace re1999::battle::local
{
inline int Eureka(const EntityRuntime& u)
{
    auto it=u.powerInfos.find(1);
    return it==u.powerInfos.end()?0:static_cast<int>(it->second.num);
}

inline bool ChangeEureka(World& w,EntityRuntime& u,int delta,Events& events,const char* reason)
{
    if (!mechanics::Enabled(w.mechanics,"eureka")) return false;
    if (!delta || !u.powerInfos.contains(1) || u.dead || !u.inList || u.listType!="normal") return false;
    auto& p=u.powerInfos.at(1);
    const auto before=p.num;
    if (before+delta<0) return false;
    p.num=std::min(p.max,before+delta);
    const auto spent=std::max<std::int64_t>(0,before-p.num);
    const auto converted=mechanics::ConvertSpent(w,u,spent);
    events.push_back({{"type","powerChange"},{"powerId",1},{"actor",u.entityId},{"reason",reason},
        {"before",before},{"after",p.num},{"max",p.max},{"delta",p.num-before},
        {"overflow",before+delta-p.num},{"inspiration",converted}});
    return p.num!=before;
}

}

namespace re1999::battle::local::mechanics
{
struct Power : Module
{
    static constexpr const char* Id="eureka";
    static void Modify(const Strike& strike,Hit& hit)
    {
        if (traits::Has("powerScaling",strike.action.skill)) hit.power+=.15*Eureka(strike.actor);
    }
    static void Enter(Context ctx,EntityRuntime& u,const Passives& p)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        if (u.powerInfos.contains(1))
        {
            auto& power=u.powerInfos.at(1);
            int bonus=0;
            if (traits::Match("powerCap1",p)) bonus=1;
            if (traits::Match("powerCap2",p)) bonus=2;
            if (traits::Match("powerCap5",p)) bonus=5;
            if (bonus)
            {
                power.max+=bonus;
                events.push_back({{"type","powerMaxAdd"},{"actor",u.entityId},{"powerId",1},{"delta",bonus},{"max",power.max}});
            }
            if (traits::Match("powerEntryAndRound1",p)) ChangeEureka(w,u,1,events,"entry");
            if (traits::Match("powerEntry2",p)) ChangeEureka(w,u,2,events,"entry");
            if (traits::Match("powerEntry4",p)) ChangeEureka(w,u,4,events,"entry");
        }
    }
    static void RoundUnit(Context ctx,EntityRuntime& u,const Passives& p)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        if (traits::Match("powerRound4",p)) ChangeEureka(w,u,4,events,"roundStart");
        if (traits::Match("powerEntryAndRound1",p)) ChangeEureka(w,u,1,events,"roundStart");
        if (traits::Match("powerRoundFill",p) && u.powerInfos.contains(1))
            ChangeEureka(w,u,static_cast<int>(u.powerInfos.at(1).max)-Eureka(u),events,"roundStart");
    }
    static void Finish(Context ctx,EntityRuntime& actor,const Action& a,const Passives&,int level)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        const auto skill=a.skill;
        const auto group=skill/10;
        const bool hero=w.mechanics.contains("geometryActors") && w.mechanics.at("geometryActors").contains(actor.entityId);
        if (traits::Has("debuffRitual",skill)) ChangeEureka(w,actor,-SixCost(level),events,"ritual");
        if (traits::Has("powerSkill2",skill) || traits::Has("powerGroup2",group)) ChangeEureka(w,actor,static_cast<int>(traits::Ranked("powerGain",skill,2)),events,"skill");
        if (traits::Has("powerRitual3",skill)) ChangeEureka(w,actor,3,events,"ritual");
        if (traits::Has("powerShare",skill))
        {
            for (auto& u:w.battle.entities)
                if (Active(u) && u.team==actor.team && u.entityId!=a.actor) ChangeEureka(w,u,1,events,"allyRitual");
            ChangeEureka(w,actor,4,events,"ritual");
        }
        if (hero && !traits::Has("geometryFollow",a.skill)) ChangeEureka(w,actor,traits::Has("geometryRitual",a.skill)?(level>=5?5:level>=3?4:3):1,events,"cast");
        if (a.payload.value("extraAction",false))
            for (auto& u:w.battle.entities)
                if (u.team==actor.team && u.entityId!=a.actor && w.mechanics.contains("geometryActors") && w.mechanics.at("geometryActors").contains(u.entityId))
                    ChangeEureka(w,u,1,events,"allyExtra");
    }
    static void End(Context ctx,const Roster& roster)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        auto& d=w.mechanics;
        bool qualifying=false;
        for (const auto& u:w.battle.entities)
        {
            if (!Active(u)||u.team!="ally") continue;
            std::set<int> kinds;
            for (const auto& mark:d.at("timed"))
                if (mark.at("target")==u.entityId && (mark.value("positive",false) ||
                    mark.at("id")==5022 || mark.at("id")==600101))
                    kinds.insert(mark.value("buffGroup",mark.at("id").get<int>()));
            if (d.contains("sturdy") && d.at("sturdy").value(u.entityId,0)>0) kinds.insert(302);
            if (d.contains("insight") && d.at("insight").value(u.entityId,0)>0) kinds.insert(-3);
            if (kinds.size()>=4) qualifying=true;
        }
        if (qualifying)
            for (auto& u:w.battle.entities)
                if (u.team=="ally" && traits::Match("debuffCount",roster.at(u.characterId)))
                    ChangeEureka(w,u,d.value("portrays",Json::object()).value(u.characterId,0)>=2?2:1,events,"fourBuffs");
    }
    static int SixCost(int level) { return level>=5?4:level>=1?5:6; }
};
}
