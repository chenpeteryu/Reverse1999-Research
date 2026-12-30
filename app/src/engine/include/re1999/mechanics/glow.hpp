#pragma once
#include "interface.hpp"

namespace re1999::battle::local::mechanics
{
struct Glow : Module
{
    static constexpr const char* Id="glow";
    static void Providers(Sources& sources,const Passives& p)
    {
        if (p.contains(31270141)||p.contains(31340140)||p.contains(31390140)||p.contains(31580141))
            sources.modes.insert("glow");
    }
    static void Round(Context ctx)
    {
        auto& d=ctx.world.mechanics;
        if (d["mode"]=="glow")
        {
            d["glowBeforeDecay"]=d.value("glow",0.0);
            d["glow"]=std::floor(d.value("glow",0.0)*.5);
        }
    }
    static void OnHit(World& w,const Action& action,const EntityRuntime& target,double panel)
    {
        auto& d=w.mechanics;
        const auto group=action.skill/10;
        const auto rank=action.skill%10;
        const bool halo=group==3134011;
        const int layers=group==3127011 ? (rank==1?3:rank==2?5:8) : group==3127013 ? 4 :
            group==3139011 ? (rank==3?3:2) : group==3158011 ? (rank==1?8:rank==2?10:12) :
            halo ? (rank==1?4:rank==2?6:10) : 0;
        if (!layers || target.team!="enemy") return;
        auto& status=d[halo?"halo":"burn"][target.entityId];
        const int old=status.is_null()?0:status.value("layers",0);
        const auto count=std::count_if(w.battle.entities.begin(),w.battle.entities.end(),
            [](const auto& u){return Active(u)&&u.team=="enemy";});
        if (halo && old>=20 && count>1) return;
        if (!old) status={{"source",action.actor},{"attack",panel}};
        status["layers"]=std::min(30,old+layers);
        if (d.value("mode","")=="glow" && count>0)
            d["glow"]=d.value("glow",0.0)+5.0*layers/static_cast<double>(count);
    }
    static double Crit(const Json& data,const EntityRuntime& actor)
    {
        return actor.team=="ally" && data.value("mode","")=="glow" ?
            std::min(.375,std::floor(data.value("glowBeforeDecay",0.0)*.5)/1000) : 0;
    }
};
}
