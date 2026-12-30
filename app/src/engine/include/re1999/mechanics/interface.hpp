#pragma once
#include "re1999/combat_math.hpp"
#include <functional>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace re1999::battle::local::mechanics
{
using Passives=std::set<int>;
using Roster=std::map<std::string,Passives>;
struct Context { World& world; Events& events; };
struct Strike
{
    const Json& data;
    const EntityRuntime& actor;
    const EntityRuntime& victim;
    const Action& action;
    double missingFraction;
    bool mental, shared;
};
using UltimateTest=std::function<bool(const CardState&)>;
using TeamCast=std::function<void(Action,int,int)>;

struct Sources
{
    std::set<std::string> modes;
    std::set<std::string> flags;
    double teamMax=0;
};

inline bool Active(const EntityRuntime& u)
{
    return u.inList && !u.dead && u.listType == "normal";
}

inline EntityRuntime& Unit(World& w, const std::string& id)
{
    for (auto& u : w.battle.entities) if (u.entityId == id) return u;
    throw std::runtime_error("MISSING_UNIT");
}

inline std::size_t Pick(World& w, std::size_t count)
{
    if (!count) throw std::runtime_error("EMPTY_POOL");
    return std::uniform_int_distribution<std::size_t>(0, count - 1)(w.random);
}

// Modules have no mutable members. Match state belongs to World.
struct Module
{
    static void Deal(World&,const UltimateTest&) {}
    static void AfterAllies(Context,const TeamCast&) {}
    static double Crit(const Json&,const EntityRuntime&) { return 0; }
    static void Modify(const Strike&,Hit&) {}
    static void Providers(Sources&,const Passives&) {}
    static void Refresh(Context,const Sources&) {}
    static void Enter(Context,EntityRuntime&,const Passives&) {}
    static void RoundUnit(Context,EntityRuntime&,const Passives&) {}
    static void Round(Context) {}
    static void Loss(World&,double,bool) {}
    static void OnHit(World&,const Action&,const EntityRuntime&,double) {}
    static void Cast(Context,EntityRuntime&,const Action&) {}
    static void Finish(Context,EntityRuntime&,const Action&,const Passives&,int) {}
    static void End(Context,const Roster&) {}
};

template<class... Rules>
struct Pipeline
{
    static void Deal(World& w,const UltimateTest& ultimate)
    {
        (Rules::Deal(w,ultimate), ...);
    }
    static void AfterAllies(Context ctx,const TeamCast& cast)
    {
        (Rules::AfterAllies(ctx,cast), ...);
    }
    static double Crit(const Json& data,const EntityRuntime& actor)
    {
        return (0.0 + ... + Rules::Crit(data,actor));
    }
    static void Modify(const Strike& strike,Hit& hit)
    {
        (Rules::Modify(strike,hit), ...);
    }
    static void Providers(Sources& sources,const Passives& p)
    {
        (Rules::Providers(sources,p), ...);
    }
    static void Refresh(Context ctx,const Sources& sources)
    {
        (Rules::Refresh(ctx,sources), ...);
    }
    static void Enter(Context ctx,EntityRuntime& u,const Passives& p)
    {
        (Rules::Enter(ctx,u,p), ...);
    }
    static void RoundUnit(Context ctx,EntityRuntime& u,const Passives& p)
    {
        (Rules::RoundUnit(ctx,u,p), ...);
    }
    static void Round(Context ctx)
    {
        (Rules::Round(ctx), ...);
    }
    static void Loss(World& w,double lost,bool attacked)
    {
        (Rules::Loss(w,lost,attacked), ...);
    }
    static void OnHit(World& w,const Action& action,const EntityRuntime& target,double panel)
    {
        (Rules::OnHit(w,action,target,panel), ...);
    }
    static void Cast(Context ctx,EntityRuntime& actor,const Action& a)
    {
        (Rules::Cast(ctx,actor,a), ...);
    }
    static void Finish(Context ctx,EntityRuntime& actor,const Action& a,const Passives& p,int level)
    {
        (Rules::Finish(ctx,actor,a,p,level), ...);
    }
    static void End(Context ctx,const Roster& roster)
    {
        (Rules::End(ctx,roster), ...);
    }
};
}
