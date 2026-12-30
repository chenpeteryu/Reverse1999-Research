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
        if (strike.action.skill==31410131) hit.power+=.15*Eureka(strike.actor);
    }
    static void Enter(Context ctx,EntityRuntime& u,const Passives& p)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        if (u.powerInfos.contains(1))
        {
            auto& power=u.powerInfos.at(1);
            int bonus=0;
            if (p.contains(30790141)||p.contains(30650141)||p.contains(31080141)) bonus=1;
            if (p.contains(31050143)||p.contains(31130141)) bonus=2;
            if (p.contains(31410142)) bonus=5;
            if (bonus)
            {
                power.max+=bonus;
                events.push_back({{"type","powerMaxAdd"},{"actor",u.entityId},{"powerId",1},{"delta",bonus},{"max",power.max}});
            }
            if (p.contains(30650161)) ChangeEureka(w,u,1,events,"entry");
            if (p.contains(30740141)) ChangeEureka(w,u,2,events,"entry");
            if (p.contains(31170143)) ChangeEureka(w,u,4,events,"entry");
        }
    }
    static void RoundUnit(Context ctx,EntityRuntime& u,const Passives& p)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        if (p.contains(31130141)||p.contains(31080141)) ChangeEureka(w,u,4,events,"roundStart");
        if (p.contains(30650161)) ChangeEureka(w,u,1,events,"roundStart");
        if (p.contains(31410141) && u.powerInfos.contains(1))
            ChangeEureka(w,u,static_cast<int>(u.powerInfos.at(1).max)-Eureka(u),events,"roundStart");
    }
    static void Finish(Context ctx,EntityRuntime& actor,const Action& a,const Passives&,int level)
    {
        auto& w=ctx.world;
        auto& events=ctx.events;
        const auto skill=a.skill;
        const auto group=skill/10;
        const bool hero=actor.characterId=="character.37";
        if (skill==30790131) ChangeEureka(w,actor,-SixCost(level),events,"ritual");
        if (skill==30650131 || group==3084012) ChangeEureka(w,actor,2,events,"skill");
        if (skill==30840131) ChangeEureka(w,actor,3,events,"ritual");
        if (skill==30740131)
        {
            for (auto& u:w.battle.entities)
                if (Active(u) && u.team==actor.team && u.entityId!=a.actor) ChangeEureka(w,u,1,events,"allyRitual");
            ChangeEureka(w,actor,4,events,"ritual");
        }
        if (hero && a.skill!=30660181) ChangeEureka(w,actor,a.skill==30660131?(level>=5?5:level>=3?4:3):1,events,"cast");
        if (a.payload.value("extraAction",false))
            for (auto& u:w.battle.entities)
                if (u.team==actor.team && u.entityId!=a.actor && u.characterId=="character.37")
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
            if (d.contains("insight") && d.at("insight").value(u.entityId,0)>0) kinds.insert(306601311);
            if (kinds.size()>=4) qualifying=true;
        }
        if (qualifying)
            for (auto& u:w.battle.entities)
                if (u.team=="ally" && roster.at(u.characterId).contains(30790141))
                    ChangeEureka(w,u,d.value("portrays",Json::object()).value(u.characterId,0)>=2?2:1,events,"fourBuffs");
    }
    static int SixCost(int level) { return level>=5?4:level>=1?5:6; }
};
}
