#pragma once
#include "re1999/combat_math.hpp"
#include "bindings.hpp"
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
using CardTag=std::function<int(const CardState&)>;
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
inline bool Enabled(const Json& data,const char* key)
{
    if (data.contains("disabledModules") && data.at("disabledModules").contains(key)) return false;
    const std::string_view name(key);
    if (data.contains("teamModules") && (name=="blood" || name=="glow" || name=="eye" || name=="inspiration" ||
        name=="eureka" || name=="field" || name=="purification"))
        return data.at("teamModules").contains(key);
    return true;
}
inline int EntryAmount(const Json& data,const EntityRuntime& u,const char* key)
{
    if (!data.contains("teamProviders") || !data.at("teamProviders").contains(u.entityId)) return 0;
    const auto& entries=data.at("teamProviders").at(u.entityId);
    return entries.contains(key)?entries.at(key).value("entryAmount",0):0;
}
struct DamageResult
{
    const Action& action;
    const EntityRuntime& actor;
    const EntityRuntime& target;
    double amount, absorbed, hpLoss;
    bool critical, shared;
    std::string category, kind;
};

struct Module
{
    static constexpr const char* Id="";
    static double ActionCrit(const Action&) { return 0; }
    static void AfterDamage(Context,const DamageResult&) {}
    static void Deal(World&,const UltimateTest&,const CardTag&) {}
    static void AfterAllies(Context,const TeamCast&) {}
    static double Crit(const Json&,const EntityRuntime&) { return 0; }
    static void Modify(const Strike&,Hit&) {}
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
    static double ActionCrit(const Json& data,const Action& a)
    {
        return (0.0 + ... + (Enabled(data,Rules::Id) ? Rules::ActionCrit(a) : 0.0));
    }
    static void AfterDamage(Context ctx,const DamageResult& hit)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::AfterDamage(ctx,hit) : void()), ...);
    }
    static bool Registered(const std::string& name)
    {
        return ((name==Rules::Id) || ...);
    }
    static void Deal(World& w,const UltimateTest& ultimate,const CardTag& tag={})
    {
        ((Enabled(w.mechanics,Rules::Id) ? Rules::Deal(w,ultimate,tag) : void()), ...);
    }
    static void AfterAllies(Context ctx,const TeamCast& cast)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::AfterAllies(ctx,cast) : void()), ...);
    }
    static double Crit(const Json& data,const EntityRuntime& actor)
    {
        return (0.0 + ... + (Enabled(data,Rules::Id) ? Rules::Crit(data,actor) : 0.0));
    }
    static void Modify(const Strike& strike,Hit& hit)
    {
        ((Enabled(strike.data,Rules::Id) ? Rules::Modify(strike,hit) : void()), ...);
    }
    static void Refresh(Context ctx,const Sources& sources)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::Refresh(ctx,sources) : void()), ...);
    }
    static void Enter(Context ctx,EntityRuntime& u,const Passives& p)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::Enter(ctx,u,p) : void()), ...);
    }
    static void RoundUnit(Context ctx,EntityRuntime& u,const Passives& p)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::RoundUnit(ctx,u,p) : void()), ...);
    }
    static void Round(Context ctx)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::Round(ctx) : void()), ...);
    }
    static void Loss(World& w,double lost,bool attacked)
    {
        ((Enabled(w.mechanics,Rules::Id) ? Rules::Loss(w,lost,attacked) : void()), ...);
    }
    static void OnHit(World& w,const Action& action,const EntityRuntime& target,double panel)
    {
        ((Enabled(w.mechanics,Rules::Id) ? Rules::OnHit(w,action,target,panel) : void()), ...);
    }
    static void Cast(Context ctx,EntityRuntime& actor,const Action& a)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::Cast(ctx,actor,a) : void()), ...);
    }
    static void Finish(Context ctx,EntityRuntime& actor,const Action& a,const Passives& p,int level)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::Finish(ctx,actor,a,p,level) : void()), ...);
    }
    static void End(Context ctx,const Roster& roster)
    {
        ((Enabled(ctx.world.mechanics,Rules::Id) ? Rules::End(ctx,roster) : void()), ...);
    }
};
}
