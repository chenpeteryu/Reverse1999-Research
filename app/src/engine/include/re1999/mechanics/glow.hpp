#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct LayeredDot
{
    struct Policy { bool immune=false,preserve=false,protectedLayers=false; int bonus=0; double settlementFactor=1,minHpRatio=0; };
    static Policy Rules(const World& w,const std::string& id,const std::string& resource) {
        Policy result;
        if (w.mechanics.contains("timed")) for (const auto& mark:w.mechanics.at("timed")) {
            if (!mark.contains("layerPolicy") || mark.at("target")!=id) continue;
            const auto& spec=mark.at("layerPolicy");
            if (spec.at("resource")!=resource) continue;
            result.settlementFactor*=spec.value("settlementFactor",1.);
            result.minHpRatio=std::max(result.minHpRatio,spec.value("minHpRatio",0.));
            result.immune|=spec.value("immune",false);
            result.preserve|=spec.value("preserve",false);
            result.protectedLayers|=spec.value("protected",false);
            result.bonus=std::max(result.bonus,spec.value("bonus",0));
        }
        return result;
    }
    static int Apply(World& w,const Action& action,const EntityRuntime& target,double panel,int layers,bool halo,bool allowAtThreshold=false)
    {
        auto& d=w.mechanics;
        if (layers<=0) return -1;
        auto& status=d[halo?"halo":"burn"][target.entityId];
        const int old=status.is_null()?0:status.value("layers",0);
        const auto count=std::count_if(w.battle.entities.begin(),w.battle.entities.end(),
            [&](const auto& u){return Active(u)&&u.team==target.team;});
        if (halo && !allowAtThreshold && old>=20 && count>1) return -1;
        if (!old) status={{"source",action.actor},{"attack",panel},{"skill",action.skill}};
        // Only effective layers acquire ownership. Attempts still feed the team resource below.
        if (old && !status.contains("sources"))
            status["sources"]=Json::array({status});
        const int limit=d.contains("layerLimits") && d.at("layerLimits").contains(target.entityId)?
            d.at("layerLimits").at(target.entityId).value(halo?"halo":"burn",30):30;
        const int maximum=limit+Rules(w,target.entityId,halo?"halo":"burn").bonus;
        const int added=std::min(layers,std::max(0,maximum-old));
        if (added>0) status["sources"].push_back({{"source",action.actor},{"attack",panel},{"skill",action.skill},{"layers",added}});
        status["layers"]=old+added;
        return added;
    }
};

struct Glow : Module
{
    static constexpr const char* Id="glow";
    static void Round(Context ctx)
    {
        auto& d=ctx.world.mechanics;
        if (d["mode"]=="glow")
        {
            d["glowBeforeDecay"]=d.value("glow",0.0);
            d["glow"]=std::floor(d.value("glow",0.0)*.5);
        }
    }
    static void Observe(World& w,const EntityRuntime& owner,const EntityRuntime& target,int layers)
    {
        auto& d=w.mechanics;
        if (owner.team!="ally" || target.team!="enemy" || d.value("mode","")!="glow") return;
        const auto count=std::count_if(w.battle.entities.begin(),w.battle.entities.end(),
            [](const auto& u){return Active(u)&&u.team=="enemy";});
        if (count>0) d["glow"]=d.value("glow",0.0)+5.0*layers/static_cast<double>(count);
    }
    static double Crit(const Json& data,const EntityRuntime& actor)
    {
        return actor.team=="ally" && data.value("mode","")=="glow" ?
            std::min(.375,std::floor(data.value("glowBeforeDecay",0.0)*.5)/1000) : 0;
    }
};
}
